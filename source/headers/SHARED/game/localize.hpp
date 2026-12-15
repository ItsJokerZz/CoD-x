#pragma once

inline constexpr int LOCALIZE_SECTIONS_MAX = 16;
inline constexpr int LOCALIZE_KEYS_MAX = 512;

struct localize_entry_t
{
    const char* value;
    const char* name;
};

bool localize_load(const char* text, const char* fallback_section);
void localize_select(const char* section);
const char* localize_section();
const char* localize_section_for_yes(const char* yes, const char* fallback);
const localize_entry_t* localize_find(const char* name);
int localize_section_count();
int localize_key_count();
int localize_entry_count();
