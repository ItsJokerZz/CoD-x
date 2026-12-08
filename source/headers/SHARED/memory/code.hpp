#pragma once

bool in_module(uintptr_t address, size_t size);
bool in_exec(uintptr_t address, size_t size);

uintptr_t rel32_target(uintptr_t insn);
uintptr_t rip_target(uintptr_t insn, size_t disp_at, size_t length);
uintptr_t thunk_slot(uintptr_t thunk);
uintptr_t thunk_target(uintptr_t thunk);
uintptr_t import_target(uintptr_t import);
void* resolve_import(const void* stub, const char* name);
int import_slot_count();
uintptr_t import_slot(const void* function);
int import_slots_lazy();
