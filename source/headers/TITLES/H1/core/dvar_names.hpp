#pragma once

void h1_dvar_names_build();
const char* h1_dvar_name(uintptr_t dvar);
bool h1_dvar_text(uintptr_t dvar, size_t slot, char* out, size_t size);
void h1_dvar_set_string(const char* name, const char* value);
uintptr_t h1_dvar_register_bool(const char* name, bool value, uint32_t flags);
uintptr_t h1_dvar_register_string(const char* name, const char* value, uint32_t flags);
