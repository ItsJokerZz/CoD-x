#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

static constexpr uintptr_t CHARACTER_MOVEMENT_SOUNDS = 0x100;
static constexpr uint32_t WEAPON_SLOTS = 510;

using gpu_fx_queue_t = uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);

static gpu_fx_queue_t FX_QueueGpuSpawn_s = nullptr;
static bool g_weapons_full = false;

static constexpr size_t JOB_SLOT = 16;
static constexpr size_t READ_RING_SIZE = 0xA00000;
static constexpr uint32_t BLOCK_MAX = 0x40000;
static constexpr uint32_t BLOCK_ALIGN_SLACK = 3;
static constexpr size_t VM_TOP = 0x20;
static constexpr size_t VALUE_TYPE = 8;
static constexpr int32_t VALUE_INTEGER = 7;
static constexpr uint64_t TEXTURE_WAIT_US = 180000000;

struct read_block_t
{
    uint8_t  unpacked[0x40020];
    uint64_t data;
    uint32_t unpacked_size;
    uint32_t hashed_size;
    uint32_t stored_size;
};

static_assert(offsetof(read_block_t, stored_size) == 0x40030);

static void* DB_ReadBlockJob_s = nullptr;
static void* GScr_AreTexturesLoaded_s = nullptr;
static void* Demo_Start_s = nullptr;
static uint64_t g_textures_since = 0;

static uint64_t movement_sounds(const hook_context_t* context)
{
    return *(const uint64_t*)(context->rax + CHARACTER_MOVEMENT_SOUNDS);
}

static uintptr_t BG_MovementSound_mid(hook_context_t* context)
{
    if (movement_sounds(context))
        return 0;

    context->rax = 0;

    return game_offset(t7_addr::maps::BG_MovementSound_done);
}

static uintptr_t BG_MovementNotetrack_mid(hook_context_t* context)
{
    return movement_sounds(context) ? 0 : game_offset(t7_addr::maps::BG_MovementNotetrack_done);
}

static uint64_t FX_QueueGpuSpawn_d(uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7)
{
    if ((int32_t)(uint32_t)a6 <= 0)
        return 0;

    return FX_QueueGpuSpawn_s(a1, a2, a3, a4, a5, a6, a7);
}

static uintptr_t BG_AddWeapon_mid(hook_context_t* context)
{
    (void)context;

    if (*(const uint32_t*)game_offset(t7_addr::server::bg_weaponCount) < WEAPON_SLOTS)
        return 0;

    if (!g_weapons_full)
    {
        g_weapons_full = true;
        log_warning("maps", "This map and its mods use more than %u weapons, the rest are left out.", WEAPON_SLOTS);
    }

    return game_offset(t7_addr::maps::BG_AddWeapon_none);
}

static uint64_t DB_ReadBlockJob_d(HOOK_ARGS)
{
    read_block_t* const block = a1 ? *(read_block_t* const*)(a1 + JOB_SLOT) : nullptr;

    if (block)
    {
        const uint64_t ring = *(const uint64_t*)game_offset(t7_addr::assets::g_readRing);
        const bool outside = block->hashed_size && (block->data < ring || block->data + block->hashed_size > ring + READ_RING_SIZE);

        if (outside || block->hashed_size > block->stored_size + BLOCK_ALIGN_SLACK || block->unpacked_size > BLOCK_MAX)
        {
            block->hashed_size = 0;
            block->unpacked_size = 0;
        }
    }

    return ((hook_passthrough_t)DB_ReadBlockJob_s)(HOOK_FORWARD);
}

static uint64_t GScr_AreTexturesLoaded_d(HOOK_ARGS)
{
    const uint64_t result = ((hook_passthrough_t)GScr_AreTexturesLoaded_s)(HOOK_FORWARD);

    if (!t7_usermap::g_custom_level)
        return result;

    const uintptr_t top = *(const uintptr_t*)(game_offset(t7_addr::server::scrVmPub) + VM_TOP);

    if (!top || !readable(top, sizeof(uint64_t) * 2) || *(const int32_t*)(top + VALUE_TYPE) != VALUE_INTEGER)
        return result;

    int32_t* const loaded = (int32_t*)top;

    if (*loaded)
    {
        g_textures_since = 0;
        return result;
    }

    const uint64_t now = sceKernelGetProcessTime();

    if (!g_textures_since)
        g_textures_since = now;

    if (now - g_textures_since >= TEXTURE_WAIT_US)
        *loaded = 1;

    return result;
}

static uint64_t Demo_Start_d(HOOK_ARGS)
{
    if (t7_usermap::g_custom_level)
        return 0;

    return ((hook_passthrough_t)Demo_Start_s)(HOOK_FORWARD);
}

void t7_map_guards_install()
{
    if (!hook_mid("BG_MovementSound", game_offset(t7_addr::maps::BG_MovementSound_lookup), BG_MovementSound_mid) ||
        !hook_mid("BG_MovementNotetrack", game_offset(t7_addr::maps::BG_MovementNotetrack_lookup), BG_MovementNotetrack_mid))
        log_warning("maps", "Maps whose characters have no movement sounds may crash, a hook failed.");

    if (!HOOK(FX_QueueGpuSpawn, game_offset(t7_addr::maps::FX_QueueGpuSpawn)))
        log_warning("maps", "Maps with broken particle effects may freeze, a hook failed.");

    if (!hook_mid("BG_AddWeapon", game_offset(t7_addr::maps::BG_AddWeapon_slot), BG_AddWeapon_mid))
        log_warning("maps", "Mods with a lot of weapons may crash, a hook failed.");

    if (!HOOK(DB_ReadBlockJob, game_offset(t7_addr::assets::DB_ReadBlockJob)))
        log_warning("maps", "Damaged map files may crash, a hook failed.");

    if (!HOOK(GScr_AreTexturesLoaded, game_offset(t7_addr::maps::GScr_AreTexturesLoaded)) || !HOOK(Demo_Start, game_offset(t7_addr::maps::Demo_Start)))
        log_warning("maps", "Some custom maps may not start, a hook failed.");
}
