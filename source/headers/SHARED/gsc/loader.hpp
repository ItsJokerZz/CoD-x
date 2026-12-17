#pragma once

#include <stddef.h>

struct iw_gsc_builtin_t
{
    const char* name;
    const unsigned char* text;
    const unsigned char* end;
    bool (*wanted)();
};

bool iw_gsc_loader_install();
uint64_t iw_gsc_find(uint32_t type, const char* name);
void iw_gsc_load_scripts();
void iw_gsc_run_main();
void iw_gsc_run_init();
void iw_gsc_set_builtins(const iw_gsc_builtin_t* list, int count);
