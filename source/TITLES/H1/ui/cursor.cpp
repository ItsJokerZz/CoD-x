#include "TITLES/H1/includes.hpp"

EMBED_RODATA(h1_cursor_png, "source/data/H1/cursor.png");

using pmem_alloc_t = void* (*)(size_t size, size_t align, int pool, int source);
using image_reset_t = void (*)(void* image);

static constexpr char CURSOR_NAME[] = "ui_cursor";
static constexpr char BASE_MATERIAL[] = "white";
static constexpr int SIDE = 64;
static constexpr int BYTES_PER_TEXEL = 4;
static constexpr size_t PIXEL_BYTES = SIDE * SIDE * BYTES_PER_TEXEL;
static constexpr size_t PIXEL_ALIGN = 4096;
static constexpr int PIXEL_POOL = 0;
static constexpr int PIXEL_SOURCE = 1;
static constexpr int TILE = 8;
static constexpr size_t CACHE_LINE = 64;
static constexpr size_t MATERIAL_SIZE = 1048;
static constexpr size_t MATERIAL_NAME = 0;
static constexpr size_t MATERIAL_TEXTURE_COUNT = 512;
static constexpr size_t MATERIAL_TEXTURES = 528;
static constexpr size_t TEXTURE_DEF_SIZE = 16;
static constexpr size_t TEXTURE_DEF_IMAGE = 8;
static constexpr int TEXTURES_MAX = 8;
static constexpr size_t IMAGE_SIZE = 104;
static constexpr size_t IMAGE_FORMAT = 32;
static constexpr size_t IMAGE_DATA_SIZE = 40;
static constexpr size_t IMAGE_WIDTH = 44;
static constexpr size_t IMAGE_HEIGHT = 46;
static constexpr size_t IMAGE_DEPTH = 48;
static constexpr size_t IMAGE_ELEMENTS = 50;
static constexpr size_t IMAGE_MIPS = 52;
static constexpr size_t IMAGE_STREAMED = 53;
static constexpr size_t IMAGE_STREAM_DATA = 56;
static constexpr size_t IMAGE_NAME = 96;
static constexpr uint32_t DATA_FORMAT = 10;
static constexpr uint32_t NUMBER_FORMAT = 0;
static constexpr uint32_t CHANNEL_SELECT = 4012;
static constexpr uint32_t TILE_MODE = 13;
static constexpr uint32_t TEXTURE_TYPE_2D = 9;
static constexpr int RETRY_FRAMES = 60;
static constexpr uintptr_t POOL_ENTRIES = 8;
static constexpr size_t STREAM_RECORD_SIZE = 40;

static uint8_t* g_material = nullptr;
static int g_wait = 0;
static const uint8_t* g_image = nullptr;
alignas(16) static uint8_t g_textures[TEXTURE_DEF_SIZE * TEXTURES_MAX];
static bool g_tried = false;
static bool g_ready = false;

static int morton(int x, int y)
{
    return (x & 1) | ((x & 2) << 1) | ((x & 4) << 2) | ((y & 1) << 1) | ((y & 2) << 2) | ((y & 4) << 3);
}

static void tile_pixels(const uint8_t* source, uint8_t* out)
{
    const int tiles_across = SIDE / TILE;

    for (int y = 0; y < SIDE; ++y)
        for (int x = 0; x < SIDE; ++x)
        {
            const int index = ((y / TILE) * tiles_across + x / TILE) * TILE * TILE + morton(x, y);
            memcpy(out + index * BYTES_PER_TEXEL, source + (y * SIDE + x) * BYTES_PER_TEXEL, BYTES_PER_TEXEL);
        }
}

static void write_descriptor(uint32_t* words, uintptr_t pixels)
{
    const uint64_t base = (uint64_t)pixels >> 8;

    words[0] = (uint32_t)base;
    words[1] = (words[1] & 0xC00000C0u) | ((uint32_t)(base >> 32) & 0x3Fu) | (DATA_FORMAT << 20) | (NUMBER_FORMAT << 26);
    words[2] = (words[2] & 0xF0000000u) | (uint32_t)(SIDE - 1) | ((uint32_t)(SIDE - 1) << 14);
    words[3] = (words[3] & 0x04000000u) | CHANNEL_SELECT | (TILE_MODE << 20) | (TEXTURE_TYPE_2D << 28);
    words[4] = (uint32_t)(SIDE - 1) << 13;
    words[5] = 0;
    words[6] = 0;
}

static uint8_t* pool_take(uintptr_t free_head)
{
    uint8_t** const head = (uint8_t**)free_head;
    uint8_t* const entry = *head;

    if (!entry)
        return nullptr;

    *head = *(uint8_t**)entry;
    return entry;
}

static void flush_cache(const uint8_t* start, size_t size)
{
    for (size_t offset = 0; offset < size; offset += CACHE_LINE)
        __asm__ volatile("clflush (%0)" : : "r"(start + offset) : "memory");

    __asm__ volatile("mfence" : : : "memory");
}

static bool read_png(uint8_t* out)
{
    png_image_t picture;
    const char* error = nullptr;

    if (!png_open(h1_cursor_png, (size_t)(h1_cursor_png_end - h1_cursor_png), &picture, &error) || !png_scale(picture, out, SIDE, SIDE, (size_t)SIDE * BYTES_PER_TEXEL, &error))
    {
        printf("[kbm] the PC mouse cursor picture could not be read: %s\n", error ? error : "unknown");
        return false;
    }

    return true;
}

static bool build()
{
    const uintptr_t g_base = (uintptr_t)get_base_address();
    const uint8_t* const base = (const uint8_t*)h1_register_material(BASE_MATERIAL);

    if (!base || !readable((uintptr_t)base, MATERIAL_SIZE))
        return false;

    const int count = base[MATERIAL_TEXTURE_COUNT];
    const uint8_t* const textures = *(const uint8_t* const*)(base + MATERIAL_TEXTURES);

    if (count <= 0 || count > TEXTURES_MAX || !textures || !readable((uintptr_t)textures, TEXTURE_DEF_SIZE * count))
        return false;

    const uint8_t* const image = *(const uint8_t* const*)(textures + TEXTURE_DEF_IMAGE);

    if (!image || !readable((uintptr_t)image, IMAGE_SIZE))
        return false;

    uint8_t* const source = (uint8_t*)codx_malloc(PIXEL_BYTES);

    if (!source)
        return false;

    if (!read_png(source))
    {
        codx_free(source);
        return false;
    }

    uint8_t* const pixels = (uint8_t*)((pmem_alloc_t)(g_base + h1_addr::gsc::PMem_AllocFromSource_NoDebug))(PIXEL_BYTES, PIXEL_ALIGN, PIXEL_POOL, PIXEL_SOURCE);

    if (!pixels)
    {
        codx_free(source);
        return false;
    }

    tile_pixels(source, pixels);
    flush_cache(pixels, PIXEL_BYTES);
    codx_free(source);

    uint8_t* const made = pool_take(g_base + h1_addr::drawing::imagePoolFree);

    if (!made)
        return false;

    g_material = pool_take(g_base + h1_addr::drawing::materialPoolFree);

    if (!g_material)
        return false;

    const uintptr_t first = g_base + h1_addr::drawing::materialPoolFree + POOL_ENTRIES;
    const size_t index = ((uintptr_t)g_material - first) / MATERIAL_SIZE;
    uint8_t* const stream = (uint8_t*)(g_base + h1_addr::drawing::materialStreamInfo + STREAM_RECORD_SIZE * index);
    memset(stream, 0, STREAM_RECORD_SIZE);

    memcpy(made, image, IMAGE_SIZE);
    write_descriptor((uint32_t*)made, (uintptr_t)pixels);
    *(uint32_t*)(made + IMAGE_FORMAT) = DATA_FORMAT | (NUMBER_FORMAT << 8) | (CHANNEL_SELECT << 12);
    *(uint32_t*)(made + IMAGE_DATA_SIZE) = (uint32_t)PIXEL_BYTES;
    *(uint16_t*)(made + IMAGE_WIDTH) = SIDE;
    *(uint16_t*)(made + IMAGE_HEIGHT) = SIDE;
    *(uint16_t*)(made + IMAGE_DEPTH) = 1;
    *(uint16_t*)(made + IMAGE_ELEMENTS) = 1;
    made[IMAGE_MIPS] = 1;
    *(const char**)(made + IMAGE_NAME) = CURSOR_NAME;
    made[IMAGE_STREAMED] = 0;
    *(void**)(made + IMAGE_STREAM_DATA) = nullptr;
    ((image_reset_t)(g_base + h1_addr::drawing::Image_StreamReset))(made);

    memcpy(g_textures, textures, TEXTURE_DEF_SIZE * count);

    for (int i = 0; i < count; ++i)
        *(void**)(g_textures + TEXTURE_DEF_SIZE * i + TEXTURE_DEF_IMAGE) = made;

    memcpy(g_material, base, MATERIAL_SIZE);
    *(const char**)(g_material + MATERIAL_NAME) = CURSOR_NAME;
    *(void**)(g_material + MATERIAL_TEXTURES) = g_textures;

    const uint32_t* const white_words = (const uint32_t*)image;
    const uint32_t* const cursor_words = (const uint32_t*)made;

    g_image = made;
    printf("[kbm] PC mouse cursor image ready (%d texture slots), material %p image %p pixels %p\n", count, (void*)g_material, (void*)made, (void*)pixels);
    printf("[kbm] white image %08x %08x %08x %08x %08x %08x %08x %08x format %08x streamed %u\n", white_words[0], white_words[1], white_words[2], white_words[3], white_words[4], white_words[5], white_words[6], white_words[7], white_words[8], image[IMAGE_STREAMED]);
    printf("[kbm] cursor image %08x %08x %08x %08x %08x %08x %08x %08x format %08x\n", cursor_words[0], cursor_words[1], cursor_words[2], cursor_words[3], cursor_words[4], cursor_words[5], cursor_words[6], cursor_words[7], cursor_words[8]);
    return true;
}

void* h1_cursor_material()
{
    return g_ready ? g_material : nullptr;
}

void h1_cursor_frame()
{
    if (!g_ready)
    {
        if (g_wait > 0)
        {
            --g_wait;
            return;
        }

        g_ready = build();

        if (!g_ready)
        {
            if (!g_tried)
                printf("[kbm] the PC mouse cursor image could not be made yet, retrying\n");

            g_tried = true;
            g_wait = RETRY_FRAMES;
            return;
        }
    }

    *(const void**)(g_textures + TEXTURE_DEF_IMAGE) = g_image;
}

bool h1_cursor_name(const char* name)
{
    return name && strcmp(name, CURSOR_NAME) == 0;
}

void h1_cursor_draw(float, float)
{
}
