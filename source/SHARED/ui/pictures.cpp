#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/ui/pictures.hpp"

EMBED_RODATA(codx_logo_png, "source/data/SHARED/codx_logo.png");

using find_material_t = uint64_t (*)(uint32_t type, const char* name, int32_t create_default);
using image_reset_t = void (*)(void* image);

static constexpr char BASE_MATERIAL[] = "white";
static constexpr int PICTURES_MAX = 4;
static constexpr int TEXTURES_MAX = 8;
static constexpr int RETRY_FRAMES = 60;
static constexpr int BYTES_PER_TEXEL = 4;
static constexpr int TILE = 8;
static constexpr size_t PIXEL_ALIGN = 64 * 1024;
static constexpr size_t CACHE_LINE = 64;
static constexpr size_t TEXTURE_DEF_SIZE = 16;
static constexpr size_t TEXTURE_DEF_IMAGE = 8;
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
static constexpr size_t STREAM_RECORD_SIZE = 40;
static constexpr uint32_t DATA_FORMAT = 10;
static constexpr uint32_t NUMBER_FORMAT = 0;
static constexpr uint32_t CHANNEL_SELECT = 4012;
static constexpr uint32_t TILE_MODE = 13;
static constexpr uint32_t TEXTURE_TYPE_2D = 9;
static constexpr int POOL_ENTRIES_MAX = 32768;
static constexpr int POOL_SPARE_MIN = 64;

struct made_picture_t
{
    alignas(16) uint8_t textures[TEXTURE_DEF_SIZE * TEXTURES_MAX];
    uint8_t* image;
    uint8_t* material;
    bool     failed;
};

static made_picture_t g_made[PICTURES_MAX] = {};
static int g_wait = 0;

static int morton(int x, int y)
{
    return (x & 1) | ((x & 2) << 1) | ((x & 4) << 2) | ((y & 1) << 1) | ((y & 2) << 2) | ((y & 4) << 3);
}

static int whole_tiles(int side)
{
    return (side + TILE - 1) / TILE * TILE;
}

static size_t pixel_bytes(const iw_picture_t& picture)
{
    return (size_t)whole_tiles(picture.width) * (size_t)whole_tiles(picture.height) * BYTES_PER_TEXEL;
}

static void tile_pixels(const iw_picture_t& picture, const uint8_t* source, uint8_t* out)
{
    const int tiles_across = whole_tiles(picture.width) / TILE;

    for (int y = 0; y < picture.height; ++y)
        for (int x = 0; x < picture.width; ++x)
        {
            const size_t index = (size_t)((y / TILE) * tiles_across + x / TILE) * TILE * TILE + (size_t)morton(x, y);
            memcpy(out + index * BYTES_PER_TEXEL, source + ((size_t)y * (size_t)picture.width + (size_t)x) * BYTES_PER_TEXEL, BYTES_PER_TEXEL);
        }
}

static void write_descriptor(uint32_t* words, uintptr_t pixels, const iw_picture_t& picture)
{
    const uint64_t base = (uint64_t)pixels >> 8;

    words[0] = (uint32_t)base;
    words[1] = (words[1] & 0xC00000C0u) | ((uint32_t)(base >> 32) & 0x3Fu) | (DATA_FORMAT << 20) | (NUMBER_FORMAT << 26);
    words[2] = (words[2] & 0xF0000000u) | (uint32_t)(picture.width - 1) | ((uint32_t)(picture.height - 1) << 14);
    words[3] = (words[3] & 0x04000000u) | CHANNEL_SELECT | (TILE_MODE << 20) | (TEXTURE_TYPE_2D << 28);
    words[4] = (uint32_t)(whole_tiles(picture.width) - 1) << 13;
    words[5] = 0;
    words[6] = 0;
}

static void flush_cache(const uint8_t* start, size_t size)
{
    for (size_t offset = 0; offset < size; offset += CACHE_LINE)
        __asm__ volatile("clflush (%0)" : : "r"(start + offset) : "memory");

    __asm__ volatile("mfence" : : : "memory");
}

static uint8_t* pixel_memory(size_t size)
{
    const size_t wanted = (size + PIXEL_ALIGN - 1) & ~(PIXEL_ALIGN - 1);
    off_t start = 0;
    size_t free_size = 0;
    off_t physical = 0;
    void* at = nullptr;

    if (sceKernelAvailableDirectMemorySize(0, sceKernelGetDirectMemorySize(), PIXEL_ALIGN, &start, &free_size) < 0 || free_size < wanted)
        return nullptr;

    if (sceKernelAllocateDirectMemory(start, start + (off_t)free_size, wanted, PIXEL_ALIGN, SCE_KERNEL_WB_ONION, &physical) < 0)
        return nullptr;

    if (sceKernelMapDirectMemory(&at, wanted, SCE_KERNEL_PROT_CPU_RW | SCE_KERNEL_PROT_GPU_READ, 0, physical, PIXEL_ALIGN) < 0 || !at)
    {
        sceKernelReleaseDirectMemory(physical, wanted);
        return nullptr;
    }

    return (uint8_t*)at;
}

static uint8_t* pool_take_last(uintptr_t free_head, size_t entry_size)
{
    const uintptr_t first = free_head + sizeof(uintptr_t);
    uintptr_t before = 0;
    uintptr_t entry = *(const uintptr_t*)free_head;

    for (int i = 0; i < POOL_ENTRIES_MAX && entry; ++i)
    {
        if (entry < first || (entry - first) % entry_size || (entry - first) / entry_size >= POOL_ENTRIES_MAX)
            return nullptr;

        const uintptr_t next = *(const uintptr_t*)entry;

        if (!next)
        {
            if (i < POOL_SPARE_MIN)
                return nullptr;

            *(uintptr_t*)before = 0;
            return (uint8_t*)entry;
        }

        before = entry;
        entry = next;
    }

    return nullptr;
}

static bool draw_centered(const iw_picture_t& picture, const png_image_t& file, uint8_t* out, const char** error)
{
    const size_t stride = (size_t)picture.width * BYTES_PER_TEXEL;
    int width = picture.width;
    int height = width * file.height / file.width;

    if (height > picture.height)
    {
        height = picture.height;
        width = height * file.width / file.height;
    }

    const size_t left = (size_t)(picture.width - width) / 2;
    const size_t top = (size_t)(picture.height - height) / 2;

    return png_scale(file, out + top * stride + left * BYTES_PER_TEXEL, width, height, stride, error);
}

static uint8_t* load_pixels(const iw_picture_t& picture, const char** error)
{
    const size_t size = pixel_bytes(picture);
    const size_t plain_size = (size_t)picture.width * (size_t)picture.height * BYTES_PER_TEXEL;
    uint8_t* const plain = (uint8_t*)codx_malloc(plain_size);

    if (!plain)
    {
        *error = "out of memory";
        return nullptr;
    }

    memset(plain, 0, plain_size);

    png_image_t file;
    uint8_t* pixels = nullptr;

    if (png_open(picture.png, (size_t)(picture.png_end - picture.png), &file, error) && draw_centered(picture, file, plain, error))
    {
        pixels = pixel_memory(size);

        if (!pixels)
            *error = "out of graphics memory";
    }

    if (pixels)
    {
        memset(pixels, 0, size);
        tile_pixels(picture, plain, pixels);
        flush_cache(pixels, size);
    }

    codx_free(plain);
    return pixels;
}

static bool build(const iw_picture_t& picture, made_picture_t* made)
{
    const iw_material_t& layout = g_iw->material;
    const uintptr_t g_base = (uintptr_t)get_base_address();
    const uint8_t* const base = (const uint8_t*)((find_material_t)(g_base + g_iw->DB_FindXAssetHeader))(layout.asset, BASE_MATERIAL, 0);

    if (!base || !readable((uintptr_t)base, layout.size) || !str_equals_nocase(*(const char* const*)base, BASE_MATERIAL))
        return false;

    const int count = base[layout.texture_count];
    const uint8_t* const textures = *(const uint8_t* const*)(base + layout.textures);

    if (count <= 0 || count > TEXTURES_MAX || !textures || !readable((uintptr_t)textures, TEXTURE_DEF_SIZE * (size_t)count))
        return false;

    const uint8_t* const image = *(const uint8_t* const*)(textures + TEXTURE_DEF_IMAGE);

    if (!image || !readable((uintptr_t)image, IMAGE_SIZE))
        return false;

    const char* error = nullptr;
    uint8_t* const pixels = load_pixels(picture, &error);

    if (!pixels)
    {
        made->failed = true;
        log_warning("pictures", "%s could not be loaded: %s", picture.name, error ? error : "unknown error");
        return false;
    }

    uint8_t* const made_image = pool_take_last(g_base + layout.imagePoolFree, IMAGE_SIZE);
    uint8_t* const material = made_image ? pool_take_last(g_base + layout.materialPoolFree, layout.size) : nullptr;

    if (!material)
    {
        made->failed = true;
        log_warning("pictures", "the game has no room for %s", picture.name);
        return false;
    }

    const uint32_t old_base = *(const uint32_t*)image;

    memcpy(made_image, image, IMAGE_SIZE);
    write_descriptor((uint32_t*)made_image, (uintptr_t)pixels, picture);
    *(uint32_t*)(made_image + IMAGE_FORMAT) = DATA_FORMAT | (NUMBER_FORMAT << 8) | (CHANNEL_SELECT << 12);
    *(uint32_t*)(made_image + IMAGE_DATA_SIZE) = (uint32_t)pixel_bytes(picture);
    *(uint16_t*)(made_image + IMAGE_WIDTH) = (uint16_t)picture.width;
    *(uint16_t*)(made_image + IMAGE_HEIGHT) = (uint16_t)picture.height;
    *(uint16_t*)(made_image + IMAGE_DEPTH) = 1;
    *(uint16_t*)(made_image + IMAGE_ELEMENTS) = 1;
    made_image[IMAGE_MIPS] = 1;
    made_image[IMAGE_STREAMED] = 0;
    *(uint64_t*)(made_image + IMAGE_STREAM_DATA) = *(const uint32_t*)(image + IMAGE_STREAM_DATA) == old_base ? *(const uint32_t*)made_image : 0;
    *(const char**)(made_image + IMAGE_NAME) = picture.name;

    if (layout.Image_StreamReset)
        ((image_reset_t)(g_base + layout.Image_StreamReset))(made_image);

    if (layout.materialStreamInfo)
    {
        const size_t index = ((uintptr_t)material - (g_base + layout.materialPoolFree + sizeof(uintptr_t))) / layout.size;

        memset((void*)(g_base + layout.materialStreamInfo + STREAM_RECORD_SIZE * index), 0, STREAM_RECORD_SIZE);
    }

    memcpy(made->textures, textures, TEXTURE_DEF_SIZE * (size_t)count);

    for (int i = 0; i < count; ++i)
        *(void**)(made->textures + TEXTURE_DEF_SIZE * (size_t)i + TEXTURE_DEF_IMAGE) = made_image;

    memcpy(material, base, layout.size);
    *(const char**)material = picture.name;
    *(void**)(material + layout.textures) = made->textures;

    made->image = made_image;
    made->material = material;
    return true;
}

bool iw_picture_find(uint32_t type, const char* name, uint64_t* material)
{
    if (type != g_iw->material.asset || !name)
        return false;

    for (int i = 0; i < g_iw->picture_count; ++i)
        if (g_made[i].material && !strcmp(name, g_iw->pictures[i].name))
        {
            *material = (uint64_t)g_made[i].material;
            return true;
        }

    return false;
}

void iw_pictures_frame()
{
    const bool try_now = g_wait <= 0;

    g_wait = try_now ? RETRY_FRAMES : g_wait - 1;

    for (int i = 0; i < g_iw->picture_count && i < PICTURES_MAX; ++i)
    {
        made_picture_t* const made = &g_made[i];

        if (made->material)
            *(const void**)(made->textures + TEXTURE_DEF_IMAGE) = made->image;
        else if (try_now && !made->failed)
            build(g_iw->pictures[i], made);
    }
}
