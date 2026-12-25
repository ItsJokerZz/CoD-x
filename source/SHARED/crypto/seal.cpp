#include "includes.hpp"

static constexpr uint8_t MAGIC[SEAL_MAGIC_BYTES] = { 'C', 'X', 'S', '1' };
static constexpr char SECRET[] = "CoD-x sealed file v1 4f1c9a62e07b35d8";
static constexpr size_t KEY_INPUT_MAX = 128;
static constexpr size_t SCRATCH_MAX = SHA512_SIZE + 1 + SEAL_NONCE_BYTES + SEAL_PLAIN_MAX;

static uint8_t g_scratch[SCRATCH_MAX];
static volatile int g_lock = 0;

static bool derive_key(const char* label, uint32_t owner, uint8_t key[SHA512_SIZE])
{
    uint8_t input[KEY_INPUT_MAX];
    const size_t label_size = label ? strlen(label) : 0;
    const size_t secret_size = sizeof(SECRET) - 1;

    if (label_size + sizeof(owner) + secret_size > sizeof(input))
        return false;

    size_t used = 0;

    memcpy(input + used, label, label_size);
    used += label_size;

    for (size_t i = 0; i < sizeof(owner); ++i)
        input[used++] = (uint8_t)(owner >> (8 * i));

    memcpy(input + used, SECRET, secret_size);
    used += secret_size;

    sha512(input, used, key);

    return true;
}

static void apply_stream(const uint8_t key[SHA512_SIZE], const uint8_t nonce[SEAL_NONCE_BYTES], const uint8_t* in, uint8_t* out, size_t size)
{
    uint8_t block_input[SHA512_SIZE + SEAL_NONCE_BYTES + sizeof(uint32_t)];
    uint8_t block[SHA512_SIZE];

    memcpy(block_input, key, SHA512_SIZE);
    memcpy(block_input + SHA512_SIZE, nonce, SEAL_NONCE_BYTES);

    for (size_t at = 0, counter = 0; at < size; at += SHA512_SIZE, ++counter)
    {
        for (size_t i = 0; i < sizeof(uint32_t); ++i)
            block_input[SHA512_SIZE + SEAL_NONCE_BYTES + i] = (uint8_t)(counter >> (8 * i));

        sha512(block_input, sizeof(block_input), block);

        const size_t span = size - at < SHA512_SIZE ? size - at : SHA512_SIZE;

        for (size_t i = 0; i < span; ++i)
            out[at + i] = in[at + i] ^ block[i];
    }
}

static bool make_tag(const uint8_t key[SHA512_SIZE], const uint8_t nonce[SEAL_NONCE_BYTES], const uint8_t* cipher, size_t size, uint8_t tag[SEAL_TAG_BYTES])
{
    if (size > SEAL_PLAIN_MAX)
        return false;

    uint8_t digest[SHA512_SIZE];
    size_t used = 0;

    spin_lock(&g_lock);
    memcpy(g_scratch + used, key, SHA512_SIZE);
    used += SHA512_SIZE;
    g_scratch[used++] = 1;
    memcpy(g_scratch + used, nonce, SEAL_NONCE_BYTES);
    used += SEAL_NONCE_BYTES;

    if (size)
        memcpy(g_scratch + used, cipher, size);

    used += size;
    sha512(g_scratch, used, digest);
    spin_unlock(&g_lock);
    memcpy(tag, digest, SEAL_TAG_BYTES);

    return true;
}

size_t seal_pack(const char* label, uint32_t owner, const void* plain, size_t size, uint8_t* out, size_t capacity)
{
    if (!plain || !out || size > SEAL_PLAIN_MAX || capacity < size + SEAL_OVERHEAD)
        return 0;

    uint8_t key[SHA512_SIZE];
    uint8_t nonce[SEAL_NONCE_BYTES];
    uint8_t tag[SEAL_TAG_BYTES];

    if (!derive_key(label, owner, key) || !random_bytes(nonce, sizeof(nonce)))
        return 0;

    uint8_t* const cipher = out + SEAL_OVERHEAD;

    apply_stream(key, nonce, (const uint8_t*)plain, cipher, size);

    if (!make_tag(key, nonce, cipher, size, tag))
        return 0;

    memcpy(out, MAGIC, SEAL_MAGIC_BYTES);
    memcpy(out + SEAL_MAGIC_BYTES, nonce, SEAL_NONCE_BYTES);
    memcpy(out + SEAL_MAGIC_BYTES + SEAL_NONCE_BYTES, tag, SEAL_TAG_BYTES);

    return size + SEAL_OVERHEAD;
}

bool seal_open(const char* label, uint32_t owner, const uint8_t* sealed, size_t size, uint8_t* out, size_t capacity, size_t* plain_size)
{
    if (!sealed || !out || !plain_size || size < SEAL_OVERHEAD || size - SEAL_OVERHEAD > SEAL_PLAIN_MAX || capacity < size - SEAL_OVERHEAD)
        return false;

    if (memcmp(sealed, MAGIC, SEAL_MAGIC_BYTES))
        return false;

    uint8_t key[SHA512_SIZE];
    uint8_t tag[SEAL_TAG_BYTES];
    const uint8_t* const nonce = sealed + SEAL_MAGIC_BYTES;
    const uint8_t* const stored = nonce + SEAL_NONCE_BYTES;
    const uint8_t* const cipher = sealed + SEAL_OVERHEAD;
    const size_t body = size - SEAL_OVERHEAD;

    if (!derive_key(label, owner, key) || !make_tag(key, nonce, cipher, body, tag))
        return false;

    uint8_t diff = 0;

    for (size_t i = 0; i < SEAL_TAG_BYTES; ++i)
        diff |= (uint8_t)(tag[i] ^ stored[i]);

    if (diff)
        return false;

    apply_stream(key, nonce, cipher, out, body);
    *plain_size = body;

    return true;
}
