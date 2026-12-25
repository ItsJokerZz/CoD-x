#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"
#include <vector>

static constexpr size_t VM_STRIDE = 0x8A38;
static constexpr size_t VM_STACK_END = 8;
static constexpr size_t VM_TOP = 32;
static constexpr size_t VM_FATAL = 42;
static constexpr size_t VM_OUT_COUNT = 48;
static constexpr size_t VM_IN_COUNT = 52;
static constexpr size_t VALUE_SIZE = 16;
static constexpr size_t VALUE_TYPE = 8;
static constexpr uint32_t TYPE_STRING = 2;
static constexpr uint32_t TYPE_HASH = 5;
static constexpr uint32_t TYPE_INT = 7;
static constexpr uint32_t FS_GAME_HASH = 0x5BF97A95;
static constexpr char FS_GAME[] = "fs_game";
static constexpr char FS_GAME_USERMAPS[] = "usermaps";
static constexpr size_t ERROR_SLOT_STRIDE = 14;
static constexpr size_t ERROR_SLOT_TEXT = 2;
static constexpr size_t ERROR_TEXT_MAX = 1024;
static constexpr size_t STRING_ENTRY = 28;
static constexpr size_t STRING_TEXT = 4;

static constexpr size_t ENTITY_STRIDE = 1264;
static constexpr size_t ENTITY_CLIENT = 592;
static constexpr size_t ENTITY_BOT = 632;
static constexpr size_t ENTITY_FLAGS = 680;
static constexpr uint32_t FLAG_GOD = 1;
static constexpr uint32_t FLAG_DEMIGOD = 2;

static constexpr uint32_t DVAR_SAVED = 1;
static constexpr uint32_t DVAR_MOD_FLAGS = 0x20001;

static constexpr int CHARACTER_MODES = 4;
static constexpr size_t CHARACTER_STRIDE = 24;
static constexpr uint32_t CHARACTER_NO_MODE = 3;
static constexpr int STATS_TABLES = 60;
static constexpr int RECENT_TABLES = 16;
static constexpr size_t RECENT_TABLE_SIZE = 272;
static constexpr size_t RECENT_TABLE_ASSET = 264;

static constexpr int SAVE_FRAMES = 120;
static constexpr char VAR_VERB[] = "modvar";
static constexpr int32_t CLIENT_FX_SLOTS = 1024;
static constexpr uintptr_t CLIENT_FX_STRIDE = 16;

using lookup_t = void* (*)(int hash, int* type, int* min_args, int* max_args);
using free_value_t = void (*)(uint32_t, uintptr_t);
using const_string_t = uint32_t (*)(uint32_t, uint32_t);
using script_error_t = void (*)(uint32_t);
using overflow_t = void (*)();
using add_string_t = void (*)(uint32_t, const char*);
using find_fx_t = int32_t (*)(const char*);
using dvar_set_from_string_t = void (*)(uintptr_t, const char*, uint32_t);
using dvar_set_by_name_t = void (*)(const char*, const char*, uint32_t, uint32_t);

struct builtin_t
{
    uint32_t hash;
    void*    handler;
    int      min_args;
    int      max_args;
};

struct mod_var_t
{
    std::string name;
    std::string value;
};

static void* Scr_GetFunction_s = nullptr;
static void* Scr_GetMethod_s = nullptr;
static void* CScr_GetFunction_s = nullptr;
static void* CScrCmd_PlayViewmodelFX_s = nullptr;
static void* Scr_GetDvarString_s = nullptr;

static int g_vars_lock = 0;
static std::vector<mod_var_t>* g_vars = nullptr;
static volatile bool g_vars_read = false;
static volatile bool g_vars_dirty = false;
static volatile bool g_vars_restored = false;
static int g_save_wait = 0;

static uintptr_t vm(uint32_t inst)
{
    return game_offset(t7_addr::server::scrVmPub) + VM_STRIDE * (uintptr_t)inst;
}

static void script_error(uint32_t inst, const char* text)
{
    uint64_t* const pending = (uint64_t*)game_offset(t7_addr::maps::scrVarPub) + ERROR_SLOT_STRIDE * (uintptr_t)inst + ERROR_SLOT_TEXT;

    if (!*pending)
    {
        char* const buffer = (char*)game_offset(t7_addr::maps::scrErrorBuffer);

        snprintf(buffer, ERROR_TEXT_MAX, "%s", text);
        *pending = (uint64_t)buffer;
    }

    *(uint8_t*)(vm(inst) + VM_FATAL) = 0;
    ((script_error_t)game_offset(t7_addr::maps::Scr_Error))(inst);
}

static const char* get_string(uint32_t inst, uint32_t index)
{
    const uint32_t id = ((const_string_t)game_offset(t7_addr::maps::Scr_GetConstString))(inst, index);
    const uintptr_t strings = *(const uintptr_t*)game_offset(t7_addr::server::scrStringTable);

    return id && strings ? (const char*)(strings + STRING_ENTRY * (uintptr_t)id + STRING_TEXT) : nullptr;
}

static void add_int(uint32_t inst, int32_t value)
{
    const uintptr_t state = vm(inst);
    uint64_t* const top = (uint64_t*)(state + VM_TOP);
    uint32_t* const incoming = (uint32_t*)(state + VM_IN_COUNT);

    if (*incoming)
    {
        uint64_t at = *top;
        uint32_t left = *incoming;

        *top -= VALUE_SIZE * (uint64_t)left;
        *incoming = 0;

        for (; left; --left, at -= VALUE_SIZE)
            ((free_value_t)game_offset(t7_addr::server::RemoveRefToValue))(inst, at);
    }

    if (*top == *(const uint64_t*)(state + VM_STACK_END))
        ((overflow_t)game_offset(t7_addr::maps::Scr_StackOverflow))();

    *top += VALUE_SIZE;
    ++*(uint32_t*)(state + VM_OUT_COUNT);
    *(uint32_t*)(*top + VALUE_TYPE) = TYPE_INT;
    *(int32_t*)(*top) = value;
}

static bool valid_name(const char* name)
{
    if (!name || !name[0])
        return false;

    for (const char* c = name; *c; ++c)
        if (!isalnum((uint8_t)*c) && *c != '_')
            return false;

    return true;
}

static bool using_mods()
{
    if (t7_usermaps_mod_loaded())
        return true;

    const char* const map = t7_dvar_text("mapname");

    return map && map[0] && t7_usermaps_known(map);
}

static void remember(const char* name, const char* value, bool changed)
{
    if (!g_vars)
        g_vars = new std::vector<mod_var_t>;

    mod_var_t* slot = nullptr;
    bool added = false;

    for (mod_var_t& var : *g_vars)
        if (!strcasecmp(var.name.c_str(), name))
            slot = &var;

    if (!slot)
    {
        slot = &g_vars->emplace_back();
        slot->name = name;
        added = true;
    }

    std::string clean = value;

    for (char& c : clean)
        c = c == '"' ? '\'' : (c == '\n' || c == '\r') ? ' ' : c;

    if (!added && slot->value == clean)
        return;

    slot->value = clean;

    if (changed)
        g_vars_dirty = true;
}

static void read_var(const console_args_t& args, void*)
{
    if (args.argc >= 3 && !strcasecmp(args.argv[0], VAR_VERB) && valid_name(args.argv[1]))
        remember(args.argv[1], args.argv[2], false);
}

static void read_vars()
{
    if (g_vars_read)
        return;

    char path[288];

    if (!t7_user_file(0, T7_SETTINGS_FILE, path, sizeof(path)))
        return;

    g_vars_read = true;
    console_config_each(path, read_var, nullptr);
}

static void restore_vars()
{
    if (g_vars_restored || !using_mods())
        return;

    spin_lock(&g_vars_lock);

    if (!g_vars_restored)
    {
        g_vars_restored = true;
        read_vars();

        for (size_t i = 0; g_vars && i < g_vars->size(); ++i)
        {
            const mod_var_t& var = (*g_vars)[i];

            if (!t7_dvar_find(var.name.c_str()))
                ((dvar_set_by_name_t)game_offset(t7_addr::console::Dvar_SetByName))(var.name.c_str(), var.value.c_str(), 0, DVAR_MOD_FLAGS);
        }
    }

    spin_unlock(&g_vars_lock);
}

static void is_using_mods(uint32_t inst)
{
    add_int(inst, using_mods() ? 1 : 0);
}

static void mod_var(uint32_t inst)
{
    const char* const name = get_string(inst, 0);

    if (!name || !name[0])
        return;

    if (!valid_name(name))
    {
        char text[256];

        snprintf(text, sizeof(text), "Dvar %s has an invalid dvar name", name);
        script_error(inst, text);
        return;
    }

    const char* const value = get_string(inst, 1);

    if (!value || !using_mods())
        return;

    const uintptr_t dvar = t7_dvar_find(name);

    if (dvar)
    {
        if (!(*(const uint32_t*)(dvar + T7_DVAR_FLAGS) & DVAR_SAVED))
            return;

        ((dvar_set_from_string_t)game_offset(t7_addr::maps::Dvar_SetFromString))(dvar, value, 0);
    }
    else
        ((dvar_set_by_name_t)game_offset(t7_addr::console::Dvar_SetByName))(name, value, 0, DVAR_MOD_FLAGS);

    spin_lock(&g_vars_lock);
    read_vars();
    remember(name, value, true);
    spin_unlock(&g_vars_lock);
}

void t7_usermap::clear_character_tables()
{
    for (int i = 0; i < CHARACTER_MODES; ++i)
    {
        const uintptr_t entry = game_offset(t7_addr::maps::characterTables) + CHARACTER_STRIDE * (uintptr_t)i;

        *(uint32_t*)entry = CHARACTER_NO_MODE;
        *(uint32_t*)(entry + 4) = CHARACTER_NO_MODE;
        *(uint64_t*)(entry + 8) = 0;
        *(uint64_t*)(entry + 16) = 0;
    }
}

static void clear_recent_tables(uintptr_t first)
{
    for (int i = 0; i < RECENT_TABLES; ++i)
        *(uint64_t*)(first + RECENT_TABLE_SIZE * (uintptr_t)i + RECENT_TABLE_ASSET) = 0;
}

void t7_usermap::forget_tables()
{
    uint64_t* const stats = (uint64_t*)game_offset(t7_addr::maps::statsTables);

    clear_character_tables();

    for (int i = 0; i < STATS_TABLES; ++i)
        stats[i] = 0;

    clear_recent_tables(game_offset(t7_addr::maps::recentStringTables));
    clear_recent_tables(game_offset(t7_addr::maps::recentStructuredTables));
}

static void clear_all_character_tables(uint32_t)
{
    t7_usermap::clear_character_tables();
}

static void nothing(uint32_t)
{
}

static void nothing_on(uint32_t, uint32_t, uint32_t)
{
}

static void bot_toggle(uint32_t entity, uint32_t class_number, uint32_t own, uint32_t other)
{
    if ((uint16_t)class_number)
    {
        script_error(0, "not an entity");
        return;
    }

    const uintptr_t ent = game_offset(t7_addr::server::g_entities) + ENTITY_STRIDE * (uintptr_t)entity;

    if (!*(const uint64_t*)(ent + ENTITY_CLIENT) || !*(const uint64_t*)(ent + ENTITY_BOT))
    {
        char text[64];

        snprintf(text, sizeof(text), "Entity %i is not a bot", (int)entity);
        script_error(0, text);
        return;
    }

    uint32_t* const flags = (uint32_t*)(ent + ENTITY_FLAGS);

    *flags = (*flags ^ own) & ~other;
    add_int(0, (*flags & own) ? 1 : 0);
}

static void bot_toggle_god_mode(uint32_t, uint32_t entity, uint32_t class_number)
{
    bot_toggle(entity, class_number, FLAG_GOD, FLAG_DEMIGOD);
}

static void bot_toggle_demigod_mode(uint32_t, uint32_t entity, uint32_t class_number)
{
    bot_toggle(entity, class_number, FLAG_DEMIGOD, FLAG_GOD);
}

static constexpr uint32_t SET_DVAR_HASH = 0x6C1294B8;
static constexpr char SCRIPT_REFUSED_DVAR[] = "sv_cheats";

using script_builtin_t = void (*)(uint32_t);

static script_builtin_t g_set_dvar = nullptr;
static bool g_set_dvar_noted = false;

static void set_dvar(uint32_t inst)
{
    const char* const name = get_string(inst, 0);

    if (name && !strcasecmp(name, SCRIPT_REFUSED_DVAR))
    {
        if (!g_set_dvar_noted)
        {
            g_set_dvar_noted = true;
            log_info("maps", "A map script tried to change %s, ignored like on PC", SCRIPT_REFUSED_DVAR);
        }

        return;
    }

    g_set_dvar(inst);
}

static const builtin_t COMMON_FUNCTIONS[] = {
    { 0x77110410, (void*)is_using_mods, 0, 0 },
    { 0x8B57C052, (void*)mod_var, 2, 2 },
    { 0x4C0DC03D, (void*)clear_all_character_tables, 0, 0 },
    { 0x2BAFB34F, (void*)nothing, 1, 1 },
};

static const builtin_t GSC_FUNCTIONS[] = {
    { 0x594D2BDF, (void*)nothing, 1, 1 },
    { 0x64F7CBC3, (void*)nothing, 0, 0 },
};

static const builtin_t GSC_METHODS[] = {
    { 0xAF89AC8F, (void*)bot_toggle_god_mode, 0, 0 },
    { 0xA71FA5A2, (void*)bot_toggle_demigod_mode, 0, 0 },
    { 0xFA5D216B, (void*)nothing_on, 2, 2 },
    { 0xE1F3D6D7, (void*)nothing_on, 0, 0 },
};

template <size_t N>
static void* find(const builtin_t (&table)[N], int hash, int* type, int* min_args, int* max_args)
{
    for (const builtin_t& builtin : table)
    {
        if (builtin.hash != (uint32_t)hash)
            continue;

        if (type)
            *type = 0;

        if (min_args)
            *min_args = builtin.min_args;

        if (max_args)
            *max_args = builtin.max_args;

        return builtin.handler;
    }

    return nullptr;
}

static void* Scr_GetFunction_d(int hash, int* type, int* min_args, int* max_args)
{
    restore_vars();

    if (void* const found = ((lookup_t)Scr_GetFunction_s)(hash, type, min_args, max_args))
    {
        if ((uint32_t)hash != SET_DVAR_HASH)
            return found;

        g_set_dvar = (script_builtin_t)found;
        return (void*)set_dvar;
    }

    if (void* const common = find(COMMON_FUNCTIONS, hash, type, min_args, max_args))
        return common;

    return find(GSC_FUNCTIONS, hash, type, min_args, max_args);
}

static void* Scr_GetMethod_d(int hash, int* type, int* min_args, int* max_args)
{
    if (void* const found = ((lookup_t)Scr_GetMethod_s)(hash, type, min_args, max_args))
        return found;

    return find(GSC_METHODS, hash, type, min_args, max_args);
}

static void* CScr_GetFunction_d(int hash, int* type, int* min_args, int* max_args)
{
    if (void* const found = ((lookup_t)CScr_GetFunction_s)(hash, type, min_args, max_args))
        return found;

    return find(COMMON_FUNCTIONS, hash, type, min_args, max_args);
}

void t7_builtins_modvar(const char* name, const char* value)
{
    if (!valid_name(name) || !value)
        return;

    if (!t7_dvar_find(name))
        ((dvar_set_by_name_t)game_offset(t7_addr::console::Dvar_SetByName))(name, value, 0, DVAR_MOD_FLAGS);

    spin_lock(&g_vars_lock);
    remember(name, value, false);
    spin_unlock(&g_vars_lock);
}

static bool asks_for_fs_game(uint32_t inst)
{
    const uintptr_t state = vm(inst);

    if (*(const uint32_t*)(state + VM_IN_COUNT) < 1)
        return false;

    const uint8_t* const top = *(const uint8_t* const*)(state + VM_TOP);

    if (!top)
        return false;

    const uint32_t type = *(const uint32_t*)(top + VALUE_TYPE);

    if (type == TYPE_HASH || type == TYPE_INT)
        return *(const uint32_t*)top == FS_GAME_HASH;

    const uint32_t id = *(const uint32_t*)top;
    const uintptr_t strings = *(const uintptr_t*)game_offset(t7_addr::server::scrStringTable);

    return type == TYPE_STRING && id && strings && str_equals_nocase((const char*)(strings + STRING_ENTRY * (uintptr_t)id + STRING_TEXT), FS_GAME);
}

static uint64_t Scr_GetDvarString_d(HOOK_ARGS)
{
    const uint32_t inst = (uint32_t)a1;

    if (inst > 1 || !asks_for_fs_game(inst) || !using_mods())
        return ((hook_passthrough_t)Scr_GetDvarString_s)(HOOK_FORWARD);

    const char* const mod = t7_usermaps_active_mod();

    ((add_string_t)game_offset(t7_addr::server::Scr_AddString))(inst, mod[0] ? mod : FS_GAME_USERMAPS);

    return 0;
}

static uint64_t CScrCmd_PlayViewmodelFX_d(HOOK_ARGS)
{
    const uint32_t inst = (uint32_t)a1;
    const char* const name = get_string(inst, 1);
    const int32_t index = name ? ((find_fx_t)game_offset(t7_addr::maps::CG_FindClientFX))(name) : 0;

    if (index > 0 && index < CLIENT_FX_SLOTS && *(const uint64_t*)game_offset(t7_addr::maps::clientFxDefs + CLIENT_FX_STRIDE * (uintptr_t)index))
        return ((hook_passthrough_t)CScrCmd_PlayViewmodelFX_s)(HOOK_FORWARD);

    char text[256];

    snprintf(text, sizeof(text), "PlayViewmodelFX %s is not precached by the linker", name ? name : "");
    script_error(inst, text);

    return 0;
}

bool t7_builtins_install()
{
    const bool functions = HOOK(Scr_GetFunction, game_offset(t7_addr::maps::Scr_GetFunction));
    const bool methods = HOOK(Scr_GetMethod, game_offset(t7_addr::maps::Scr_GetMethod));
    const bool client = HOOK(CScr_GetFunction, game_offset(t7_addr::maps::CScr_GetFunction));

    if (!functions || !methods || !client)
        log_error("maps", "Couldn't add the PC script functions, some PC maps may not start");

    if (!HOOK(CScrCmd_PlayViewmodelFX, game_offset(t7_addr::maps::CScrCmd_PlayViewmodelFX)))
        log_warning("maps", "Weapons with missing effects may crash the game, a hook failed.");

    if (!HOOK(Scr_GetDvarString, game_offset(t7_addr::maps::Scr_GetDvarString)))
        log_warning("maps", "Maps and mods that ask which mod is loaded get no answer, a hook failed.");

    return functions && methods && client;
}

static constexpr char SAVE_FOLDER_DVAR[] = "codx_save_folder";
static constexpr int SAVE_FOLDER_FRAMES = 60;
static int g_save_folder_wait = 0;
static char g_save_owner[64] = "-";

static void save_folder_owner(char* out, size_t size)
{
    out[0] = 0;

    const char* const mod = t7_usermaps_active_mod();
    const char* const map = t7_dvar_text("mapname");
    const char* source = nullptr;

    if (mod[0])
        source = mod;
    else if (map && map[0] && t7_usermaps_known(map))
        source = map;

    if (!source)
        return;

    size_t used = 0;

    for (const char* c = source; *c && used + 1 < size; ++c)
    {
        const char ch = *c;
        const bool keep = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-' || ch == '.';

        out[used++] = keep ? ch : '_';
    }

    out[used] = 0;
}

static void save_folder_tick()
{
    if (++g_save_folder_wait < SAVE_FOLDER_FRAMES)
        return;

    g_save_folder_wait = 0;

    char owner[64];

    save_folder_owner(owner, sizeof(owner));

    if (!strcmp(owner, g_save_owner))
        return;

    char user[256];
    char folder[352] = "";

    if (owner[0])
    {
        if (!t7_user_folder(0, user, sizeof(user)))
            return;

        snprintf(folder, sizeof(folder), "%s/saves/%s/", user, owner);
        dir_make_all(folder);
    }

    str_copy(g_save_owner, sizeof(g_save_owner), owner);
    ((dvar_set_by_name_t)game_offset(t7_addr::console::Dvar_SetByName))(SAVE_FOLDER_DVAR, folder, 0, DVAR_MOD_FLAGS);
}

void t7_builtins_frame()
{
    save_folder_tick();

    if (!g_vars_dirty || ++g_save_wait < SAVE_FRAMES)
        return;

    g_save_wait = 0;

    char path[288];

    if (!t7_user_file(0, T7_SETTINGS_FILE, path, sizeof(path)))
        return;

    std::vector<std::string> keys;
    std::vector<std::string> lines;
    std::vector<const char*> key_list;
    std::vector<const char*> line_list;

    spin_lock(&g_vars_lock);
    g_vars_dirty = false;

    for (size_t i = 0; g_vars && i < g_vars->size(); ++i)
    {
        const mod_var_t& var = (*g_vars)[i];

        keys.push_back(std::string(VAR_VERB) + " " + var.name);
        lines.push_back(keys.back() + " \"" + var.value + "\"");
    }

    spin_unlock(&g_vars_lock);

    for (size_t i = 0; i < keys.size(); ++i)
    {
        key_list.push_back(keys[i].c_str());
        line_list.push_back(lines[i].c_str());
    }

    if (!keys.empty() && !console_config_set_many_in(path, key_list.data(), line_list.data(), (int)keys.size()))
        log_warning("maps", "Couldn't save the mod variables to %s", T7_SETTINGS_FILE);
}
