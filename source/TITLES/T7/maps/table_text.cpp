#include "TITLES/T7/includes.hpp"

struct kept_text_t
{
    kept_text_t* next;
    uint32_t     hash;
    char         text[1];
};

static constexpr uint32_t BUCKETS = 256;
static constexpr uint64_t GAME_SIZE = 0x10000000;
static constexpr size_t ROW_TEXTS[] = { 8, 16, 24, 32, 40, 48, 64 };

static void* attachmentTableRow_s = nullptr;
static kept_text_t* g_buckets[BUCKETS] = {};
static uintptr_t g_base = 0;
static volatile int g_lock = 0;

static const char* keep(const char* text)
{
    const size_t length = strlen(text);
    const uint32_t hash = fnv1a(text, length);
    kept_text_t*& first = g_buckets[hash % BUCKETS];

    for (const kept_text_t* kept = first; kept; kept = kept->next)
        if (kept->hash == hash && !strcmp(kept->text, text))
            return kept->text;

    kept_text_t* const kept = (kept_text_t*)codx_malloc(sizeof(kept_text_t) + length);

    if (!kept)
        return "";

    kept->hash = hash;
    memcpy(kept->text, text, length + 1);
    kept->next = first;
    first = kept;

    return kept->text;
}

static uint64_t attachmentTableRow_d(HOOK_ARGS)
{
    const uint64_t filled = ((hook_passthrough_t)attachmentTableRow_s)(HOOK_FORWARD);

    if (!(uint8_t)filled || !a3)
        return filled;

    spin_lock(&g_lock);

    for (const size_t at : ROW_TEXTS)
    {
        const char** const text = (const char**)(a3 + at);

        if (*text && (uintptr_t)*text - g_base >= GAME_SIZE)
            *text = keep(*text);
    }

    spin_unlock(&g_lock);

    return filled;
}

void t7_table_text_install()
{
    g_base = (uintptr_t)get_base_address();

    if (!HOOK(attachmentTableRow, g_base + t7_addr::maps::attachmentTableRow))
        log_error("maps", "switching modes with a mod can crash, the attachment table hook failed");
}
