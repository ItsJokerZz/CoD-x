#pragma once

#include "SHARED/core/bytes.hpp"

int run_thread(void* (*entry)(void*), const char* name);
bool thread_start(ScePthread* thread, void* (*entry)(void*), const char* name, size_t stack, bool detached);
bool thread_start_background(ScePthread* thread, void* (*entry)(void*), const char* name, void* stack, size_t stack_size);

bool is_ps5();
const char* platform_text();
void boot_mark(const char* what);

void* find_kernel_symbol(const char* name);
void* find_kernel_import(const void* import);
void* find_symbol_nth(const char* name, int index);

void notify(const char* format, ...) __attribute__((format(printf, 1, 2)));

void log_block(const char* text, size_t size);
void log_flush();
inline constexpr int LOG_KIND_PRINT = 0;
inline constexpr int LOG_KIND_CONSOLE = 2;
inline constexpr int LOG_KIND_CHAT = 3;

void log_ring_add(int kind, const char* text);
void log_ring_clear();
void log_engine_print(const char* format, int level, int channel, void* args);
size_t log_ring_read(uint32_t since, char* out, size_t capacity);

inline uintptr_t thread_pointer()
{
    uintptr_t value;

    __asm__ volatile("movq %%fs:0, %0" : "=r"(value));

    return value;
}

inline void spin_lock(volatile int* lock)
{
    while (__sync_lock_test_and_set(lock, 1))
        scePthreadYield();
}

inline void spin_unlock(volatile int* lock)
{
    __sync_lock_release(lock);
}

inline void secure_zero(void* data, size_t size)
{
    volatile uint8_t* bytes = (volatile uint8_t*)data;

    while (size--)
        *bytes++ = 0;
}

template <typename Key>
int sorted_find(int count, uint32_t id, Key key)
{
    int low = 0;
    int high = count - 1;

    while (low <= high)
    {
        const int mid = (low + high) / 2;
        const uint32_t at = key(mid);

        if (at == id)
            return mid;

        if (at < id)
            low = mid + 1;
        else
            high = mid - 1;
    }

    return -1;
}

int ids_find(const uint32_t* ids, int count, uint32_t id);
int ids_sort_unique(uint32_t* ids, int count);


inline uint64_t time_since(uint64_t now, uint64_t then)
{
    return now > then ? now - then : 0;
}

inline void ip_port_text(const uint8_t ip[4], uint16_t port, char* out, size_t size)
{
    snprintf(out, size, "%u.%u.%u.%u:%u", ip[0], ip[1], ip[2], ip[3], port);
}

