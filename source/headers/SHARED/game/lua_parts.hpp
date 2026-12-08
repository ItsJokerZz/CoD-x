#pragma once

struct lua_part_t
{
    const char* name;
    const char* text;
};

struct lua_script_parts_t
{
    const char*       file;
    const lua_part_t* parts;
    size_t            count;
    char*             joined;
};

#define LUA_PARTS(list) list, sizeof(list) / sizeof((list)[0]), nullptr

const char* lua_parts_join(lua_script_parts_t* script);
int lua_parts_locate(const lua_script_parts_t* script, int line, const char** part);
void lua_parts_explain(const lua_script_parts_t* script, const char* folder, const char* message);
