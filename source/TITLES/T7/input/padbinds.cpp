#include "TITLES/T7/includes.hpp"
#include <vector>

using add_text_t = void (*)(int32_t, const char*);

static constexpr int32_t PAD_KEYS = 32;
static constexpr int BIND_SLOTS = 2;
static constexpr int32_t BIND_COMMANDS = 64;
static constexpr int32_t LOCAL_CLIENTS = 4;
static constexpr uintptr_t MAP_CLIENT = 4;
static constexpr uintptr_t MAP_CONTROLLER = 8;
static constexpr uintptr_t MAP_SIZE = 32;
static constexpr uintptr_t KEY_STATES_SIZE = 0x100C;
static constexpr uintptr_t KEY_BINDING = 0x10;
static constexpr uintptr_t KEY_STRIDE = 16;
static constexpr uintptr_t CLIENT_UI_SIZE = 0x1078;
static constexpr uintptr_t CLIENT_UI_CATCHERS = 4;
static constexpr int32_t CATCH_BLOCKING = 0x19;
static constexpr uint32_t LOAD_DELAY_FRAMES = 60;
static constexpr uint32_t SAVE_FRAMES = 30;
static const char* const BIND_VERBS[BIND_SLOTS] = { "bind", "bind2" };
static const char* const UNBIND_VERBS[BIND_SLOTS] = { "unbind", "unbind2" };

struct pad_bind_t
{
    bool        custom;
    bool        held;
    int32_t     index;
    const char* text;
    const char* saved;
};

struct pad_player_t
{
    uint32_t   user;
    uint32_t   ready_frames;
    bool       loaded;
    bool       saved_valid;
    pad_bind_t binds[BIND_SLOTS][PAD_KEYS];
};

struct file_binds_t
{
    bool given[BIND_SLOTS][PAD_KEYS];
    const char* text[BIND_SLOTS][PAD_KEYS];
};

static pad_player_t g_players[LOCAL_PLAYERS] = {};
static uint32_t g_frames = 0;

static bool pad_range(int32_t key)
{
    return (key >= 1 && key <= 6) || (key >= 14 && key <= 25) || (key >= 28 && key <= 31);
}

static const char* key_name(int32_t key)
{
    if (!pad_range(key))
        return nullptr;

    const char* const name = ((const char* const*)(game_base() + t7_addr::input::keyNames))[key];

    return name && name[0] ? name : nullptr;
}

static int32_t key_from_name(const char* name)
{
    if (!name || !name[0])
        return -1;

    for (int32_t key = 1; key < PAD_KEYS; ++key)
    {
        const char* const known = key_name(key);

        if (known && str_equals_nocase(known, name))
            return key;
    }

    return -1;
}

static int verb_slot(const char* verb, const char* const* verbs)
{
    for (int slot = 0; slot < BIND_SLOTS; ++slot)
        if (str_equals_nocase(verb, verbs[slot]))
            return slot;

    return -1;
}

static const char* command_name(int32_t index)
{
    if (index <= 0 || index >= BIND_COMMANDS)
        return "";

    const char* const name = ((const char* const*)(game_base() + t7_addr::input::padBindCommands))[index];

    return name ? name : "";
}

static std::string normalize(const char* in)
{
    std::string out;
    bool space = false;

    for (const char* c = in; *c; ++c)
    {
        if (*c == ' ' || *c == '\t')
        {
            space = !out.empty();
            continue;
        }

        if (space)
            out += ' ';

        space = false;
        out += *c;
    }

    return out;
}

static int32_t listed_index(const char* part)
{
    const std::string clean = normalize(part);

    if (clean.empty())
        return 0;

    for (int32_t index = 1; index < BIND_COMMANDS; ++index)
        if (str_equals_nocase(command_name(index), clean.c_str()))
            return index;

    return 0;
}

template <typename each_t>
static void each_part(const char* text, each_t each)
{
    std::string part;

    for (const char* c = text;; ++c)
    {
        if (*c && *c != ';')
        {
            part += *c;
            continue;
        }

        const std::string clean = normalize(part.c_str());

        if (!clean.empty())
            each(clean.c_str());

        part.clear();

        if (!*c)
            break;
    }
}

static int32_t first_listed(const char* text)
{
    int32_t found = 0;

    each_part(text, [&](const char* part)
    {
        if (!found)
            found = listed_index(part);
    });

    return found;
}

static int32_t lc_of(int32_t controller)
{
    for (int32_t i = 0; i < LOCAL_CLIENTS; ++i)
    {
        const uintptr_t entry = game_base() + t7_addr::client::localClients + (uintptr_t)i * MAP_SIZE;

        if (*(const int32_t*)(entry + MAP_CONTROLLER) != controller)
            continue;

        const int32_t lc = *(const int32_t*)(entry + MAP_CLIENT);

        if (lc >= 0 && lc < LOCAL_CLIENTS)
            return lc;
    }

    return -1;
}

static int32_t* binding_slot(int32_t lc, int32_t key, int slot)
{
    return (int32_t*)(game_base() + t7_addr::input::keyStates + (uintptr_t)lc * KEY_STATES_SIZE + KEY_BINDING + (uintptr_t)key * KEY_STRIDE + sizeof(int32_t) * (uintptr_t)slot);
}

static const char* effective_text(const pad_bind_t& bind, int32_t lc, int32_t key, int slot)
{
    if (bind.custom)
        return bind.text;

    return lc >= 0 ? command_name(*binding_slot(lc, key, slot)) : "";
}

static void set_custom(pad_bind_t& bind, const char* text)
{
    bind.custom = false;
    __sync_synchronize();
    bind.text = text_keep(text, strlen(text));
    bind.index = first_listed(text);
    __sync_synchronize();
    bind.custom = true;
}

static void enforce(int32_t controller)
{
    const pad_player_t& player = g_players[controller];
    const int32_t lc = lc_of(controller);

    if (lc < 0)
        return;

    for (int slot = 0; slot < BIND_SLOTS; ++slot)
    {
        for (int32_t key = 1; key < PAD_KEYS; ++key)
        {
            const pad_bind_t& bind = player.binds[slot][key];

            if (!bind.custom)
                continue;

            int32_t* const target = binding_slot(lc, key, slot);

            if (*target != bind.index)
                *target = bind.index;
        }
    }
}

static std::string join_args(const console_args_t& args, int from)
{
    std::string out;

    for (int i = from; i < args.argc; ++i)
    {
        if (i > from)
            out += ' ';

        out += args.argv[i];
    }

    return out;
}

static void collect_bind(const console_args_t& args, void* user)
{
    file_binds_t* const binds = (file_binds_t*)user;

    if (args.argc < 2)
        return;

    const int slot = verb_slot(args.argv[0], BIND_VERBS);
    const int32_t key = slot >= 0 ? key_from_name(args.argv[1]) : -1;

    if (key < 0)
        return;

    binds->given[slot][key] = true;

    const std::string text = join_args(args, 2);

    binds->text[slot][key] = text_keep(text.c_str(), text.size());
}

static bool same_text(const char* a, const char* b)
{
    return str_equals_nocase(normalize(a).c_str(), normalize(b).c_str());
}

static void load_player(int32_t controller, const char* path)
{
    pad_player_t& player = g_players[controller];
    const int32_t lc = lc_of(controller);

    if (lc < 0)
        return;

    file_binds_t* const binds = new file_binds_t;

    memset(binds, 0, sizeof(*binds));
    console_config_each(path, collect_bind, binds);

    for (int slot = 0; slot < BIND_SLOTS; ++slot)
    {
        for (int32_t key = 1; key < PAD_KEYS; ++key)
        {
            pad_bind_t& bind = player.binds[slot][key];

            if (!binds->given[slot][key] || bind.custom)
                continue;

            if (same_text(binds->text[slot][key], command_name(*binding_slot(lc, key, slot))))
                continue;

            set_custom(bind, binds->text[slot][key]);
        }
    }

    delete binds;

    player.loaded = true;
    enforce(controller);
}

static void save_player(int32_t controller, const char* path)
{
    pad_player_t& player = g_players[controller];
    const int32_t lc = lc_of(controller);

    if (lc < 0)
        return;

    const char* current[BIND_SLOTS][PAD_KEYS] = {};
    bool changed = !player.saved_valid;

    for (int slot = 0; slot < BIND_SLOTS; ++slot)
    {
        for (int32_t key = 1; key < PAD_KEYS; ++key)
        {
            const char* const name = key_name(key);

            if (!name)
                continue;

            const char* const text = effective_text(player.binds[slot][key], lc, key, slot);

            current[slot][key] = text;
            changed = changed || !player.binds[slot][key].saved || strcmp(text, player.binds[slot][key].saved);
        }
    }

    if (!changed)
        return;

    std::vector<std::string> keys_text;
    std::vector<std::string> lines_text;

    for (int slot = 0; slot < BIND_SLOTS; ++slot)
    {
        for (int32_t key = 1; key < PAD_KEYS; ++key)
        {
            if (!current[slot][key])
                continue;

            const std::string start = std::string(BIND_VERBS[slot]) + " " + key_name(key);

            keys_text.push_back(start);
            lines_text.push_back(start + " \"" + (strpbrk(current[slot][key], "\"\r\n") ? "" : current[slot][key]) + "\"");
        }
    }

    if (keys_text.empty())
        return;

    std::vector<const char*> keys;
    std::vector<const char*> lines;

    for (size_t i = 0; i < keys_text.size(); ++i)
    {
        keys.push_back(keys_text[i].c_str());
        lines.push_back(lines_text[i].c_str());
    }

    if (!console_config_set_many_in(path, keys.data(), lines.data(), (int)keys.size()))
    {
        log_warning("padbinds", "Couldn't write %s.", path);
        return;
    }

    for (int slot = 0; slot < BIND_SLOTS; ++slot)
        for (int32_t key = 1; key < PAD_KEYS; ++key)
            player.binds[slot][key].saved = current[slot][key];

    player.saved_valid = true;
}

void t7_pad_binds_frame()
{
    ++g_frames;

    for (int32_t controller = 0; controller < LOCAL_PLAYERS; ++controller)
    {
        pad_player_t& player = g_players[controller];
        const uint32_t user = t7_user_id(controller);

        if (user != player.user)
        {
            memset(&player, 0, sizeof(player));
            player.user = user;
        }

        if (!user)
            continue;

        if (player.loaded)
            enforce(controller);

        if (g_frames % SAVE_FRAMES)
            continue;

        char path[260];

        if (!t7_user_file(controller, T7_BINDS_FILE, path, sizeof(path)))
            continue;

        if (!player.loaded)
        {
            if (!t7_gamepad_ready(controller) || lc_of(controller) < 0)
            {
                player.ready_frames = 0;
                continue;
            }

            player.ready_frames += SAVE_FRAMES;

            if (player.ready_frames < LOAD_DELAY_FRAMES)
                continue;

            load_player(controller, path);
        }

        save_player(controller, path);
    }
}

bool t7_pad_binds_apply(const console_args_t& args, int player_number)
{
    if (args.argc < 2)
        return false;

    const int bind_slot = verb_slot(args.argv[0], BIND_VERBS);
    const int unbind_slot = verb_slot(args.argv[0], UNBIND_VERBS);
    const bool bind = bind_slot >= 0;
    const int slot = bind ? bind_slot : unbind_slot;

    if (slot < 0)
        return false;

    const int32_t key = key_from_name(args.argv[1]);

    if (key < 0)
        return false;

    const int32_t controller = player_number < 0 || player_number >= LOCAL_PLAYERS ? 0 : player_number;
    pad_player_t& player = g_players[controller];
    pad_bind_t& target = player.binds[slot][key];
    const char* const name = key_name(key);

    if (bind && args.argc == 2)
    {
        log_info(BIND_VERBS[slot], "\"%s\" = \"%s\"", name, effective_text(target, lc_of(controller), key, slot));
        return true;
    }

    set_custom(target, bind ? join_args(args, 2).c_str() : "");

    if (player.loaded)
        enforce(controller);

    return true;
}

static void run_extras(pad_bind_t& bind, int32_t lc, int32_t controller, bool down)
{
    const add_text_t add_text = (add_text_t)(game_base() + t7_addr::console::Cbuf_AddText);
    bool skipped_game = false;

    each_part(bind.text, [&](const char* part)
    {
        if (!skipped_game && bind.index && listed_index(part) == bind.index)
        {
            skipped_game = true;
            return;
        }

        if (!down && part[0] != '+')
            return;

        if (down && t7_commands_run_as(part, controller))
            return;

        add_text(lc, ((down ? std::string(part) : std::string("-") + (part + 1)) + "\n").c_str());
    });
}

void t7_pad_binds_quiet(int32_t lc, int32_t key, bool quiet)
{
    static int32_t s_saved[PAD_KEYS][BIND_SLOTS] = {};
    static int s_depth[PAD_KEYS] = {};

    if (lc < 0 || key < 1 || key >= PAD_KEYS)
        return;

    if (quiet)
    {
        if (s_depth[key]++ > 0)
            return;

        for (int slot = 0; slot < BIND_SLOTS; ++slot)
        {
            int32_t* const binding = binding_slot(lc, key, slot);

            s_saved[key][slot] = *binding;
            *binding = 0;
        }

        return;
    }

    if (s_depth[key] == 0 || --s_depth[key] > 0)
        return;

    for (int slot = 0; slot < BIND_SLOTS; ++slot)
        *binding_slot(lc, key, slot) = s_saved[key][slot];
}

void t7_pad_binds_key(int32_t lc, int32_t key, bool down, bool repeat)
{
    if (key < 1 || key >= PAD_KEYS)
        return;

    const int32_t controller = t7_user_controller_of(lc);

    if (controller < 0 || controller >= LOCAL_PLAYERS)
        return;

    pad_player_t& player = g_players[controller];
    bool blocked = false;

    if (down)
    {
        const int32_t catchers = *(const int32_t*)(game_base() + t7_addr::client::clientUi + (uintptr_t)lc * CLIENT_UI_SIZE + CLIENT_UI_CATCHERS);

        blocked = repeat || (catchers & CATCH_BLOCKING);
    }

    for (int slot = 0; slot < BIND_SLOTS; ++slot)
    {
        pad_bind_t& bind = player.binds[slot][key];

        if (!bind.custom)
        {
            bind.held = false;
            continue;
        }

        if (down)
        {
            if (blocked || bind.held)
                continue;

            bind.held = true;
            run_extras(bind, lc, controller, true);
            continue;
        }

        if (!bind.held)
            continue;

        bind.held = false;
        run_extras(bind, lc, controller, false);
    }
}
