#pragma once

struct localize_entry_t
{
    const char* value;
    const char* name;
};

bool localize_load(const char* text, const char* fallback_section);
void localize_select(const char* section);
const char* localize_section_for_yes(const char* yes, const char* fallback);
const localize_entry_t* localize_find(const char* name);
