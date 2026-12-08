#include "includes.hpp"

static constexpr size_t NONCE_RANDOM_BYTES = 32;
static constexpr size_t NONCE_BYTES = 8 + 8 + NONCE_RANDOM_BYTES;
static constexpr size_t PATH_BUFFER = 256;

struct identity_t
{
    volatile int  lock;
    volatile int  ready;
    uint8_t       private_key[P521_BYTES];
    uint8_t       public_key[P521_PUBLIC_BYTES];
    uint64_t      xuid;
    char          xuid_text[IDENTITY_XUID_TEXT];
};

static identity_t g_identity[IDENTITY_SLOTS];

static bool valid_slot(int slot)
{
    return slot >= 0 && slot < IDENTITY_SLOTS;
}

static bool read_seed(const char* path, uint8_t seed[IDENTITY_SEED_BYTES])
{
    if (!path)
        return false;

    uint8_t buffer[IDENTITY_SEED_BYTES];
    size_t size = 0;
    uint8_t any = 0;

    const bool read = file_read(path, buffer, sizeof(buffer), &size);

    for (size_t i = 0; i < sizeof(buffer); ++i)
        any |= buffer[i];

    const bool valid = read && size == sizeof(buffer) && any;

    if (valid)
        memcpy(seed, buffer, sizeof(buffer));

    secure_zero(buffer, sizeof(buffer));

    return valid;
}

static uint64_t xuid_of(const uint8_t public_key[P521_PUBLIC_BYTES])
{
    uint8_t digest[SHA1_SIZE];
    uint64_t xuid = 0;

    sha1(public_key, P521_PUBLIC_BYTES, digest);

    for (int i = 0; i < 8; ++i)
        xuid |= (uint64_t)digest[i] << (8 * i);

    return xuid;
}

bool identity_open(int slot, const char* path, const char* legacy_path)
{
    if (!valid_slot(slot) || !path || !path[0])
        return false;

    identity_t& identity = g_identity[slot];

    spin_lock(&identity.lock);

    if (identity.ready)
    {
        spin_unlock(&identity.lock);
        return true;
    }

    uint8_t seed[IDENTITY_SEED_BYTES];
    const char* origin = "stored";
    bool saved = true;

    if (!read_seed(path, seed))
    {
        if (file_exists(path))
            file_backup_once(path);

        if (read_seed(legacy_path, seed))
        {
            origin = "adopted";
        }
        else if (random_bytes(seed, sizeof(seed)))
        {
            origin = "new";
        }
        else
        {
            spin_unlock(&identity.lock);
            printf("[identity] the system random source failed, no identity was created\n");
            return false;
        }

        saved = file_write_atomic(path, seed, sizeof(seed));
    }

    bool ok = crypto_self_test() && p521_key_from_seed(seed, sizeof(seed), identity.private_key, identity.public_key);

    secure_zero(seed, sizeof(seed));

    if (ok)
    {
        identity.xuid = xuid_of(identity.public_key);
        snprintf(identity.xuid_text, sizeof(identity.xuid_text), "%llx", (unsigned long long)identity.xuid);
        identity.ready = 1;
    }
    else
    {
        secure_zero(identity.private_key, sizeof(identity.private_key));
        secure_zero(identity.public_key, sizeof(identity.public_key));
    }

    char xuid_text[IDENTITY_XUID_TEXT];
    snprintf(xuid_text, sizeof(xuid_text), "%s", identity.xuid_text);

    spin_unlock(&identity.lock);

    if (!ok)
    {
        printf("[identity] the crypto self test or key derivation failed, nothing will be signed\n");
        return false;
    }

    printf("[identity] slot %d ready (%s key from %s), xuid %s\n", slot, origin, path, xuid_text);

    if (!saved)
        printf("[identity] could not write %s, the identity will change every boot\n", path);

    return true;
}

bool identity_init()
{
    char path[PATH_BUFFER];
    char legacy[PATH_BUFFER];

    if (!data_root_path(path, sizeof(path), IDENTITY_FILE))
        return false;

    dir_make_all(DATA_ROOT);

    return identity_open(0, path, data_path(legacy, sizeof(legacy), IDENTITY_FILE) ? legacy : nullptr);
}

void identity_close(int slot)
{
    if (!valid_slot(slot))
        return;

    identity_t& identity = g_identity[slot];

    spin_lock(&identity.lock);

    identity.ready = 0;
    secure_zero(identity.private_key, sizeof(identity.private_key));
    secure_zero(identity.public_key, sizeof(identity.public_key));
    secure_zero(identity.xuid_text, sizeof(identity.xuid_text));
    identity.xuid = 0;

    spin_unlock(&identity.lock);
}

void identity_shutdown()
{
    for (int slot = 0; slot < IDENTITY_SLOTS; ++slot)
        identity_close(slot);
}

bool identity_ready(int slot)
{
    return valid_slot(slot) && g_identity[slot].ready;
}

uint64_t identity_xuid(int slot)
{
    return identity_ready(slot) ? g_identity[slot].xuid : 0;
}

const char* identity_xuid_text(int slot)
{
    return identity_ready(slot) ? g_identity[slot].xuid_text : "";
}

const uint8_t* identity_public_key(int slot)
{
    return identity_ready(slot) ? g_identity[slot].public_key : nullptr;
}

bool identity_public_der(uint8_t* out, size_t capacity, size_t* size, int slot)
{
    return identity_ready(slot) && p521_public_der(g_identity[slot].public_key, out, capacity, size);
}

bool identity_sign(const uint8_t* message, size_t size, uint8_t* signature, size_t capacity, size_t* signature_size, int slot)
{
    if (!identity_ready(slot))
        return false;

    uint8_t nonce[NONCE_BYTES];
    const uint64_t now = sceKernelGetProcessTime();
    const uint64_t ticks = (uint64_t)sceKernelGetProcessTimeCounter();

    memcpy(nonce, &now, sizeof(now));
    memcpy(nonce + sizeof(now), &ticks, sizeof(ticks));

    if (!random_bytes(nonce + sizeof(now) + sizeof(ticks), NONCE_RANDOM_BYTES))
    {
        secure_zero(nonce, sizeof(nonce));
        return false;
    }

    const bool ok = p521_sign(g_identity[slot].private_key, message, size, nonce, sizeof(nonce), signature, capacity, signature_size);

    secure_zero(nonce, sizeof(nonce));

    return ok;
}

bool identity_user_path(uint32_t user, char* out, size_t size)
{
    char folder[256];
    char leaf[64];

    if (!user || snprintf(leaf, sizeof(leaf), "%s/%08x.bin", IDENTITY_USER_FOLDER, user) >= (int)sizeof(leaf))
        return false;

    return data_root_path(folder, sizeof(folder), IDENTITY_USER_FOLDER) && dir_make_all(folder) && data_root_path(out, size, leaf);
}

int identity_slot_of(uint64_t xuid)
{
    for (int slot = 0; xuid && slot < IDENTITY_SLOTS; ++slot)
        if (identity_ready(slot) && identity_xuid(slot) == xuid)
            return slot;

    return -1;
}
