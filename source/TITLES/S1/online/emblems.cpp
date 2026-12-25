#include "TITLES/S1/includes.hpp"

using ugc_restricted_t = bool (*)(int32_t* controller);
using emblems_active_t = bool (*)();
using emblem_load_t = void (*)();
using emblem_set_enabled_t = void (*)(bool enabled);
using emblem_notify_t = void (*)(uint32_t controller, uint8_t success);
using emblem_controller_slot_t = void (*)(uint32_t controller, uint32_t slot);
using emblem_controller_t = void (*)(uint32_t controller);
using emblem_command_t = void (*)();
using draw_emblem_t = void (*)(bool editor, uint32_t source, int64_t slot, uint32_t controller, float left, float top, float right, float bottom, float red, float green, float blue, float alpha);
using draw_layers_t = bool (*)(const float* color, const void* layers, uint32_t count, bool editor, float x, float y, float width, float height);
using set_dvar_string_t = void (*)(const char* name, const char* value);
using add_text_t = void (*)(int32_t controller, const char* text);
using emblem_card_t = void (*)(uint32_t controller, uint32_t slot, uint64_t file, const void* data);

static constexpr uint32_t MAX_CONTROLLERS = 4;
static constexpr uint32_t SLOT_COUNT = 11;
static constexpr size_t SLOT_SIZE = 1296;
static constexpr size_t SLOT_DATA = 1280;
static constexpr size_t SLOT_ID = 1284;
static constexpr size_t SLOT_USED = 1286;
static constexpr size_t CONTROLLER_SLOTS = SLOT_COUNT * SLOT_SIZE;
static constexpr size_t PATH_SIZE = 256;
static constexpr char EMBLEMS_FOLDER[] = "emblems";
static constexpr char EMBLEMS_FILE[] = "emblem_slots";
static constexpr uint8_t SKIP_SAVED_UNLOCK[] = { 0x66, 0x0F, 0x1F, 0x44, 0x00, 0x00 };
static constexpr size_t LIVE_USER_SIZE = 120;
static constexpr size_t SAVED_SIZE = CONTROLLER_SLOTS + sizeof(int32_t);
static constexpr int FRAMES_BETWEEN_CARDS = 300;

static void* LUI_CoD_LuaCall_EmblemsEnabled_s = nullptr;
static void* LUI_CoD_LuaCall_IsDownloadOfAllEmblemsFinished_s = nullptr;
static void* Emblem_UploadToSlot_s = nullptr;
static void* Cmd_EmblemDelete_f_s = nullptr;
static void* Emblem_SetActive_s = nullptr;
static void* UI_DrawEmblem_s = nullptr;
static bool g_clear_busy = false;
static bool g_slots_loaded = false;
static int g_card_frames = 0;
static void* Emblem_IsIconLocked_s = nullptr;
static void* Emblem_IsIconAvailable_s = nullptr;

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

static bool emblems_enabled()
{
    const bool restricted = ((ugc_restricted_t)(base() + s1_addr::emblems::Live_IsAnyUserUGCRestricted))(nullptr);
    const uintptr_t practice = *(const uintptr_t*)(base() + s1_addr::emblems::practiceroundgame);
    const bool practice_round = practice && *(const uint8_t*)(practice + IW_DVAR_CURRENT);
    const bool active = ((emblems_active_t)(base() + s1_addr::emblems::Emblems_IsActive))();

    return !restricted && !practice_round && active;
}

EMBED_RODATA(s1_codx_emblem_ps5, "source/data/S1/emblems/codx_ps5.emblem");
EMBED_RODATA(s1_codx_emblem_ps4, "source/data/S1/emblems/codx_ps4.emblem");

static constexpr uint32_t CODX_SLOT = 10;
static constexpr uint32_t SOURCE_POOL = 1;
static constexpr uint32_t LAYER_COUNT = 32;

static int32_t g_active_slot = (int32_t)CODX_SLOT;
static int32_t g_published_slot = -1;
static constexpr char ACTIVE_SLOT_DVAR[] = "codx_emblem_active";
static constexpr char APPLY_DVAR[] = "codx_emblem_apply";

static uint8_t* controller_slots(uint32_t controller)
{
    return (uint8_t*)(base() + s1_addr::emblems::emblemSlots + controller * CONTROLLER_SLOTS);
}

static void write_codx_emblem(uint32_t controller)
{
    uint8_t* const entry = controller_slots(controller) + CODX_SLOT * SLOT_SIZE;
    const unsigned char* const emblem = is_ps5() ? s1_codx_emblem_ps5 : s1_codx_emblem_ps4;
    const unsigned char* const end = is_ps5() ? s1_codx_emblem_ps5_end : s1_codx_emblem_ps4_end;
    const size_t size = (size_t)(end - emblem);

    memset(entry, 0, SLOT_DATA);
    memcpy(entry, emblem, size < SLOT_DATA ? size : SLOT_DATA);
    *(int16_t*)(entry + SLOT_ID) = (int16_t)CODX_SLOT;
    entry[SLOT_USED] = 1;
}

static void publish_active()
{
    if (g_published_slot == g_active_slot)
        return;

    char value[16];
    snprintf(value, sizeof(value), "%d", g_active_slot);
    g_published_slot = g_active_slot;

    if (iw_dvar_find(ACTIVE_SLOT_DVAR))
    {
        ((set_dvar_string_t)(base() + s1_addr::console::Dvar_SetStringByName))(ACTIVE_SLOT_DVAR, value);
        return;
    }

    char text[64];

    if (snprintf(text, sizeof(text), "set %s %s\n", ACTIVE_SLOT_DVAR, value) < (int)sizeof(text))
        ((add_text_t)(base() + s1_addr::console::Cbuf_AddText))(0, text);
}

static bool slots_path(char* out, size_t size)
{
    char folder[PATH_SIZE];
    char sub[PATH_SIZE];

    if (!data_user_folder(iw_user_id(), folder, sizeof(folder)))
        return false;

    if (snprintf(sub, sizeof(sub), "%s/%s", folder, EMBLEMS_FOLDER) >= (int)sizeof(sub) || !(dir_exists(sub) || dir_make_all(sub)))
        return false;

    return snprintf(out, size, "%s/%s", sub, EMBLEMS_FILE) < (int)size;
}

static void save_slots(uint32_t controller)
{
    char path[PATH_SIZE];

    if (controller != 0 || !slots_path(path, sizeof(path)))
        return;

    uint8_t* const file = (uint8_t*)codx_malloc(SAVED_SIZE);

    if (!file)
        return;

    memcpy(file, controller_slots(controller), CONTROLLER_SLOTS);
    memcpy(file + CONTROLLER_SLOTS, &g_active_slot, sizeof(g_active_slot));

    if (!file_write_atomic(path, file, SAVED_SIZE))
        log_warning("emblems", "your emblems could not be saved to %s", path);

    codx_free(file);
}

static void load_slots()
{
    if (g_slots_loaded)
        return;

    g_slots_loaded = true;

    char path[PATH_SIZE];
    size_t read = 0;
    uint8_t* const slots = controller_slots(0);
    uint8_t* const file = (uint8_t*)codx_malloc(SAVED_SIZE);

    if (file && slots_path(path, sizeof(path)) && file_exists(path))
    {
        if (file_read(path, file, SAVED_SIZE, &read) && (read == CONTROLLER_SLOTS || read == SAVED_SIZE))
        {
            memcpy(slots, file, CONTROLLER_SLOTS);
            g_active_slot = 0;

            if (read == SAVED_SIZE)
                memcpy(&g_active_slot, file + CONTROLLER_SLOTS, sizeof(g_active_slot));

            if (g_active_slot < 0 || (uint32_t)g_active_slot >= SLOT_COUNT)
                g_active_slot = (int32_t)CODX_SLOT;
        }
        else
        {
            log_warning("emblems", "%s is damaged, your saved emblems are not loaded", path);
        }
    }

    if (file)
        codx_free(file);

    write_codx_emblem(0);
    ((emblem_controller_t)(base() + s1_addr::emblems::Emblem_UpdateUsedSlots))(0);
}

static bool signed_in(uint32_t controller)
{
    return controller < MAX_CONTROLLERS && *(const int32_t*)(base() + s1_addr::emblems::liveUsers + controller * LIVE_USER_SIZE) > 0;
}

static void refresh_card(uint32_t controller)
{
    if (controller != 0 || !g_slots_loaded || !signed_in(controller) || !*(const uintptr_t*)(base() + s1_addr::emblems::emblemIconTable))
        return;

    write_codx_emblem(controller);
    publish_active();

    uint32_t slot = (uint32_t)g_active_slot;
    uint8_t* entry = controller_slots(controller) + slot * SLOT_SIZE;

    if (!entry[SLOT_USED])
    {
        slot = CODX_SLOT;
        entry = controller_slots(controller) + slot * SLOT_SIZE;
    }

    ((int32_t*)(base() + s1_addr::emblems::emblemActiveSlot))[controller] = (int32_t)slot;
    ((emblem_card_t)(base() + s1_addr::emblems::Emblem_SetPlayercardCache))(controller, slot, 0, entry);
}

static bool Emblem_IsIconLocked_d(uint32_t controller, int16_t icon)
{
    if (s1_unlock_emblems())
        return false;

    return ((bool (*)(uint32_t, int16_t))Emblem_IsIconLocked_s)(controller, icon);
}

static bool Emblem_IsIconAvailable_d(uint32_t controller, int16_t icon)
{
    return true;
}

static void finish_upload(uint32_t controller)
{
    *(uint8_t*)(base() + s1_addr::emblems::emblemUploadBusy) = 1;
    g_clear_busy = true;
    ((emblem_notify_t)(base() + s1_addr::emblems::Emblem_NotifyUploadComplete))(controller, 1);
}

static int32_t Emblem_UploadToSlot_d(uint32_t controller, int32_t slot, bool set_active, const void* data, int32_t size)
{
    if (controller >= MAX_CONTROLLERS || slot < 0 || (uint32_t)slot >= SLOT_COUNT || !data || size <= 0 || (size_t)size > SLOT_DATA)
        return 0;

    if ((uint32_t)slot == CODX_SLOT)
    {
        finish_upload(controller);
        return 1;
    }

    uint8_t* const entry = controller_slots(controller) + slot * SLOT_SIZE;

    memset(entry, 0, SLOT_DATA);
    memcpy(entry, data, size);
    *(int16_t*)(entry + SLOT_ID) = (int16_t)slot;
    entry[SLOT_USED] = 1;

    ((emblem_controller_t)(base() + s1_addr::emblems::Emblem_UpdateUsedSlots))(controller);

    if (set_active)
        ((emblem_controller_slot_t)(base() + s1_addr::emblems::Emblem_SetActive))(controller, slot);

    save_slots(controller);
    finish_upload(controller);

    return 1;
}

static void Emblem_SetActive_d(uint32_t controller, uint32_t slot)
{
    ((emblem_controller_slot_t)Emblem_SetActive_s)(controller, slot);

    if (controller != 0 || slot >= SLOT_COUNT)
        return;

    g_active_slot = (int32_t)slot;
    save_slots(controller);
    refresh_card(controller);
}

static void UI_DrawEmblem_d(bool editor, uint32_t source, int64_t slot, uint32_t controller, float left, float top, float right, float bottom, float red, float green, float blue, float alpha)
{
    if (editor || source != SOURCE_POOL || slot != (int64_t)CODX_SLOT || controller >= MAX_CONTROLLERS)
    {
        ((draw_emblem_t)UI_DrawEmblem_s)(editor, source, slot, controller, left, top, right, bottom, red, green, blue, alpha);
        return;
    }

    const float color[4] = { red, green, blue, alpha };
    const uint8_t* const entry = controller_slots(controller) + CODX_SLOT * SLOT_SIZE;

    if (entry[SLOT_USED])
        ((draw_layers_t)(base() + s1_addr::emblems::R_AddCmdDrawEmblem))(color, entry, LAYER_COUNT, false, left, top, right - left, bottom - top);
}

static void Cmd_EmblemDelete_f_d()
{
    ((emblem_command_t)Cmd_EmblemDelete_f_s)();
    write_codx_emblem(0);

    if (!controller_slots(0)[g_active_slot * SLOT_SIZE + SLOT_USED])
        g_active_slot = (int32_t)CODX_SLOT;

    save_slots(0);
    refresh_card(0);
}

static void load_icon_table()
{
    if (*(const uintptr_t*)(base() + s1_addr::emblems::emblemIconTable))
        return;

    const bool was_enabled = *(const uint8_t*)(base() + s1_addr::emblems::emblemSystemEnabled);

    if (!was_enabled)
        ((emblem_set_enabled_t)(base() + s1_addr::emblems::Emblem_SetEnabled))(true);

    ((emblem_load_t)(base() + s1_addr::emblems::Emblem_Init))();
    ((emblem_load_t)(base() + s1_addr::emblems::Emblem_LoadIconTable))();
}

static int32_t LUI_CoD_LuaCall_EmblemsEnabled_d(uintptr_t state)
{
    load_icon_table();
    load_slots();
    refresh_card(0);

    lua_push_bool(state, emblems_enabled());

    return 1;
}

static int32_t LUI_CoD_LuaCall_IsDownloadOfAllEmblemsFinished_d(uintptr_t state)
{
    load_icon_table();

    lua_push_bool(state, true);

    return 1;
}

static void apply_requested()
{
    static uintptr_t dvar = 0;
    char value[16];

    if (!dvar)
        dvar = iw_dvar_find(APPLY_DVAR);

    if (!dvar || !iw_dvar_text(dvar, IW_DVAR_CURRENT, value, sizeof(value)) || !value[0])
        return;

    ((set_dvar_string_t)(base() + s1_addr::console::Dvar_SetStringByName))(APPLY_DVAR, "");

    if (!g_slots_loaded || atoi(value) != (int)CODX_SLOT)
        return;

    g_active_slot = (int32_t)CODX_SLOT;
    ((emblem_controller_slot_t)Emblem_SetActive_s)(0, CODX_SLOT);
    save_slots(0);
    refresh_card(0);
}

void s1_emblems_frame()
{
    apply_requested();

    if (g_clear_busy)
    {
        g_clear_busy = false;
        *(uint8_t*)(base() + s1_addr::emblems::emblemUploadBusy) = 0;
    }

    if (g_slots_loaded && ++g_card_frames >= FRAMES_BETWEEN_CARDS)
    {
        g_card_frames = 0;
        refresh_card(0);
    }

    const uintptr_t dvar = *(const uintptr_t*)(base() + s1_addr::emblems::emblems_active);

    if (!dvar)
        return;

    int32_t* const current = (int32_t*)(dvar + IW_DVAR_CURRENT);

    if (*current == 1)
        return;

    *current = 1;
    *(int32_t*)(dvar + IW_DVAR_LATCHED) = 1;
}

bool s1_emblems_install()
{
    const bool hooked = HOOK(LUI_CoD_LuaCall_EmblemsEnabled, base() + s1_addr::emblems::LUI_CoD_LuaCall_EmblemsEnabled)
        && HOOK(LUI_CoD_LuaCall_IsDownloadOfAllEmblemsFinished, base() + s1_addr::emblems::LUI_CoD_LuaCall_IsDownloadOfAllEmblemsFinished)
        && HOOK(Emblem_UploadToSlot, base() + s1_addr::emblems::Emblem_UploadToSlot)
        && HOOK(Cmd_EmblemDelete_f, base() + s1_addr::emblems::Cmd_EmblemDelete_f)
        && HOOK(Emblem_SetActive, base() + s1_addr::emblems::Emblem_SetActive)
        && HOOK(UI_DrawEmblem, base() + s1_addr::emblems::UI_DrawEmblem)
        && HOOK(Emblem_IsIconLocked, base() + s1_addr::emblems::Emblem_IsIconLocked)
        && HOOK(Emblem_IsIconAvailable, base() + s1_addr::emblems::Emblem_IsIconAvailable);

    if (!hooked)
        log_warning("emblems", "emblems may stay hidden, some functions could not be hooked");

    if (!patch_code(base() + s1_addr::emblems::Emblem_IsIconLocked_savedUnlock, SKIP_SAVED_UNLOCK, sizeof(SKIP_SAVED_UNLOCK)) || !patch_code(base() + s1_addr::emblems::LiveStorage_IsItemUnlockedFromTable_savedUnlock, SKIP_SAVED_UNLOCK, sizeof(SKIP_SAVED_UNLOCK)))
        log_warning("emblems", "emblems and calling cards may show unlocked without their challenge");

    return hooked;
}
