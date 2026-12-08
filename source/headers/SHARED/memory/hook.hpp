#pragma once

#define HOOK(name, target) hook_function(#name, target, (void*)name##_d, (void**)&name##_s)
#define HOOK_CHECKED(name, target, expect) hook_function_checked(#name, target, expect, (void*)name##_d, (void**)&name##_s)
#define HOOK_POINTER(name, slot) hook_pointer(#name, slot, (void*)name##_d, (void**)&name##_s)
#define HOOK_IMPORT(name) hook_import(#name, (const void*)import_target((uintptr_t)&name), (void*)name##_d, (void**)&name##_s)

#define HOOK_ARGS uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7
#define HOOK_FORWARD a1, a2, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7

using hook_passthrough_t = uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double, double, double, double, double);

struct hook_context_t
{
    uint64_t r15;
    uint64_t r14;
    uint64_t r13;
    uint64_t r12;
    uint64_t r11;
    uint64_t r10;
    uint64_t r9;
    uint64_t r8;
    uint64_t rdi;
    uint64_t rsi;
    uint64_t rbp;
    uint64_t rbx;
    uint64_t rdx;
    uint64_t rcx;
    uint64_t rax;
    uint64_t flags;
};

using hook_mid_t = uintptr_t (*)(hook_context_t* context);

bool hook_mid(const char* name, uint64_t target, hook_mid_t handler);
bool hook_function(const char* name, uint64_t target, void* detour, void** stub_slot);
bool hook_function_checked(const char* name, uint64_t target, const char* expect, void* detour, void** stub_slot);
bool hook_pointer(const char* name, uint64_t slot, void* detour, void** original_slot);
bool hook_import(const char* name, const void* function, void* detour, void** original_slot);
bool hook_kernel_import(const char* name, void* detour, void** original_slot);
void hook_release_all();
