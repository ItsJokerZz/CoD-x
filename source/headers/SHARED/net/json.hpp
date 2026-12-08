#pragma once

struct json_t
{
    const char* cur;
    const char* end;
};

void json_init(json_t* json, const char* data, size_t size);

bool json_object(json_t* json);
bool json_member(json_t* json, char* key, size_t size);
bool json_array(json_t* json);
bool json_item(json_t* json);

bool json_string(json_t* json, char* out, size_t size);
bool json_integer(json_t* json, int64_t* out);
bool json_boolean(json_t* json, bool* out);
bool json_skip(json_t* json);
