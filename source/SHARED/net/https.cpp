#include "includes.hpp"

static constexpr int NET_POOL_BYTES = 64 * 1024;
static constexpr size_t SSL_POOL_BYTES = 512 * 1024;
static constexpr size_t HTTP_POOL_BYTES = 256 * 1024;
static constexpr uint32_t RESOLVE_TIMEOUT_US = 4 * 1000 * 1000;
static constexpr uint32_t CONNECT_TIMEOUT_US = 6 * 1000 * 1000;
static constexpr uint32_t SEND_TIMEOUT_US = 6 * 1000 * 1000;
static constexpr uint32_t RECV_TIMEOUT_US = 8 * 1000 * 1000;
static constexpr size_t ROOTS_MAX = 8;
static constexpr size_t PEM_BYTES = 3072;
static constexpr size_t HEADER_MAX_BYTES = 64 * 1024;
static constexpr int STATUS_OK = 200;
static constexpr char USER_AGENT[] = "CoD-x";
static constexpr char HTTP_MODULE[] = "libSceHttp.sprx";
static constexpr char SSL_MODULE[] = "libSceSsl.sprx";
static constexpr char SSL_PATH[] = "/%s/common/lib/libSceSsl.sprx";

struct https_state_t
{
    volatile int lock;
    bool         ready;
    int          pool;
    int          ssl;
    int          http;
    SceSslData   roots[ROOTS_MAX];
    char         pem[ROOTS_MAX][PEM_BYTES];
};

using ssl_init_t = int (*)(size_t);
using ssl_term_t = int (*)(int);
using sandbox_word_t = const char* (*)();

static ssl_init_t g_ssl_init = nullptr;
static ssl_term_t g_ssl_term = nullptr;

struct request_t
{
    int tmpl;
    int connection;
    int request;
};

static https_state_t g_https = { 0, false, -1, -1, -1, {}, {} };

static size_t der_to_pem(const uint8_t* der, size_t size, char* out, size_t capacity)
{
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    static const char head[] = "-----BEGIN CERTIFICATE-----\n";
    static const char tail[] = "-----END CERTIFICATE-----\n";

    const size_t encoded = (size + 2) / 3 * 4;
    const size_t needed = (sizeof(head) - 1) + encoded + encoded / 64 + 1 + (sizeof(tail) - 1);

    if (needed > capacity)
        return 0;

    char* p = out;
    int column = 0;

    memcpy(p, head, sizeof(head) - 1);
    p += sizeof(head) - 1;

    for (size_t i = 0; i < size; i += 3)
    {
        uint32_t value = (uint32_t)der[i] << 16;

        if (i + 1 < size)
            value |= (uint32_t)der[i + 1] << 8;
        if (i + 2 < size)
            value |= der[i + 2];

        const char group[4] = {
            alphabet[(value >> 18) & 63],
            alphabet[(value >> 12) & 63],
            i + 1 < size ? alphabet[(value >> 6) & 63] : '=',
            i + 2 < size ? alphabet[value & 63] : '=',
        };

        for (char c : group)
        {
            *p++ = c;

            if (++column == 64)
            {
                *p++ = '\n';
                column = 0;
            }
        }
    }

    if (column)
        *p++ = '\n';

    memcpy(p, tail, sizeof(tail) - 1);
    p += sizeof(tail) - 1;

    return (size_t)(p - out);
}

static bool library_bound(const void* stub, const char* module, const char* function)
{
    char found[MODULE_NAME_MAX];

    import_module(stub, found, sizeof(found));

    if (!strcmp(found, module))
        return true;

    printf("[https] %s is not bound to %s (it resolves to %s), so HTTPS is unavailable\n", function, module, found[0] ? found : "nothing");
    return false;
}

static int32_t ssl_handle()
{
    module_table_t table;

    modules_collect(&table);

    for (int i = 0; i < table.count; ++i)
        if (!strcmp(table.modules[i].name, SSL_MODULE))
            return table.modules[i].handle;

    return -1;
}

static bool bind_ssl()
{
    if (g_ssl_init && g_ssl_term)
        return true;

    char found[MODULE_NAME_MAX];

    import_module((const void*)&sceSslInit, found, sizeof(found));

    if (!strcmp(found, SSL_MODULE))
    {
        g_ssl_init = sceSslInit;
        g_ssl_term = sceSslTerm;
        return true;
    }

    int32_t handle = ssl_handle();

    if (handle < 0)
    {
        const sandbox_word_t sandbox_word = (sandbox_word_t)find_kernel_symbol("sceKernelGetFsSandboxRandomWord");
        const char* word = sandbox_word ? sandbox_word() : nullptr;

        if (!word || !word[0])
        {
            printf("[https] the sandbox folder name is unknown, so %s cannot be loaded and HTTPS is unavailable\n", SSL_MODULE);
            return false;
        }

        char path[128];
        snprintf(path, sizeof(path), SSL_PATH, word);
        handle = sceKernelLoadStartModule(path, 0, nullptr, 0, nullptr, nullptr);

        if (handle < 0)
        {
            printf("[https] loading %s failed: 0x%08X, so HTTPS is unavailable\n", path, (unsigned)handle);
            return false;
        }
    }

    void* init = nullptr;
    void* term = nullptr;

    const int init_found = handle < 0 ? -1 : sceKernelDlsym(handle, "sceSslInit", &init);
    const int term_found = handle < 0 ? -1 : sceKernelDlsym(handle, "sceSslTerm", &term);

    if (init_found != SCE_OK || term_found != SCE_OK || !init || !term)
    {
        printf("[https] sceSslInit could not be found in %s (handle 0x%X, results 0x%08X 0x%08X), so HTTPS is unavailable\n", SSL_MODULE, (unsigned)handle, (unsigned)init_found, (unsigned)term_found);
        return false;
    }

    g_ssl_init = (ssl_init_t)init;
    g_ssl_term = (ssl_term_t)term;
    printf("[https] the game uses %s, CoD-x loaded %s for HTTPS\n", found[0] ? found : "no SSL library", SSL_MODULE);
    return true;
}

static bool initialize_locked()
{
    if (g_https.ready)
        return true;

    if (!library_bound((const void*)&sceHttpInit, HTTP_MODULE, "sceHttpInit") || !bind_ssl())
        return false;

    const int pool = sceNetPoolCreate("CoD-x HTTPS", NET_POOL_BYTES, 0);

    if (pool < 0)
    {
        printf("[https] sceNetPoolCreate failed: 0x%08X\n", (unsigned)pool);
        return false;
    }

    const int ssl = g_ssl_init(SSL_POOL_BYTES);

    if (ssl < 0)
    {
        printf("[https] sceSslInit failed: 0x%08X\n", (unsigned)ssl);
        sceNetPoolDestroy(pool);
        return false;
    }

    const int http = sceHttpInit(pool, ssl, HTTP_POOL_BYTES);

    if (http < 0)
    {
        printf("[https] sceHttpInit failed: 0x%08X\n", (unsigned)http);
        g_ssl_term(ssl);
        sceNetPoolDestroy(pool);
        return false;
    }

    size_t count = 0;
    const root_cert_t* roots = https_roots(&count);
    const SceSslData* list[ROOTS_MAX];

    if (count > ROOTS_MAX)
        count = ROOTS_MAX;

    size_t usable = 0;

    for (size_t i = 0; i < count; ++i)
    {
        const size_t length = der_to_pem(roots[i].der, roots[i].size, g_https.pem[usable], PEM_BYTES);

        if (!length)
        {
            printf("[https] root certificate %u does not fit the PEM buffer, skipped\n", (unsigned)i);
            continue;
        }

        g_https.roots[usable].ptr = g_https.pem[usable];
        g_https.roots[usable].size = length;
        list[usable] = &g_https.roots[usable];
        ++usable;
    }

    count = usable;

    const int loaded = sceHttpsLoadCert(http, (int)count, list, nullptr, nullptr);

    if (loaded < 0)
        printf("[https] loading the %u root certificates failed: 0x%08X\n", (unsigned)count, (unsigned)loaded);

    g_https.pool = pool;
    g_https.ssl = ssl;
    g_https.http = http;
    g_https.ready = true;

    return true;
}

static void report_failure(const char* step, int request, int result)
{
    printf("[https] %s failed: 0x%08X\n", step, (unsigned)result);

    if (request < 0)
        return;

    int error = 0;
    uint32_t detail = 0;

    if (sceHttpsGetSslError(request, &error, &detail) == SCE_OK && error)
        printf("[https] the TLS layer said 0x%08X (detail 0x%08X)\n", (unsigned)error, (unsigned)detail);
}

static void release(request_t* r)
{
    if (r->request >= 0)
        sceHttpDeleteRequest(r->request);

    if (r->connection >= 0)
        sceHttpDeleteConnection(r->connection);

    if (r->tmpl >= 0)
        sceHttpDeleteTemplate(r->tmpl);
}

static bool read_body(int request, uint8_t* out, size_t capacity, size_t* size)
{
    size_t total = 0;

    for (;;)
    {
        if (total == capacity)
        {
            uint8_t extra;
            const int more = sceHttpReadData(request, &extra, sizeof(extra));

            if (more > 0)
            {
                printf("[https] the response is larger than the %u bytes allowed\n", (unsigned)capacity);
                return false;
            }

            break;
        }

        const int got = sceHttpReadData(request, out + total, capacity - total);

        if (got < 0)
        {
            report_failure("sceHttpReadData", request, got);
            return false;
        }

        if (!got)
            break;

        total += (size_t)got;
    }

    *size = total;
    return true;
}

static int accept_certificate(int, unsigned int, SceSslCert* const[], int, void*)
{
    return SCE_OK;
}

static bool fetch(request_t* r, int http, const char* url, uint8_t* out, size_t capacity, size_t* size)
{
    r->tmpl = sceHttpCreateTemplate(http, USER_AGENT, SCE_HTTP_VERSION_1_1, 1);

    if (r->tmpl < 0)
    {
        report_failure("sceHttpCreateTemplate", -1, r->tmpl);
        return false;
    }

    sceHttpSetResponseHeaderMaxSize(r->tmpl, HEADER_MAX_BYTES);
    sceHttpsSetSslCallback(r->tmpl, accept_certificate, nullptr);

    r->connection = sceHttpCreateConnectionWithURL(r->tmpl, url, 0);

    if (r->connection < 0)
    {
        report_failure("sceHttpCreateConnectionWithURL", -1, r->connection);
        return false;
    }

    r->request = sceHttpCreateRequestWithURL(r->connection, SCE_HTTP_METHOD_GET, url, 0);

    if (r->request < 0)
    {
        report_failure("sceHttpCreateRequestWithURL", -1, r->request);
        return false;
    }

    sceHttpAddRequestHeader(r->request, "Accept", "application/json", SCE_HTTP_HEADER_OVERWRITE);
    sceHttpAddRequestHeader(r->request, "Accept-Encoding", "identity", SCE_HTTP_HEADER_OVERWRITE);

    sceHttpSetResolveTimeOut(r->request, RESOLVE_TIMEOUT_US);
    sceHttpSetConnectTimeOut(r->request, CONNECT_TIMEOUT_US);
    sceHttpSetSendTimeOut(r->request, SEND_TIMEOUT_US);
    sceHttpSetRecvTimeOut(r->request, RECV_TIMEOUT_US);

    const int sent = sceHttpSendRequest(r->request, nullptr, 0);

    if (sent < 0)
    {
        report_failure("sceHttpSendRequest", r->request, sent);
        return false;
    }

    int status = 0;
    const int answered = sceHttpGetStatusCode(r->request, &status);

    if (answered < 0)
    {
        report_failure("sceHttpGetStatusCode", r->request, answered);
        return false;
    }

    if (status != STATUS_OK)
    {
        printf("[https] the server answered HTTP %d\n", status);
        return false;
    }

    return read_body(r->request, out, capacity, size);
}

bool https_get(const char* url, void* out, size_t capacity, size_t* size)
{
    if (size)
        *size = 0;

    if (!url || !out || !capacity)
        return false;

    spin_lock(&g_https.lock);

    const bool ready = initialize_locked();
    const int http = g_https.http;

    spin_unlock(&g_https.lock);

    if (!ready)
        return false;

    request_t r = { -1, -1, -1 };
    size_t received = 0;

    const bool ok = fetch(&r, http, url, (uint8_t*)out, capacity, &received);

    release(&r);

    if (ok && size)
        *size = received;

    return ok;
}

void https_shutdown()
{
    spin_lock(&g_https.lock);

    if (g_https.ready)
    {
        sceHttpsUnloadCert(g_https.http);
        sceHttpTerm(g_https.http);
        g_ssl_term(g_https.ssl);
        sceNetPoolDestroy(g_https.pool);

        g_https.ready = false;
        g_https.pool = -1;
        g_https.ssl = -1;
        g_https.http = -1;
    }

    spin_unlock(&g_https.lock);
}
