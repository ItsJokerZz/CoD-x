#pragma once

struct t7_game_args_t
{
    int                count;
    int                local;
    const char* const* values;
};

bool t7_game_args(t7_game_args_t* out);
const char* t7_server_arg(int index);
