#include "includes.hpp"
#include <pthread_np.h>

using thread_exit_t = void (*)(void*);
using stack_fail_t = void (*)();

extern "C" void __stack_chk_fail();

static void* g_create = nullptr;
static void* g_create_posix = nullptr;
static void* g_exit = nullptr;
static void* g_stack_fail = nullptr;
static bool g_hooked = false;
static bool g_first_frame = false;

static int create_d(ScePthread* thread, const ScePthreadAttr* attr, void* (*entry)(void*), void* arg, const char* name)
{
    return crash_thread_create((crash_thread_create_t)g_create, thread, attr, entry, arg, name);
}

static int create_posix_d(ScePthread* thread, const ScePthreadAttr* attr, void* (*entry)(void*), void* arg, const char* name)
{
    return crash_thread_create((crash_thread_create_t)g_create_posix, thread, attr, entry, arg, name);
}

static void exit_d(void* value)
{
    crash_stack_release_current();
    ((thread_exit_t)g_exit)(value);
}

static void stack_fail_d()
{
    crash_note_call("__stack_chk_fail()", "a stack buffer overrun was caught in the function that called it", (uintptr_t)__builtin_return_address(0), (uintptr_t)__builtin_frame_address(0));
    ((stack_fail_t)g_stack_fail)();
}

static bool hook_kernel_call(const char* name, const void* import, void* detour, void** original)
{
    void* const bound = find_kernel_import(import);

    if (bound && import_slot(bound))
        return hook_import(name, bound, detour, original);

    return hook_kernel_import(name, detour, original);
}

bool crash_hook_threads()
{
    if (g_hooked)
        return true;

    const bool create = hook_kernel_call("scePthreadCreate", (const void*)&scePthreadCreate, (void*)create_d, &g_create);
    const bool posix = hook_kernel_call("pthread_create_name_np", (const void*)&pthread_create_name_np, (void*)create_posix_d, &g_create_posix);
    const bool leave = hook_kernel_call("scePthreadExit", (const void*)&scePthreadExit, (void*)exit_d, &g_exit);
    const bool stack = hook_kernel_call("__stack_chk_fail", (const void*)&__stack_chk_fail, (void*)stack_fail_d, &g_stack_fail);

    g_hooked = create || posix || leave || stack;

    printf("[crash] game threads get emergency stacks (scePthreadCreate %s, pthread_create_name_np %s, scePthreadExit %s); stack overruns are logged %s; %d game import slots found\n",
        create ? "on" : "FAILED", posix ? "on" : "FAILED", leave ? "on" : "FAILED", stack ? "on" : "FAILED", import_slot_count());

    return create;
}

void crash_threads_frame()
{
    if (g_first_frame)
        return;

    g_first_frame = true;

    if (!crash_stacks_available())
        return;

    const bool main_stack = crash_stack_install_current();

    printf("[crash] the main thread %s an emergency stack, %d threads have one\n", main_stack ? "has" : "could not get", crash_stack_count());
}
