#pragma once

using crash_filter_t = bool (*)(int signal, uint64_t fault, uint64_t rip);
using crash_watch_t = bool (*)(int signal, uint64_t fault, uint64_t rip, uint64_t rsp);
using crash_thread_create_t = int (*)(ScePthread* thread, const ScePthreadAttr* attr, void* (*entry)(void*), void* arg, const char* name);

bool crash_install();
void crash_check();
void crash_uninstall();

void crash_set_notes(crash_notes_t notes);
void crash_set_filter(crash_filter_t filter);
void crash_set_quiet(crash_filter_t quiet);
void crash_set_watch(crash_watch_t watch);
bool crash_frames_started();
uint64_t crash_frame_age();

bool crash_stack_install_current();
void crash_stack_release_current();
bool crash_stacks_available();
size_t crash_stack_pool_bytes();
void crash_note_call(const char* function, const char* meaning, uintptr_t caller, uintptr_t frame);
void crash_frame_tick();
void crash_boot_watch();
bool crash_hook_threads();
void crash_threads_frame();
void crash_stall_thread(const ScePthread* slot, const char* name);
int crash_thread_create(crash_thread_create_t create, ScePthread* thread, const ScePthreadAttr* attr, void* (*entry)(void*), void* arg, const char* name);
