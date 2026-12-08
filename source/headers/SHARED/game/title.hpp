#pragma once

struct title_t
{
    game        id;
    const char* name;
    bool        (*install)();
    void        (*tick)();
    void        (*uninstall)();
};

bool title_start(const title_t* title);
void title_stop();
