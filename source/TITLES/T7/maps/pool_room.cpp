#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/asset_pools.hpp"

static constexpr uint32_t MODEL_LIMIT = 10240;
static constexpr uint32_t MODEL_SIZE = 384;
static constexpr uint32_t MODEL_EXTRAS = 1024;
static constexpr size_t MODEL_SURFACES = 64;
static constexpr uint32_t MESH_LIMIT = 32768;
static constexpr uint32_t MESH_SIZE = 120;
static constexpr uint32_t MESH_BORROWED = (MODEL_EXTRAS * MODEL_SIZE + MESH_SIZE - 1) / MESH_SIZE;
static constexpr size_t LOOP_LIMIT_AT = 3;
static constexpr uint32_t MATERIAL_LIMIT = 19712;
static constexpr uint32_t MATERIAL_SIZE = 664;
static constexpr uint32_t MATERIAL_EXTRAS = 2816;
static constexpr size_t MATERIAL_TECHSET = 624;
static constexpr char MENU_TECHSET[] = "2d_";
static constexpr size_t LIST_SIZE = (MATERIAL_LIMIT + MATERIAL_EXTRAS) * sizeof(uint64_t);
static constexpr uint32_t IMAGE_LIMIT = 45979;
static constexpr uint32_t IMAGE_SIZE = 304;
static constexpr uint32_t IMAGE_EXTRAS = 2048;
static constexpr size_t IMAGE_PARTS = 160;
static constexpr size_t IMAGE_STREAMED = 250;
static constexpr size_t IMAGE_PIXELS = 256;
static constexpr size_t IMAGE_NAME = 288;
static constexpr uint64_t PIXEL_HEAP_SIZE = 16777224;
static constexpr size_t ENTRY_HEADER = 8;
static constexpr size_t ENTRY_OWNERS[] = { 16, 18, 19 };
static constexpr uint64_t CLONE_SWAPS = 2;
static constexpr uint64_t CLONE_OWNERS = 4;
static constexpr size_t GUARD_SIZE = 0x4000;
static constexpr size_t GUARD_REPLACED = 7;

static void* DB_FreeXAssetHeader_s = nullptr;
static void* DB_GetAllXAssetOfType_s = nullptr;
static void* DB_CloneXAssetInternal_s = nullptr;
static bool g_hooked = false;
static bool g_started = false;
static uintptr_t g_models_first = 0;
static uintptr_t g_materials_first = 0;
static uintptr_t g_materials_kept = 0;
static uint64_t* g_all_materials = nullptr;
static uintptr_t g_images_first = 0;
static uintptr_t g_images_kept = 0;
static uint32_t g_images_kept_count = 0;

static bool extra_model(uintptr_t at)
{
    return g_models_first && at >= g_models_first && at < g_models_first + (uintptr_t)MODEL_EXTRAS * MODEL_SIZE;
}

static bool extra_material(uintptr_t at)
{
    return g_materials_first && at >= g_materials_first && at < g_materials_first + (uintptr_t)MATERIAL_EXTRAS * MATERIAL_SIZE;
}

bool t7_pool_room_extra_image(uintptr_t at)
{
    return g_images_first && at >= g_images_first && at < g_images_first + (uintptr_t)IMAGE_EXTRAS * IMAGE_SIZE;
}

static bool streamed(uintptr_t image)
{
    return *(const uint8_t*)(image + IMAGE_STREAMED) || *(const uint8_t*)(image + IMAGE_PARTS);
}

static uint64_t DB_CloneXAssetInternal_d(HOOK_ARGS)
{
    if (*(const int32_t*)a1 != T7_POOL_IMAGE || !(a3 & CLONE_SWAPS))
        return ((hook_passthrough_t)DB_CloneXAssetInternal_s)(HOOK_FORWARD);

    uintptr_t* const from = (uintptr_t*)(a1 + ENTRY_HEADER);
    uintptr_t* const to = (uintptr_t*)(a2 + ENTRY_HEADER);
    const bool misplaced = (t7_pool_room_extra_image(*from) && streamed(*to)) || (t7_pool_room_extra_image(*to) && streamed(*from));

    if (!misplaced)
        return ((hook_passthrough_t)DB_CloneXAssetInternal_s)(HOOK_FORWARD);

    const uintptr_t header = *from;

    *from = *to;
    *to = header;

    for (const size_t owner : ENTRY_OWNERS)
    {
        if (!(a3 & CLONE_OWNERS))
            break;

        const uint8_t value = *(const uint8_t*)(a1 + owner);

        *(uint8_t*)(a1 + owner) = *(const uint8_t*)(a2 + owner);
        *(uint8_t*)(a2 + owner) = value;
    }

    return 0;
}

static uint64_t DB_FreeXAssetHeader_d(HOOK_ARGS)
{
    const uint64_t result = ((hook_passthrough_t)DB_FreeXAssetHeader_s)(HOOK_FORWARD);

    if ((int32_t)a1 == T7_POOL_MODEL && extra_model((uintptr_t)a2))
        *(volatile int32_t*)(a2 + MODEL_SURFACES) = 0;

    return result;
}

static uint64_t DB_GetAllXAssetOfType_d(HOOK_ARGS)
{
    if ((int32_t)a1 != T7_POOL_MATERIAL || !g_all_materials || a2 != game_offset(t7_addr::drawing::rgp_sortedMaterials))
        return ((hook_passthrough_t)DB_GetAllXAssetOfType_s)(HOOK_FORWARD);

    uint64_t* const out = (uint64_t*)a2;

    a2 = (uint64_t)g_all_materials;

    const uint32_t count = (uint32_t)((hook_passthrough_t)DB_GetAllXAssetOfType_s)(HOOK_FORWARD);
    uint32_t written = 0;

    for (int menu = 0; menu < 2; ++menu)
        for (uint32_t i = 0; i < count && written < MATERIAL_LIMIT; ++i)
            if (extra_material((uintptr_t)g_all_materials[i]) == (menu == 1))
                out[written++] = g_all_materials[i];

    return written;
}

uint32_t t7_pool_room_first_mesh()
{
    return g_models_first ? MESH_BORROWED : 0;
}

static uintptr_t R_StreamResetMeshes_mid(hook_context_t* context)
{
    context->rbx = t7_pool_room_first_mesh();
    context->rdx = game_offset(t7_addr::drawing::R_StreamResetMeshes_first) + context->rbx * MESH_SIZE;

    return game_offset(t7_addr::drawing::R_StreamResetMeshes_loop);
}

static void add_models()
{
    asset_pool_t* const models = t7_asset_pool(T7_POOL_MODEL);
    asset_pool_t* const meshes = t7_asset_pool(T7_POOL_MESH);
    const uintptr_t first = models->base + (uintptr_t)MODEL_LIMIT * MODEL_SIZE;
    const bool untouched = models->limit == MODEL_LIMIT && models->size == MODEL_SIZE && models->free == models->base && meshes->limit == MESH_LIMIT &&
                           meshes->size == MESH_SIZE && meshes->free == meshes->base && meshes->base == first;

    if (!untouched || !patch_value<int32_t>(game_offset(t7_addr::drawing::R_StreamClosePackMeshes_start) + LOOP_LIMIT_AT, -(int32_t)((MESH_LIMIT - MESH_BORROWED) * MESH_SIZE)) ||
        !patch_value<uint32_t>(game_offset(t7_addr::drawing::R_StreamModelDistances_limit) + LOOP_LIMIT_AT, MODEL_LIMIT + MODEL_EXTRAS))
    {
        log_warning("maps", "The game's room for models stays at %u.", models->limit);
        return;
    }

    meshes->free = meshes->base + (uintptr_t)MESH_BORROWED * MESH_SIZE;
    meshes->limit -= MESH_BORROWED;
    memset((void*)first, 0, (size_t)MODEL_EXTRAS * MODEL_SIZE);
    t7_pool_chain(first, MODEL_SIZE, MODEL_EXTRAS);
    *(uintptr_t*)(first - MODEL_SIZE) = first;
    models->limit += MODEL_EXTRAS;
    g_models_first = first;
}

static void add_materials()
{
    asset_pool_t* const materials = t7_asset_pool(T7_POOL_MATERIAL);

    if (materials->limit != MATERIAL_LIMIT || materials->size != MATERIAL_SIZE)
        return;

    const uintptr_t block = (uintptr_t)t7_pool_memory(LIST_SIZE + (size_t)MATERIAL_SIZE * (MATERIAL_EXTRAS + 1));

    if (!block)
    {
        log_warning("maps", "The game's room for materials stays at %u, there is no memory for more.", materials->limit);
        return;
    }

    const uintptr_t start = block + LIST_SIZE;
    const int64_t past = ((int64_t)(start - materials->base) % MATERIAL_SIZE + MATERIAL_SIZE) % MATERIAL_SIZE;
    const uintptr_t first = start + (uintptr_t)((MATERIAL_SIZE - past) % MATERIAL_SIZE);
    const uint32_t index = (uint32_t)((int64_t)(first - materials->base) / MATERIAL_SIZE);

    if (index < MATERIAL_LIMIT || index + MATERIAL_EXTRAS < index)
    {
        log_warning("maps", "The game's room for materials stays at %u, the extra memory is out of reach.", materials->limit);
        return;
    }

    t7_pool_chain(first, MATERIAL_SIZE, MATERIAL_EXTRAS);
    g_all_materials = (uint64_t*)block;
    g_materials_kept = first;
    g_materials_first = first;
    materials->limit += MATERIAL_EXTRAS;
}

static bool guard_distances()
{
    const uintptr_t at = game_offset(t7_addr::drawing::R_StreamMaterialDistances_image);
    const uintptr_t pool = game_offset(t7_addr::stream::streamImages);
    uint8_t* const code = (uint8_t*)map_near(at, GUARD_SIZE, PROT_READ | PROT_WRITE | PROT_EXEC);

    if (!code || !unprotect((uintptr_t)code, GUARD_SIZE))
        return false;

    const int32_t pool_at = (int32_t)((int64_t)pool - (int64_t)((uintptr_t)code + 7));
    const uint32_t stock_bytes = IMAGE_LIMIT * IMAGE_SIZE;
    uint8_t guard[] = { 0x48, 0x2B, 0x05, 0, 0, 0, 0, 0x48, 0x3D, 0, 0, 0, 0, 0x72, 0x02, 0x31, 0xC0, 0xE9, 0, 0, 0, 0 };
    const int32_t back = (int32_t)((int64_t)(at + GUARD_REPLACED) - (int64_t)((uintptr_t)code + sizeof(guard)));

    memcpy(guard + 3, &pool_at, sizeof(pool_at));
    memcpy(guard + 9, &stock_bytes, sizeof(stock_bytes));
    memcpy(guard + 18, &back, sizeof(back));
    memcpy(code, guard, sizeof(guard));

    return patch_jump(at, (uintptr_t)code);
}

static void add_images()
{
    asset_pool_t* const images = t7_asset_pool(T7_POOL_IMAGE);

    if (images->limit != IMAGE_LIMIT || images->size != IMAGE_SIZE)
        return;

    const uintptr_t block = (uintptr_t)t7_pool_memory((size_t)IMAGE_SIZE * (IMAGE_EXTRAS + 1));

    if (!block || !guard_distances())
    {
        log_warning("maps", "The game's room for images stays at %u.", images->limit);
        return;
    }

    const int64_t past = ((int64_t)(block - images->base) % IMAGE_SIZE + IMAGE_SIZE) % IMAGE_SIZE;
    const uintptr_t first = block + (uintptr_t)((IMAGE_SIZE - past) % IMAGE_SIZE);

    t7_pool_chain(first, IMAGE_SIZE, IMAGE_EXTRAS);
    g_images_kept = first;
    g_images_kept_count = IMAGE_EXTRAS;
    g_images_first = first;
}

static bool plain_image(uintptr_t header)
{
    if (!header || !readable(header, IMAGE_SIZE) || streamed(header))
        return false;

    const uint64_t pixels = *(const uint64_t*)(header + IMAGE_PIXELS);
    const uint64_t heap = *(const uint64_t*)game_offset(t7_addr::images::gpuHeap);

    if (!pixels || pixels == UINT64_MAX || (pixels >= heap && pixels < heap + PIXEL_HEAP_SIZE))
        return false;

    const char* const name = *(const char* const*)(header + IMAGE_NAME);

    return name && readable((uintptr_t)name, 1) && *name != '$' && *name != ',';
}

static bool menu_material(uintptr_t header)
{
    if (!header || !readable(header, MATERIAL_SIZE))
        return false;

    const uintptr_t techset = *(const uintptr_t*)(header + MATERIAL_TECHSET);

    if (!techset || !readable(techset, sizeof(uintptr_t)))
        return false;

    const char* const name = *(const char* const*)techset;

    return name && readable((uintptr_t)name, sizeof(MENU_TECHSET)) && !strncmp(name, MENU_TECHSET, sizeof(MENU_TECHSET) - 1);
}

void t7_pool_room_start()
{
    if (g_started || !g_hooked)
        return;

    g_started = true;
    add_models();
    add_materials();
    add_images();
    log_info("maps", "The game has room for %u models, %u materials and %u images.", t7_asset_pool(T7_POOL_MODEL)->limit, t7_asset_pool(T7_POOL_MATERIAL)->limit, t7_asset_pool(T7_POOL_IMAGE)->limit + t7_pool_room_beyond(T7_POOL_IMAGE));
}

void t7_pool_room_material(uintptr_t header)
{
    if (!g_materials_first)
        return;

    asset_pool_t* const materials = t7_asset_pool(T7_POOL_MATERIAL);

    while (extra_material(materials->free))
    {
        const uintptr_t slot = materials->free;

        materials->free = *(const uintptr_t*)slot;
        *(uintptr_t*)slot = g_materials_kept;
        g_materials_kept = slot;
    }

    if (!g_materials_kept || (materials->free && !menu_material(header)))
        return;

    const uintptr_t slot = g_materials_kept;

    g_materials_kept = *(const uintptr_t*)slot;
    *(uintptr_t*)slot = materials->free;
    materials->free = slot;
}

uint32_t t7_pool_room_beyond(int32_t type)
{
    return type == T7_POOL_IMAGE && g_images_first ? IMAGE_EXTRAS : 0;
}

uint32_t t7_pool_room_kept(int32_t type)
{
    return type == T7_POOL_IMAGE ? g_images_kept_count : 0;
}

void t7_pool_room_image(uintptr_t header)
{
    if (!g_images_first)
        return;

    asset_pool_t* const images = t7_asset_pool(T7_POOL_IMAGE);

    while (t7_pool_room_extra_image(images->free))
    {
        const uintptr_t slot = images->free;

        images->free = *(const uintptr_t*)slot;
        *(uintptr_t*)slot = g_images_kept;
        g_images_kept = slot;
        ++g_images_kept_count;
    }

    if (!g_images_kept || !plain_image(header))
        return;

    const uintptr_t slot = g_images_kept;

    g_images_kept = *(const uintptr_t*)slot;
    *(uintptr_t*)slot = images->free;
    images->free = slot;
    --g_images_kept_count;
}

void t7_pool_room_install()
{
    g_hooked = HOOK(DB_FreeXAssetHeader, game_offset(t7_addr::assets::DB_FreeXAssetHeader)) &&
               HOOK(DB_GetAllXAssetOfType, game_offset(t7_addr::assets::DB_GetAllXAssetOfType)) &&
               HOOK(DB_CloneXAssetInternal, game_offset(t7_addr::assets::DB_CloneXAssetInternal)) &&
               hook_mid("R_StreamResetMeshes", game_offset(t7_addr::drawing::R_StreamResetMeshes_start), R_StreamResetMeshes_mid);

    if (!g_hooked)
        log_warning("maps", "Big mods may not load, a hook failed.");
}
