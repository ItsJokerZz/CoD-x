#include "includes.hpp"
extern "C"
{
#if __has_include("third_party/7zip/C/LzmaDec.h")
#include "third_party/7zip/C/LzmaDec.h"
#else
#include "third_party/lzma/LzmaDec.h"
#endif
}

__asm__(
    ".pushsection .rodata\n"
    ".balign 16\n"
    ".global codx_embed_pack\n"
    ".hidden codx_embed_pack\n"
    "codx_embed_pack:\n"
    ".incbin \"" CODX_EMBED_PACK "\"\n"
    ".global codx_embed_pack_end\n"
    ".hidden codx_embed_pack_end\n"
    "codx_embed_pack_end:\n"
    ".popsection\n");

struct embed_title_t
{
    const char* tag;
    size_t      embed_size;
    uint8_t*    memory_end;
};

#include CODX_EMBED_LAYOUT

extern "C" uint8_t codx_embed_overlay[] __attribute__((visibility("hidden")));
extern "C" uint8_t __codx_title_bss[] __attribute__((visibility("hidden")));

extern "C" const uint8_t codx_embed_pack[];
extern "C" const uint8_t codx_embed_pack_end[];

struct embed_record_t
{
    uint8_t*    dest;
    uint64_t    size;
    const char* path;
};

extern "C" embed_record_t __start_codx_embed[] __attribute__((weak));
extern "C" embed_record_t __stop_codx_embed[] __attribute__((weak));

static constexpr char PACK_MAGIC[4] = { 'C', 'X', 'P', 'K' };
static constexpr size_t PACK_HEADER = 8;
static constexpr size_t INDEX_HEADER = 4;
static constexpr size_t ENTRY_FIXED = 10;
static constexpr size_t ALONE_HEADER = 13;

static bool g_unpacked = false;
static bool g_tried = false;

static constexpr char DATA_ROOT_PREFIX[] = "source/data/";
static constexpr game TITLE_FOLDERS[] = { game::IW6, game::S1, game::H1, game::T7 };

static bool other_title_file(const char* path)
{
    if (strncmp(path, DATA_ROOT_PREFIX, sizeof(DATA_ROOT_PREFIX) - 1))
        return false;

    const char* const folder = path + sizeof(DATA_ROOT_PREFIX) - 1;
    const char* const slash = strchr(folder, '/');

    if (!slash)
        return false;

    const size_t length = (size_t)(slash - folder);

    for (const game id : TITLE_FOLDERS)
    {
        const char* const tag = game_tag(id);

        if (id != g_game && tag && strlen(tag) == length && !strncmp(folder, tag, length))
            return true;
    }

    return false;
}

static uint32_t index_u32(const uint8_t* at)
{
    return read_u32(at);
}

static bool find_entry(const uint8_t* data, size_t size, const char* path, const uint8_t** out, uint32_t* out_size)
{
    if (size < INDEX_HEADER)
        return false;

    const uint32_t count = index_u32(data);
    size_t at = INDEX_HEADER;
    const size_t length = strlen(path);

    for (uint32_t i = 0; i < count; ++i)
    {
        if (at + ENTRY_FIXED > size)
            return false;

        const uint16_t name_length = (uint16_t)(data[at] | (data[at + 1] << 8));
        const uint32_t offset = index_u32(data + at + 2);
        const uint32_t bytes = index_u32(data + at + 6);
        const char* const name = (const char*)(data + at + ENTRY_FIXED);

        if (at + ENTRY_FIXED + name_length > size)
            return false;

        if (name_length == length && !memcmp(name, path, length))
        {
            if ((size_t)offset + bytes > size)
                return false;

            *out = data + offset;
            *out_size = bytes;
            return true;
        }

        at += ENTRY_FIXED + name_length;
    }

    return false;
}

static constexpr size_t EMBED_PAGE = 0x4000;

static size_t give_back(uintptr_t start, uintptr_t end)
{
    start = (start + EMBED_PAGE - 1) & ~(EMBED_PAGE - 1);
    end &= ~(EMBED_PAGE - 1);

    if (start >= end)
        return 0;

    const int unmapped = sceKernelMunmap((void*)start, end - start);

    if (unmapped >= 0)
        return end - start;

    const int released = sceKernelReleaseFlexibleMemory((void*)start, end - start);

    if (released >= 0)
        return end - start;

    log_warning("memory", "%u KB could not be given back (0x%08X, 0x%08X)", (unsigned)((end - start) / 1024), (unsigned)unmapped, (unsigned)released);
    return 0;
}

static constexpr size_t FLEXIBLE_PLENTY = 128ull * 1024 * 1024;
static constexpr size_t DIRECT_ALIGN = 0x10000;

static size_t move_to_direct(uintptr_t start, uintptr_t end)
{
    start = (start + EMBED_PAGE - 1) & ~(EMBED_PAGE - 1);
    end &= ~(EMBED_PAGE - 1);

    if (start >= end)
        return 0;

    const size_t size = end - start;
    off_t physical = 0;
    void* copy = nullptr;

    if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), size, DIRECT_ALIGN, SCE_KERNEL_WB_ONION, &physical) < 0)
        return 0;

    if (sceKernelMapDirectMemory(&copy, size, SCE_KERNEL_PROT_CPU_RW, 0, physical, EMBED_PAGE) < 0 || !copy)
    {
        sceKernelReleaseDirectMemory(physical, size);
        return 0;
    }

    memcpy(copy, (const void*)start, size);
    sceKernelMunmap(copy, size);

    void* at = (void*)start;
    const int mapped = sceKernelMapDirectMemory(&at, size, SCE_KERNEL_PROT_CPU_RW, SCE_KERNEL_MAP_FIXED, physical, EMBED_PAGE);

    if (mapped < 0)
    {
        sceKernelReleaseDirectMemory(physical, size);
        log_warning("memory", "%u KB of CoD-x's own data could not be moved out of the game's memory (0x%08X)", (unsigned)(size / 1024), (unsigned)mapped);
        return 0;
    }

    return size;
}

static size_t free_flexible()
{
    size_t size = 0;

    sceKernelAvailableFlexibleMemorySize(&size);
    return size;
}

void embed_trim()
{
    const char* const tag = g_game == game::Unsupported ? nullptr : game_tag(g_game);
    uintptr_t title_used = (uintptr_t)__codx_title_bss;
    uintptr_t title_end = title_used;
    size_t embed_used = 0;
    bool known = !tag;

    for (const embed_title_t& title : EMBED_TITLES)
    {
        const uintptr_t end = (uintptr_t)title.memory_end;

        if (end > title_end)
            title_end = end;

        if (tag && !strcmp(tag, title.tag))
        {
            title_used = end;
            embed_used = title.embed_size;
            known = true;
        }
    }

    if (!known)
        return;

    const size_t before = free_flexible();
    const uintptr_t embed = (uintptr_t)codx_embed_overlay;
    const size_t given = give_back(title_used, title_end) + give_back(embed + embed_used, embed + EMBED_OVERLAY_SIZE);

    size_t moved = 0;

    if (g_game == game::T7 && free_flexible() < FLEXIBLE_PLENTY)
        moved = move_to_direct((uintptr_t)__codx_title_bss, title_used) + move_to_direct(embed, embed + embed_used);

    log_info("memory", "%u KB of unused memory given back and %u KB moved, free: %u KB before, %u KB after", (unsigned)(given / 1024), (unsigned)(moved / 1024),
        (unsigned)(before / 1024), (unsigned)(free_flexible() / 1024));
}

static void* lzma_alloc(ISzAllocPtr, size_t size)
{
    return codx_malloc(size);
}

static void lzma_free(ISzAllocPtr, void* address)
{
    codx_free(address);
}

static bool decode(const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size)
{
    if (in_size < ALONE_HEADER)
        return false;

    const ISzAlloc alloc = { lzma_alloc, lzma_free };
    SizeT out_length = out_size;
    SizeT in_length = in_size - ALONE_HEADER;
    ELzmaStatus status = LZMA_STATUS_NOT_SPECIFIED;
    const SRes result = LzmaDecode(out, &out_length, in + ALONE_HEADER, &in_length, in, LZMA_PROPS_SIZE, LZMA_FINISH_ANY, &status, &alloc);

    return result == SZ_OK && out_length == out_size;
}

bool embed_decode(const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size)
{
    return in && out && decode(in, in_size, out, out_size);
}

bool embed_unpack()
{
    if (g_tried)
        return g_unpacked;

    g_tried = true;

    const size_t packed = (size_t)(codx_embed_pack_end - codx_embed_pack);

    if (packed < PACK_HEADER || memcmp(codx_embed_pack, PACK_MAGIC, sizeof(PACK_MAGIC)))
    {
        log_warning("embed", "the packed data is missing or damaged");
        return false;
    }

    const uint32_t size = read_u32(codx_embed_pack + 4);
    size_t mapped = 0;
    uint8_t* const data = (uint8_t*)pages_map(size, &mapped);

    if (!data)
    {
        log_warning("embed", "no memory to unpack %u bytes of data", size);
        return false;
    }

    if (!decode(codx_embed_pack + PACK_HEADER, packed - PACK_HEADER, data, size))
    {
        pages_unmap(data, mapped);
        log_warning("embed", "the packed data could not be unpacked");
        return false;
    }

    int missing = 0;

    for (embed_record_t* record = __start_codx_embed; record && record < __stop_codx_embed; ++record)
    {
        if (other_title_file(record->path))
            continue;

        const uint8_t* source = nullptr;
        uint32_t bytes = 0;

        if (!find_entry(data, size, record->path, &source, &bytes) || bytes != record->size)
        {
            log_warning("embed", "%s is not in the packed data", record->path);
            ++missing;
            continue;
        }

        memcpy(record->dest, source, bytes);
    }

    pages_unmap(data, mapped);
    give_back((uintptr_t)codx_embed_pack, (uintptr_t)codx_embed_pack_end);
    g_unpacked = missing == 0;
    return g_unpacked;
}
