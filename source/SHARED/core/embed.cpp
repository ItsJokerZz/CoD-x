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
    if (g_unpacked)
        return true;

    const size_t packed = (size_t)(codx_embed_pack_end - codx_embed_pack);

    if (packed < PACK_HEADER || memcmp(codx_embed_pack, PACK_MAGIC, sizeof(PACK_MAGIC)))
    {
        printf("[embed] the packed data is missing or damaged\n");
        return false;
    }

    const uint32_t size = read_u32(codx_embed_pack + 4);
    const size_t mapped = ((size_t)size + EMBED_PAGE - 1) & ~(EMBED_PAGE - 1);
    void* region = nullptr;
    uint8_t* const data = sceKernelMmap(nullptr, mapped ? mapped : EMBED_PAGE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0, &region) >= 0 && region != MAP_FAILED ? (uint8_t*)region : nullptr;

    if (!data)
    {
        printf("[embed] no memory to unpack %u bytes of data\n", size);
        return false;
    }

    if (!decode(codx_embed_pack + PACK_HEADER, packed - PACK_HEADER, data, size))
    {
        sceKernelMunmap(data, mapped ? mapped : EMBED_PAGE);
        printf("[embed] the packed data could not be unpacked\n");
        return false;
    }

    int missing = 0;

    for (embed_record_t* record = __start_codx_embed; record && record < __stop_codx_embed; ++record)
    {
        const uint8_t* source = nullptr;
        uint32_t bytes = 0;

        if (!find_entry(data, size, record->path, &source, &bytes) || bytes != record->size)
        {
            printf("[embed] %s is not in the packed data\n", record->path);
            ++missing;
            continue;
        }

        memcpy(record->dest, source, bytes);
    }

    sceKernelMunmap(data, mapped ? mapped : EMBED_PAGE);
    g_unpacked = missing == 0;
    return g_unpacked;
}
