#pragma once

inline constexpr size_t HTTP_URL_SIZE = 1024;
inline constexpr size_t HTTP_BUFFER_SIZE = 32 * 1024;
inline constexpr int HTTP_NO_ANSWER = -1;

struct http_url_t
{
    char     host[TLS_HOST_SIZE];
    char     path[HTTP_URL_SIZE];
    uint16_t port;
    bool     secure;
};

struct http_t
{
    tls_t      tls;
    http_url_t at;
    net_stop_t stopped;
    bool       checked;
    bool       open;
    bool       keep;
    bool       chunked;
    bool       sized;
    bool       done;
    uint64_t   left;
    uint64_t   total;
    size_t     buffer_at;
    size_t     buffer_end;
    uint8_t    buffer[HTTP_BUFFER_SIZE];
};

http_t* http_create(net_stop_t stopped, bool checked = false);
void http_free(http_t* http);

bool http_url_split(const char* url, http_url_t* out);
bool http_url_escape(const char* text, char* out, size_t size);

int http_get(http_t* http, const char* url, uint64_t from = 0, uint64_t to = 0);
int http_post(http_t* http, const char* url, const char* form);
int http_read(http_t* http, void* out, size_t size);
bool http_read_all(http_t* http, void* out, size_t size);
uint8_t* http_body(http_t* http, size_t max, size_t* size);
