#pragma once

inline constexpr size_t LUA_STATE_TOP = 72;
inline constexpr size_t LUA_STATE_BASE = 80;
inline constexpr size_t LUA_SLOT_SIZE = 16;
inline constexpr uint32_t LUA_TYPE_MASK = 0xF;

enum lua_type_t : uint8_t
{
    LUA_NIL = 0,
    LUA_BOOL = 1,
    LUA_LIGHTUSERDATA = 2,
    LUA_NUMBER = 3,
    LUA_STRING = 4,
    LUA_USERDATA = 7
};

int lua_argc(uintptr_t state);
int lua_arg_type(uintptr_t state, int index);
bool lua_arg_bool(uintptr_t state, int index, bool* out);
bool lua_arg_number(uintptr_t state, int index, float* out);
bool lua_arg_int(uintptr_t state, int index, int32_t* out);
size_t lua_arg_string(uintptr_t state, int index, char* out, size_t capacity);
bool lua_set_arg_int(uintptr_t state, int index, int32_t value);

bool lua_push_nil(uintptr_t state);
bool lua_push_bool(uintptr_t state, bool value);
bool lua_push_number(uintptr_t state, float value);
