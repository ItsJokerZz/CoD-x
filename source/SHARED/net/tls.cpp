#include "includes.hpp"

static constexpr int CONNECT_US = 8 * 1000 * 1000;
static constexpr int POLL_US = 500 * 1000;
static constexpr uint64_t IDLE_US = 20ull * 1000 * 1000;
static constexpr int RECEIVE_BUFFER = 512 * 1024;
static constexpr size_t PLAIN_MAX = 16384;
static constexpr size_t SECRET = TLS_SECRET;
static constexpr size_t MESSAGE_HEAD = 4;
static constexpr size_t FLIGHT_MAX = 64 * 1024;
static constexpr size_t HELLO_MAX = 512;
static constexpr size_t RANDOM_SIZE = 32;

static constexpr uint8_t RECORD_CIPHER_CHANGE = 20;
static constexpr uint8_t RECORD_ALERT = 21;
static constexpr uint8_t RECORD_HANDSHAKE = 22;
static constexpr uint8_t RECORD_DATA = 23;

static constexpr uint8_t MESSAGE_SERVER_HELLO = 2;
static constexpr uint8_t MESSAGE_CERTIFICATE = 11;
static constexpr uint8_t MESSAGE_CERTIFICATE_REQUEST = 13;
static constexpr uint8_t MESSAGE_CERTIFICATE_VERIFY = 15;
static constexpr uint8_t MESSAGE_FINISHED = 20;
static constexpr uint8_t MESSAGE_KEY_UPDATE = 24;

static constexpr uint16_t EXTENSION_NAME = 0;
static constexpr uint16_t EXTENSION_GROUPS = 10;
static constexpr uint16_t EXTENSION_SIGNATURES = 13;
static constexpr uint16_t EXTENSION_VERSIONS = 43;
static constexpr uint16_t EXTENSION_KEY_SHARE = 51;
static constexpr uint16_t GROUP_X25519 = 29;
static constexpr uint16_t VERSION_1_3 = 0x0304;
static constexpr uint16_t VERSION_RECORD = 0x0303;
static constexpr uint16_t AES128_GCM_SHA256 = 0x1301;

struct writer_t
{
    uint8_t data[HELLO_MAX];
    size_t  size;
};

struct flight_t
{
    tls_t*   tls;
    uint8_t* data;
    size_t   size;
    size_t   at;
};

static uint32_t be16(const uint8_t* at)
{
    return (uint32_t)((at[0] << 8) | at[1]);
}

static uint32_t be24(const uint8_t* at)
{
    return (uint32_t)((at[0] << 16) | (at[1] << 8) | at[2]);
}

static void put(writer_t* w, uint32_t value, int bytes)
{
    while (bytes-- > 0)
        w->data[w->size++] = (uint8_t)(value >> (8 * bytes));
}

static void put_bytes(writer_t* w, const void* data, size_t size)
{
    memcpy(w->data + w->size, data, size);
    w->size += size;
}

static bool stopped(const tls_t* tls)
{
    return tls->stopped && tls->stopped();
}

static bool send_raw(tls_t* tls, const uint8_t* data, size_t size)
{
    uint64_t moved = sceKernelGetProcessTime();

    while (size)
    {
        const int sent = sceNetSend(tls->socket, data, size, 0);

        if (sent > 0)
        {
            data += sent;
            size -= (size_t)sent;
            moved = sceKernelGetProcessTime();
            continue;
        }

        if ((sent != SCE_NET_ERROR_EWOULDBLOCK && sent != SCE_NET_ERROR_EINTR) || stopped(tls) || sceKernelGetProcessTime() - moved > IDLE_US)
            return false;

        sceKernelUsleep(1000);
    }

    return true;
}

static int receive_some(tls_t* tls, void* out, size_t size)
{
    const uint64_t started = sceKernelGetProcessTime();

    for (;;)
    {
        const int got = sceNetRecv(tls->socket, out, size, 0);

        if (got >= 0)
            return got;

        if ((got != SCE_NET_ERROR_EWOULDBLOCK && got != SCE_NET_ERROR_EINTR) || stopped(tls) || sceKernelGetProcessTime() - started > IDLE_US)
            return -1;
    }
}

static bool receive_all(tls_t* tls, uint8_t* out, size_t size)
{
    while (size)
    {
        const int got = receive_some(tls, out, size);

        if (got <= 0)
            return false;

        out += got;
        size -= (size_t)got;
    }

    return true;
}

static void expand_label(const uint8_t secret[SECRET], const char* label, const void* context, size_t context_size, uint8_t* out, size_t size)
{
    static constexpr char PREFIX[] = "tls13 ";
    const size_t label_size = strlen(label);
    const size_t name_size = sizeof(PREFIX) - 1 + label_size;
    writer_t info = {};
    uint8_t block[SECRET];

    put(&info, (uint32_t)size, 2);
    put(&info, (uint32_t)name_size, 1);
    put_bytes(&info, PREFIX, sizeof(PREFIX) - 1);
    put_bytes(&info, label, label_size);
    put(&info, (uint32_t)context_size, 1);

    if (context_size)
        put_bytes(&info, context, context_size);

    put(&info, 1, 1);
    hmac_sha256(secret, SECRET, info.data, info.size, block);
    memcpy(out, block, size);
}

static void derive(const uint8_t secret[SECRET], const char* label, const sha256_t* transcript, uint8_t out[SECRET])
{
    uint8_t digest[SHA256_SIZE];

    if (transcript)
    {
        sha256_t copy = *transcript;

        sha256_end(&copy, digest);
    }
    else
    {
        sha256("", 0, digest);
    }

    expand_label(secret, label, digest, sizeof(digest), out, SECRET);
}

static void keys_set(tls_keys_t* keys, const uint8_t secret[SECRET])
{
    uint8_t key[GCM_KEY];

    memcpy(keys->secret, secret, SECRET);
    expand_label(keys->secret, "key", nullptr, 0, key, sizeof(key));
    expand_label(keys->secret, "iv", nullptr, 0, keys->iv, sizeof(keys->iv));
    gcm_key(&keys->key, key);
    keys->sequence = 0;
}

static void keys_next(tls_keys_t* keys)
{
    uint8_t secret[SECRET];

    expand_label(keys->secret, "traffic upd", nullptr, 0, secret, sizeof(secret));
    keys_set(keys, secret);
}

static void next_nonce(tls_keys_t* keys, uint8_t nonce[GCM_NONCE])
{
    memcpy(nonce, keys->iv, GCM_NONCE);

    for (size_t i = 0; i < 8; ++i)
        nonce[GCM_NONCE - 1 - i] ^= (uint8_t)(keys->sequence >> (8 * i));

    ++keys->sequence;
}

static bool send_record(tls_t* tls, uint8_t kind, const void* data, size_t size)
{
    uint8_t nonce[GCM_NONCE];
    const size_t sealed = size + 1 + GCM_TAG;

    tls->out[0] = RECORD_DATA;
    tls->out[1] = 3;
    tls->out[2] = 3;
    tls->out[3] = (uint8_t)(sealed >> 8);
    tls->out[4] = (uint8_t)sealed;
    memcpy(tls->out + TLS_RECORD_HEAD, data, size);
    tls->out[TLS_RECORD_HEAD + size] = kind;

    next_nonce(&tls->write_keys, nonce);
    gcm_encrypt(tls->write_keys.key, nonce, tls->out, TLS_RECORD_HEAD, tls->out + TLS_RECORD_HEAD, size + 1, tls->out + TLS_RECORD_HEAD + size + 1);

    return send_raw(tls, tls->out, TLS_RECORD_HEAD + sealed);
}

static bool read_record(tls_t* tls, bool sealed, uint8_t* kind, size_t* size)
{
    for (;;)
    {
        if (!receive_all(tls, tls->record, TLS_RECORD_HEAD))
            return false;

        const size_t length = be16(tls->record + 3);

        *kind = tls->record[0];

        if (length > TLS_RECORD_MAX || !receive_all(tls, tls->record + TLS_RECORD_HEAD, length))
            return false;

        if (*kind == RECORD_CIPHER_CHANGE)
            continue;

        if (!sealed)
        {
            *size = length;
            return true;
        }

        if (*kind != RECORD_DATA || length < GCM_TAG + 1)
            return false;

        uint8_t nonce[GCM_NONCE];
        uint8_t* const body = tls->record + TLS_RECORD_HEAD;
        size_t inner = length - GCM_TAG;

        next_nonce(&tls->read_keys, nonce);

        if (!gcm_decrypt(tls->read_keys.key, nonce, tls->record, TLS_RECORD_HEAD, body, inner, body + inner))
            return false;

        while (inner && !body[inner - 1])
            --inner;

        if (!inner)
            return false;

        *kind = body[inner - 1];
        *size = inner - 1;

        return true;
    }
}

static void make_hello(writer_t* hello, const char* host, const uint8_t share[X25519_SIZE])
{
    static constexpr uint16_t SIGNATURES[] = { 0x0403, 0x0503, 0x0603, 0x0804, 0x0805, 0x0806, 0x0401, 0x0501, 0x0601, 0x0807 };
    static constexpr size_t LENGTH_AT = 1;
    const size_t name = strlen(host);
    uint8_t random[RANDOM_SIZE * 2];

    random_bytes(random, sizeof(random));
    hello->size = 0;

    put(hello, 1, 1);
    put(hello, 0, 3);
    put(hello, VERSION_RECORD, 2);
    put_bytes(hello, random, RANDOM_SIZE);
    put(hello, RANDOM_SIZE, 1);
    put_bytes(hello, random + RANDOM_SIZE, RANDOM_SIZE);
    put(hello, 2, 2);
    put(hello, AES128_GCM_SHA256, 2);
    put(hello, 0x0100, 2);

    const size_t extensions = hello->size;

    put(hello, 0, 2);
    put(hello, EXTENSION_NAME, 2);
    put(hello, (uint32_t)name + 5, 2);
    put(hello, (uint32_t)name + 3, 2);
    put(hello, 0, 1);
    put(hello, (uint32_t)name, 2);
    put_bytes(hello, host, name);
    put(hello, EXTENSION_VERSIONS, 2);
    put(hello, 3, 2);
    put(hello, 2, 1);
    put(hello, VERSION_1_3, 2);
    put(hello, EXTENSION_GROUPS, 2);
    put(hello, 4, 2);
    put(hello, 2, 2);
    put(hello, GROUP_X25519, 2);
    put(hello, EXTENSION_SIGNATURES, 2);
    put(hello, sizeof(SIGNATURES) + 2, 2);
    put(hello, sizeof(SIGNATURES), 2);

    for (const uint16_t signature : SIGNATURES)
        put(hello, signature, 2);

    put(hello, EXTENSION_KEY_SHARE, 2);
    put(hello, X25519_SIZE + 6, 2);
    put(hello, X25519_SIZE + 4, 2);
    put(hello, GROUP_X25519, 2);
    put(hello, X25519_SIZE, 2);
    put_bytes(hello, share, X25519_SIZE);

    const size_t end = hello->size;

    hello->size = extensions;
    put(hello, (uint32_t)(end - extensions - 2), 2);
    hello->size = LENGTH_AT;
    put(hello, (uint32_t)(end - MESSAGE_HEAD), 3);
    hello->size = end;
}

static bool read_server_hello(const uint8_t* hello, size_t size, uint8_t share[X25519_SIZE])
{
    static constexpr size_t SESSION_AT = MESSAGE_HEAD + 2 + RANDOM_SIZE;

    if (size < SESSION_AT + 1 || hello[0] != MESSAGE_SERVER_HELLO || MESSAGE_HEAD + be24(hello + 1) != size)
        return false;

    size_t at = SESSION_AT + 1 + hello[SESSION_AT];

    if (at + 5 > size || be16(hello + at) != AES128_GCM_SHA256)
        return false;

    at += 5;

    bool modern = false;
    bool shared = false;

    while (at + 4 <= size)
    {
        const uint32_t kind = be16(hello + at);
        const size_t length = be16(hello + at + 2);

        at += 4;

        if (length > size - at)
            return false;

        if (kind == EXTENSION_VERSIONS && length == 2)
            modern = be16(hello + at) == VERSION_1_3;

        if (kind == EXTENSION_KEY_SHARE && length == 4 + X25519_SIZE && be16(hello + at) == GROUP_X25519)
        {
            memcpy(share, hello + at + 4, X25519_SIZE);
            shared = true;
        }

        at += length;
    }

    return modern && shared;
}

static bool next_message(flight_t* flight, const uint8_t** message, size_t* size)
{
    for (;;)
    {
        const size_t held = flight->size - flight->at;

        if (held >= MESSAGE_HEAD)
        {
            const size_t needed = MESSAGE_HEAD + be24(flight->data + flight->at + 1);

            if (held >= needed)
            {
                *message = flight->data + flight->at;
                *size = needed;
                flight->at += needed;
                return true;
            }
        }

        uint8_t kind = 0;
        size_t length = 0;

        if (!read_record(flight->tls, true, &kind, &length) || kind != RECORD_HANDSHAKE || flight->size + length > FLIGHT_MAX)
            return false;

        memcpy(flight->data + flight->size, flight->tls->record + TLS_RECORD_HEAD, length);
        flight->size += length;
    }
}

static void finished_code(const uint8_t secret[SECRET], const sha256_t& transcript, uint8_t out[SHA256_SIZE])
{
    uint8_t key[SECRET];
    uint8_t digest[SHA256_SIZE];
    sha256_t copy = transcript;

    sha256_end(&copy, digest);
    expand_label(secret, "finished", nullptr, 0, key, sizeof(key));
    hmac_sha256(key, sizeof(key), digest, sizeof(digest), out);
}

static bool send_message(tls_t* tls, sha256_t* transcript, uint8_t kind, const void* body, size_t size)
{
    writer_t message = {};

    put(&message, kind, 1);
    put(&message, (uint32_t)size, 3);
    put_bytes(&message, body, size);
    sha256_add(transcript, message.data, message.size);

    return send_record(tls, RECORD_HANDSHAKE, message.data, message.size);
}

static bool answer_proven(const ec_key_t& key, const uint8_t* message, size_t size, const sha256_t& transcript)
{
    uint8_t digest[SHA256_SIZE];
    sha256_t copy = transcript;

    sha256_end(&copy, digest);

    return certificate_answer_check(key, message + MESSAGE_HEAD, size - MESSAGE_HEAD, digest);
}

static bool finish_handshake(tls_t* tls, flight_t* flight, sha256_t* transcript, const uint8_t handshake[SECRET], const char* checked_host)
{
    ec_key_t key = {};
    bool named = false;
    bool proven = false;
    bool asked = false;
    uint8_t request[256] = {};

    for (;;)
    {
        const uint8_t* message = nullptr;
        size_t size = 0;

        if (!next_message(flight, &message, &size))
            return false;

        if (message[0] == MESSAGE_CERTIFICATE_REQUEST && size > MESSAGE_HEAD)
        {
            asked = true;
            memcpy(request, message + MESSAGE_HEAD, 1u + message[MESSAGE_HEAD] < size - MESSAGE_HEAD ? 1u + message[MESSAGE_HEAD] : 1);
        }

        if (checked_host && message[0] == MESSAGE_CERTIFICATE)
            named = !named && certificate_chain_check(message + MESSAGE_HEAD, size - MESSAGE_HEAD, checked_host, codx_clock_now(), &key);

        if (checked_host && message[0] == MESSAGE_CERTIFICATE_VERIFY)
            proven = named && answer_proven(key, message, size, *transcript);

        if (message[0] != MESSAGE_FINISHED)
        {
            sha256_add(transcript, message, size);
            continue;
        }

        if (checked_host && !proven)
        {
            log_warning("net", "%s could not prove who it is", checked_host);
            return false;
        }

        uint8_t expected[SHA256_SIZE];

        finished_code(tls->read_keys.secret, *transcript, expected);

        if (size != MESSAGE_HEAD + sizeof(expected) || memcmp(message + MESSAGE_HEAD, expected, sizeof(expected)))
            return false;

        sha256_add(transcript, message, size);
        break;
    }

    static constexpr uint8_t ZEROS[SECRET] = {};
    uint8_t base[SECRET];
    uint8_t master[SECRET];
    uint8_t read_secret[SECRET];
    uint8_t write_secret[SECRET];
    uint8_t code[SHA256_SIZE];

    derive(handshake, "derived", nullptr, base);
    hmac_sha256(base, sizeof(base), ZEROS, sizeof(ZEROS), master);
    derive(master, "s ap traffic", transcript, read_secret);
    derive(master, "c ap traffic", transcript, write_secret);

    if (asked)
    {
        writer_t none = {};

        put_bytes(&none, request, 1u + request[0]);
        put(&none, 0, 3);

        if (!send_message(tls, transcript, MESSAGE_CERTIFICATE, none.data, none.size))
            return false;
    }

    finished_code(tls->write_keys.secret, *transcript, code);

    if (!send_message(tls, transcript, MESSAGE_FINISHED, code, sizeof(code)))
        return false;

    keys_set(&tls->read_keys, read_secret);
    keys_set(&tls->write_keys, write_secret);

    return true;
}

static bool handshake(tls_t* tls, const char* host, bool checked)
{
    uint8_t scalar[X25519_SIZE];
    uint8_t share[X25519_SIZE];
    uint8_t theirs[X25519_SIZE];
    uint8_t shared[X25519_SIZE];
    writer_t hello = {};
    sha256_t transcript;

    if (!random_bytes(scalar, sizeof(scalar)))
        return false;

    x25519_public(share, scalar);
    make_hello(&hello, host, share);

    const uint8_t head[TLS_RECORD_HEAD] = { RECORD_HANDSHAKE, 3, 1, (uint8_t)(hello.size >> 8), (uint8_t)hello.size };
    uint8_t kind = 0;
    size_t size = 0;

    if (!send_raw(tls, head, sizeof(head)) || !send_raw(tls, hello.data, hello.size) || !read_record(tls, false, &kind, &size))
        return false;

    if (kind != RECORD_HANDSHAKE || !read_server_hello(tls->record + TLS_RECORD_HEAD, size, theirs))
        return false;

    sha256_begin(&transcript);
    sha256_add(&transcript, hello.data, hello.size);
    sha256_add(&transcript, tls->record + TLS_RECORD_HEAD, size);
    x25519(shared, scalar, theirs);
    secure_zero(scalar, sizeof(scalar));

    static constexpr uint8_t ZEROS[SECRET] = {};
    uint8_t early[SECRET];
    uint8_t base[SECRET];
    uint8_t secret[SECRET];
    uint8_t traffic[SECRET];

    hmac_sha256(ZEROS, sizeof(ZEROS), ZEROS, sizeof(ZEROS), early);
    derive(early, "derived", nullptr, base);
    hmac_sha256(base, sizeof(base), shared, sizeof(shared), secret);
    derive(secret, "s hs traffic", &transcript, traffic);
    keys_set(&tls->read_keys, traffic);
    derive(secret, "c hs traffic", &transcript, traffic);
    keys_set(&tls->write_keys, traffic);

    flight_t flight = { tls, (uint8_t*)codx_malloc(FLIGHT_MAX), 0, 0 };

    if (!flight.data)
        return false;

    const bool done = finish_handshake(tls, &flight, &transcript, secret, checked ? host : nullptr);

    codx_free(flight.data);

    return done;
}

static bool connect_to(tls_t* tls, const char* host, uint16_t port)
{
    net_adr_t address;

    if (!net_adr_parse(host, &address, port))
        return false;

    SceNetSockaddrIn target;

    net_sockaddr_make(address.ip, port, &target);
    tls->socket = sceNetSocket("CoD-x download", SCE_NET_AF_INET, SCE_NET_SOCK_STREAM, 0);

    if (tls->socket < 0)
        return false;

    const int on = 1;

    sceNetSetsockopt(tls->socket, SCE_NET_SOL_SOCKET, SCE_NET_SO_CONNECTTIMEO, &CONNECT_US, sizeof(CONNECT_US));
    sceNetSetsockopt(tls->socket, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVTIMEO, &POLL_US, sizeof(POLL_US));
    sceNetSetsockopt(tls->socket, SCE_NET_SOL_SOCKET, SCE_NET_SO_SNDTIMEO, &POLL_US, sizeof(POLL_US));
    sceNetSetsockopt(tls->socket, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVBUF, &RECEIVE_BUFFER, sizeof(RECEIVE_BUFFER));
    sceNetSetsockopt(tls->socket, SCE_NET_IPPROTO_TCP, SCE_NET_TCP_NODELAY, &on, sizeof(on));

    return sceNetConnect(tls->socket, (const SceNetSockaddr*)&target, sizeof(target)) >= 0;
}

bool tls_open(tls_t* tls, const char* host, uint16_t port, bool secure, net_stop_t stop, bool checked)
{
    tls->socket = -1;
    tls->stopped = stop;
    tls->secure = secure;
    tls->ended = false;
    tls->plain_at = 0;
    tls->plain_end = 0;

    if (strlen(host) >= TLS_HOST_SIZE || !connect_to(tls, host, port) || (secure ? !handshake(tls, host, checked) : checked))
    {
        tls_close(tls);
        return false;
    }

    return true;
}

static bool after_handshake(tls_t* tls, const uint8_t* data, size_t size)
{
    if (size < MESSAGE_HEAD + 1 || data[0] != MESSAGE_KEY_UPDATE)
        return true;

    keys_next(&tls->read_keys);

    if (data[MESSAGE_HEAD] != 1)
        return true;

    static constexpr uint8_t ANSWER[] = { MESSAGE_KEY_UPDATE, 0, 0, 1, 0 };

    if (!send_record(tls, RECORD_HANDSHAKE, ANSWER, sizeof(ANSWER)))
        return false;

    keys_next(&tls->write_keys);

    return true;
}

int tls_read(tls_t* tls, void* out, size_t size)
{
    if (tls->socket < 0 || !size)
        return -1;

    if (!tls->secure)
        return receive_some(tls, out, size);

    while (tls->plain_at == tls->plain_end)
    {
        uint8_t kind = 0;
        size_t length = 0;

        if (tls->ended)
            return 0;

        if (!read_record(tls, true, &kind, &length))
            return -1;

        if (kind == RECORD_ALERT)
        {
            tls->ended = true;
            return length >= 2 && !tls->record[TLS_RECORD_HEAD + 1] ? 0 : -1;
        }

        if (kind == RECORD_HANDSHAKE && !after_handshake(tls, tls->record + TLS_RECORD_HEAD, length))
            return -1;

        if (kind != RECORD_DATA)
            continue;

        tls->plain_at = TLS_RECORD_HEAD;
        tls->plain_end = TLS_RECORD_HEAD + length;
    }

    const size_t held = tls->plain_end - tls->plain_at;
    const size_t take = held < size ? held : size;

    memcpy(out, tls->record + tls->plain_at, take);
    tls->plain_at += take;

    return (int)take;
}

bool tls_write(tls_t* tls, const void* data, size_t size)
{
    const uint8_t* bytes = (const uint8_t*)data;

    if (tls->socket < 0)
        return false;

    if (!tls->secure)
        return send_raw(tls, bytes, size);

    while (size)
    {
        const size_t part = size < PLAIN_MAX ? size : PLAIN_MAX;

        if (!send_record(tls, RECORD_DATA, bytes, part))
            return false;

        bytes += part;
        size -= part;
    }

    return true;
}

void tls_close(tls_t* tls)
{
    if (tls->socket >= 0)
        sceNetSocketClose(tls->socket);

    tls->socket = -1;
    secure_zero(&tls->read_keys, sizeof(tls->read_keys));
    secure_zero(&tls->write_keys, sizeof(tls->write_keys));
}
