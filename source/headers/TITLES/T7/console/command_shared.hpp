#pragma once

namespace t7_cmd
{
using add_ammo_t = void (*)(uintptr_t, uint64_t, int, uint32_t);
using clip_size_t = int (*)(uint64_t);
using find_asset_t = uintptr_t (*)(uint64_t, const char*, uint64_t, uint64_t);
using max_ammo_t = int (*)(uintptr_t, uint64_t, uint32_t);
using send_command_t = void (*)(uintptr_t, int, const char*, ...);

inline constexpr char CHEATS_NAME[] = "sv_cheats";
inline constexpr char FRONTEND_MAP[] = "core_frontend";
inline constexpr int32_t SESSION_MODE_BITS = 0xF;
inline constexpr int32_t SESSION_MODE_ZM = 0;
inline constexpr int32_t SESSION_MODE_MP = 1;
inline constexpr int32_t SESSION_MODE_CP = 2;
inline constexpr int32_t SESSION_MODE_NONE = 3;

inline constexpr int CLIENT_SLOTS = 64;
inline constexpr int MUTE_SLOTS = 18;
inline constexpr size_t ENTITY_SIZE = 1264;
inline constexpr size_t ENTITY_CLIENT = 592;
inline constexpr size_t ENTITY_BOT_POINTER = 632;
inline constexpr size_t ENTITY_HEALTH = 712;
inline constexpr size_t ENTITY_MAX_HEALTH = 716;
inline constexpr size_t CLIENT_OTHER_FLAGS = 32;
inline constexpr uint32_t OTHER_FLAG_GOD = 1;
inline constexpr uintptr_t SERVER_CLIENT_SIZE = 938608;
inline constexpr char GAME_MESSAGE = ';';
inline constexpr char LITERAL_TEXT = 0x15;

inline constexpr size_t PS_WEAPON = 704;
inline constexpr int WEAPON_SLOT_COUNT = 15;
inline constexpr uint64_t WEAPON_INDEX_MASK = 0x1FF;
inline constexpr size_t WEAPON_NAME_SIZE = 256;
inline constexpr int32_t INVENTORY_ITEM = 2;
inline constexpr int CYCLE_MAX = 512;
inline constexpr int DROP_ONE = 1;
inline constexpr int DROP_ALL = 2;

inline constexpr uintptr_t VM_TOP = 32;
inline constexpr uintptr_t VM_PARAMS = 52;
inline constexpr uintptr_t VALUE_SIZE = 16;

enum move_mode_t
{
    MOVE_NORMAL,
    MOVE_NOCLIP,
    MOVE_UFO,
};

struct cycle_t
{
    uint16_t list[CYCLE_MAX];
    int      count;
    int      cursor;
    bool     saved[CYCLE_MAX];
    int32_t  clip[CYCLE_MAX];
    int32_t  stock[CYCLE_MAX];
    uint64_t options[CYCLE_MAX][2];
};

struct pending_t
{
    bool give;
    char name[WEAPON_NAME_SIZE];
    int  amount;
};

extern volatile int g_command_player;
uint8_t* dvar_at(uintptr_t offset);
bool server_running();
bool hosting(const char* tag);
uintptr_t player_entity(int entity);
uintptr_t entity_client(int entity);
int command_player();
int32_t* health_of(int entity);
void game_message(int entity, const char* tag, const char* text);
void send_message(int entity);

extern volatile bool g_cheats;
extern volatile bool g_cheat_used;
extern volatile bool g_reset_cheat_dvars;
int force_cheats(uint32_t value);
bool cheats_on();
bool cheated_now();
bool cheated_match();
bool cheats_ok(const char* tag, int* entity, uintptr_t* client);
void reset_cheat_dvars();
bool cheat_refused(const char* command);
void note_typed_dvar(const char* name);
bool on_frontend();
void match_exit_tick();
void set_cheats(bool on);
void publish_cheated();

extern volatile bool g_muted[MUTE_SLOTS];
bool cheat_forwarded(const console_args_t& args);
bool forward_install();

extern move_mode_t g_move[CLIENT_SLOTS];
void send_move_state(int entity);
void clear_move_mirror();
bool move_install();

extern bool g_move_god[CLIENT_SLOTS];
extern bool g_god_before[CLIENT_SLOTS];
extern bool g_demigod[CLIENT_SLOTS];
extern bool g_notarget[CLIENT_SLOTS];
extern bool g_notarget_clear[CLIENT_SLOTS];
extern bool g_kill_pending[CLIENT_SLOTS];
void apply_notarget(int entity);
void apply_kill(int entity);
bool damage_install();

bool ranking_install();

void weapon_limit_tick();

extern bool g_sustain;
void players_tick();
bool think_install();

extern volatile int g_bots_wanted;
extern volatile int g_bots_unwanted;
void run_bots();

uint64_t slot_weapon(uintptr_t client, int slot);
bool holds(uintptr_t client, uint64_t weapon);
const char* weapon_name(uint64_t weapon);
uint64_t weapon_named(const char* name);
int stock(uintptr_t client, uint64_t weapon);
void add_ammo(int entity, uint64_t weapon, int amount);
int32_t* clip_of(uintptr_t client, uint64_t weapon);
void remove_ammo(int entity, uintptr_t client, uint64_t weapon, int amount);
bool can_have(const char* name);
int32_t inventory_type(uint64_t weapon);
bool player_can_have(uint64_t weapon);
bool gun_slot(uint64_t weapon);
bool primary(uint64_t weapon);
bool specialist(uint64_t weapon);
bool upgraded(uint64_t weapon);
void stock_name(uint64_t weapon, char* out, size_t size);
void fill_clip(uintptr_t client, uint64_t weapon);
void fill_reserve(int entity, uintptr_t client, uint64_t weapon);
const uint64_t* slot_options(uintptr_t client, uint64_t weapon);
void learn_pap_camo(uintptr_t client);
bool give_with_options(int entity, uintptr_t client, uint64_t weapon, uint64_t first, uint64_t second);
bool give_into_slot(int entity, uintptr_t client, uint64_t weapon);
void switch_to(int entity, uintptr_t client, uint64_t weapon);

extern cycle_t g_cycle[LOCAL_PLAYERS];
int cycle_find(int entity, uint64_t weapon);
void cycle_add(int entity, uint64_t weapon);
void cycle_clear(int entity);
void cycle_start(int entity, uintptr_t client);
void cycle_order(int entity);
void cycle_remove(int entity, int at);
void track_weapon(int entity, uintptr_t client);

extern pending_t g_pending[LOCAL_PLAYERS];
extern volatile bool g_pending_ready[LOCAL_PLAYERS];
extern volatile int g_drop_ready[LOCAL_PLAYERS];
void take_weapon(uintptr_t client, uint64_t weapon);
void run_pending(int entity, uintptr_t client);
void run_drop(int entity, uintptr_t client);
}
