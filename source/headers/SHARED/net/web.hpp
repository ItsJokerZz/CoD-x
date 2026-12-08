#pragma once

inline constexpr size_t WEB_REPLY_MAX = 112 * 1024;
inline constexpr int WEB_ROUTES_MAX = 24;

struct web_request_t
{
    const char* method;
    const char* path;
    const char* query;
    const char* body;
    size_t      body_size;
    bool        marked;
};

struct web_reply_t
{
    int         status;
    const char* type;
    char*       data;
    size_t      size;
    size_t      capacity;
};

using web_handler_t = void (*)(const web_request_t& request, web_reply_t* reply);

bool web_route(const char* path, const char* type, const char* text);
bool web_handle(const char* path, web_handler_t handler);

bool web_start(uint16_t first_port, int attempts);
void web_stop();
uint16_t web_port();

bool web_reply_append(web_reply_t* reply, const char* data, size_t size);
bool web_reply_printf(web_reply_t* reply, const char* format, ...) __attribute__((format(printf, 2, 3)));
bool web_query_get(const char* query, const char* key, char* out, size_t size);
