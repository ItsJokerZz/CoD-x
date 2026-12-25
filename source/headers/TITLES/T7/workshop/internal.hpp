#pragma once

#include "SHARED/steam/workshop.hpp"

namespace t7_workshop
{
inline constexpr uint32_t WORKSHOP_APP = 311210;
inline constexpr char MOD_TAG[] = "Mod";
inline constexpr int PAGE_ITEMS = WORKSHOP_PAGE_MAX;
inline constexpr int CARD_WIDTH = 352;
inline constexpr int CARD_HEIGHT = 176;
inline constexpr int SHOT_WIDTH = 640;
inline constexpr int SHOT_HEIGHT = 360;
inline constexpr int STRIP_WIDTH = 160;
inline constexpr int STRIP_HEIGHT = 88;
inline constexpr size_t PICTURE_KEY = 48;
inline constexpr size_t THREAD_STACK = 128 * 1024;
inline constexpr size_t THREAD_STACK_ALIGN = 16 * 1024;

struct thread_t
{
    ScePthread thread;
    uint8_t*   stack;
    bool       running;
};

enum class owned_kind_t : uint8_t
{
    All,
    Maps,
    Mods
};

struct owned_item_t
{
    uint64_t id;
    bool     mod;
    char     title[WORKSHOP_TITLE_SIZE];
    char     picture[WORKSHOP_URL_SIZE];
};

struct owned_page_t
{
    owned_item_t items[PAGE_ITEMS];
    int          count;
    uint32_t     total;
};

bool lua_send(const char* lua);
bool thread_begin(thread_t* thread, void* (*entry)(void*), const char* name);
void thread_end(thread_t* thread);

void pictures_start();
void pictures_stop();
bool pictures_ended();
void pictures_again();
void pictures_free();
void pictures_forget_waiting(bool failed);
void pictures_want(const char* key, const char* url, int width, int height);
void pictures_put(const char* key, uint32_t* pixels, int width, int height);
bool pictures_take(char* key, size_t size);

void installs_add(const workshop_item_t& item);
const char* installs_picture(const char* id);
void installs_again(const char* id);
void installs_remove(const char* id);
void installs_publish(bool everything);
void installs_keep();
uint64_t installs_unnamed();
void installs_describe(const workshop_item_t& item);

bool owned_local(uint64_t id);
void owned_list(const char* text, uint32_t page, owned_kind_t kind, owned_page_t* out);
const char* owned_description(uint64_t id);

void account_ask(const char* verb);
void account_frame();
void account_stop();
bool account_running();
bool account_publish(bool everything);

void settings_set(const char* name, const char* value);
bool settings_publish(bool everything);
}
