#include "TITLES/S1/includes.hpp"

struct pc_omnvar_t
{
    const char* name;
    const char* text;
    uint8_t flags;
    int32_t type;
    int32_t value;
    int32_t minimum;
    int32_t bits;
    int32_t low;
    int64_t maximum;
    int32_t row;
};

static constexpr size_t OMNVAR_SIZE = 64;
static constexpr size_t OMNVAR_CAPACITY = 330;
static constexpr size_t OMNVAR_FLAGS = 8;
static constexpr size_t OMNVAR_TYPE = 12;
static constexpr size_t OMNVAR_VALUE = 16;
static constexpr size_t OMNVAR_TEXT = 24;
static constexpr size_t OMNVAR_MIN = 32;
static constexpr size_t OMNVAR_BITS = 36;
static constexpr size_t OMNVAR_LOW = 40;
static constexpr size_t OMNVAR_MAX = 48;
static constexpr size_t OMNVAR_ROW = 56;
static constexpr int32_t OMNVAR_STRING = 5;
static constexpr int OMNVAR_COUNTS = 6;
static const int32_t PC_COUNTS[OMNVAR_COUNTS] = { 95, 7, 210, 8, 151, 305 };
static constexpr int32_t PC_GAME_COUNT = 59;

static const pc_omnvar_t PC_OMNVARS[] = {
    { "ui_current_round", nullptr, 1, 3, 0, 1, 14, 1, 9999, 0 },
    { "ui_game_duration", nullptr, 1, 4, 0, 0, 0, 0, 0, 1 },
    { "ui_game_victor", nullptr, 0, 3, 0, 0, 2, 0, 2, 2 },
    { "ui_bomb_timer", nullptr, 1, 3, 0, 0, 3, 0, 4, 4 },
    { "ui_bomb_timer_endtime", nullptr, 0, 4, 0, 0, 0, 0, 0, 5 },
    { "ui_nuke_end_milliseconds", nullptr, 0, 4, 0, 0, 0, 0, 0, 6 },
    { "ui_match_countdown", nullptr, 1, 3, 0, 0, 7, 0, 80, 101 },
    { "ui_match_countdown_title", nullptr, 1, 3, 0, 0, 8, 0, 128, 102 },
    { "ui_match_countdown_toggle", nullptr, 1, 1, 0, 0, 1, 0, 0, 103 },
    { "ui_horde_support_drop_progress", nullptr, 3, 3, 0, 0, 7, 0, 100, 140 },
    { "ui_horde_round_number", nullptr, 3, 3, 0, 0, 14, 0, 9999, 141 },
    { "ui_horde_round_number_unlock", nullptr, 3, 3, 0, 0, 14, 0, 9999, 142 },
    { "ui_horde_enemies_left", nullptr, 3, 3, 0, 0, 7, 0, 100, 150 },
    { "ui_horde_show_objstatus", nullptr, 3, 3, 0, 0, 1, 0, 1, 153 },
    { "ui_horde_show_roundstats", nullptr, 3, 3, 0, 0, 1, 0, 1, 154 },
    { "ui_horde_objcount_1", nullptr, 3, 3, 0, 0, 7, 0, 100, 155 },
    { "ui_horde_objmax_1", nullptr, 3, 3, 0, 0, 7, 0, 100, 156 },
    { "ui_horde_objcount_2", nullptr, 3, 3, 0, 0, 7, 0, 100, 157 },
    { "ui_horde_objmax_2", nullptr, 3, 3, 0, 0, 7, 0, 100, 158 },
    { "ui_horde_objcount_3", nullptr, 3, 3, 0, 0, 7, 0, 100, 159 },
    { "ui_horde_objmax_3", nullptr, 3, 3, 0, 0, 7, 0, 100, 160 },
    { "ui_horde_support_bar_highlight", nullptr, 3, 3, 0, 0, 7, 0, 100, 163 },
    { "ui_horde_round_drops", nullptr, 3, 3, 0, 0, 7, 0, 100, 165 },
    { "ui_horde_round_time", nullptr, 3, 2, 0, 0, 0, 0, 0, 166 },
    { "ui_horde_flip", nullptr, 3, 3, 0, 0, 5, 0, 25, 170 },
    { "horde_game_ended", nullptr, 3, 1, 0, 0, 1, 0, 0, 178 },
    { "horde_hardcore", nullptr, 3, 1, 0, 0, 1, 0, 0, 179 },
    { "horde_bonus_pack", nullptr, 0, 3, 0, 0, 14, 0, 9999, 180 },
    { "ui_horde_allow_classchange", nullptr, 3, 1, 1, 0, 1, 0, 0, 182 },
    { "ui_horde_zombie_hud", nullptr, 3, 3, 0, 0, 1, 0, 1, 183 },
    { "lighting_state", nullptr, 1, 3, 0, 0, 2, 0, 2, 205 },
    { "ui_twar_flag_count", nullptr, 1, 3, 0, 0, 3, 0, 7, 226 },
    { "ui_twar_ally_flag_count", nullptr, 1, 3, 1, -1, 4, -1, 8, 227 },
    { "ui_twar_capture_progress", nullptr, 1, 2, 0, 0, 0, 0, 0, 228 },
    { "ui_twar_capture_team", nullptr, 1, 3, 0, 0, 2, 0, 3, 229 },
    { "ui_twar_momentum_allies", nullptr, 1, 2, 0, 0, 0, 0, 0, 230 },
    { "ui_twar_momentum_axis", nullptr, 1, 2, 0, 0, 0, 0, 0, 231 },
    { "ui_twar_momentum_maxed_time", nullptr, 1, 2, 0, 0, 0, 0, 0, 232 },
    { "ui_twar_momentum_end_time_allies", nullptr, 1, 4, 0, 0, 0, 0, 0, 233 },
    { "ui_twar_momentum_end_time_axis", nullptr, 1, 4, 0, 0, 0, 0, 0, 234 },
    { "ui_twar_momentum_scale_allies", nullptr, 1, 3, 0, 1, 2, 1, 3, 235 },
    { "ui_twar_momentum_scale_axis", nullptr, 1, 3, 0, 1, 2, 1, 3, 236 },
    { "ui_twar_touching_allies", nullptr, 1, 3, 0, 0, 6, 0, 32, 237 },
    { "ui_twar_touching_axis", nullptr, 1, 3, 0, 0, 6, 0, 32, 238 },
    { "ui_twar_momentum_bar_visible", nullptr, 1, 3, 1, 0, 1, 0, 1, 239 },
    { "ui_mlg_game_mode_status_1", nullptr, 1, 3, 254, -255, 9, -255, 255, 244 },
    { "ui_mlg_game_mode_status_2", nullptr, 1, 3, 254, -255, 9, -255, 255, 245 },
    { "ui_mlg_game_mode_status_3", nullptr, 1, 3, 254, -255, 9, -255, 255, 246 },
    { "ui_uplink_num_balls", nullptr, 0, 3, 0, 1, 4, 1, 16, 259 },
    { "ui_uplink_ball_carrier1", nullptr, 1, 3, 1, -2, 8, -2, 200, 260 },
    { "ui_uplink_ball_carrier2", nullptr, 1, 3, 1, -2, 8, -2, 200, 261 },
    { "ui_uplink_ball_carrier3", nullptr, 1, 3, 1, -2, 8, -2, 200, 262 },
    { "ui_uplink_ball_carrier4", nullptr, 1, 3, 1, -2, 8, -2, 200, 263 },
    { "ui_uplink_ball_carrier5", nullptr, 1, 3, 1, -2, 8, -2, 200, 264 },
    { "ui_hardpoint_timer", nullptr, 1, 4, 0, 0, 0, 0, 0, 268 },
    { "ui_attacking_team", nullptr, 0, 3, 0, 0, 2, 0, 2, 272 },
    { "ui_cg_world_blur", nullptr, 3, 1, 0, 0, 1, 0, 0, 298 },
    { "ui_cg_world_blur_fade_out", nullptr, 3, 1, 0, 0, 1, 0, 0, 299 },
    { "ui_minimap_extend_grace_period", nullptr, 3, 1, 0, 0, 1, 0, 0, 302 },
    { "ui_killcam_end_milliseconds", nullptr, 5, 4, 0, 0, 0, 0, 0, 7 },
    { "ui_killcam_killedby_id", nullptr, 4, 3, 0, -1, 6, -1, 35, 8 },
    { "ui_killcam_killedby_killstreak", nullptr, 4, 3, 0, -1, 9, -1, 510, 9 },
    { "ui_killcam_killedby_weapon", nullptr, 4, 3, 0, -1, 12, -1, 4094, 10 },
    { "ui_killcam_killedby_attachment1", nullptr, 4, 3, 0, -1, 9, -1, 510, 11 },
    { "ui_killcam_killedby_attachment2", nullptr, 4, 3, 0, -1, 9, -1, 510, 12 },
    { "ui_killcam_killedby_attachment3", nullptr, 4, 3, 0, -1, 9, -1, 510, 13 },
    { "ui_killcam_killedby_attachment4", nullptr, 4, 3, 0, -1, 9, -1, 510, 14 },
    { "ui_killcam_text", "none", 4, 5, 82, 0, 8, 0, 133, 15 },
    { "ui_killcam_copycat", nullptr, 5, 1, 0, 0, 1, 0, 0, 16 },
    { "ui_killcam_type", nullptr, 4, 3, 0, 0, 1, 0, 1, 17 },
    { "ui_killcam_time_until_spawn", nullptr, 5, 2, 0, 0, 0, 0, 0, 18 },
    { "cam_scene_name", "unknown", 7, 5, 128, 0, 8, 0, 133, 19 },
    { "cam_scene_lead", nullptr, 4, 3, 0, -1, 11, -1, 2046, 20 },
    { "cam_scene_support", nullptr, 4, 3, 0, -1, 11, -1, 2046, 21 },
    { "cam_scene_lead_alt", nullptr, 4, 3, 0, -1, 11, -1, 2046, 22 },
    { "cam_scene_support_alt", nullptr, 4, 3, 0, -1, 11, -1, 2046, 23 },
    { "ui_splash_idx", nullptr, 7, 3, 0, -1, 11, -1, 2046, 24 },
    { "ui_splash_optional_number", nullptr, 4, 3, 0, 0, 16, 0, 65535, 25 },
    { "ui_splash_killstreak_idx", nullptr, 7, 3, 0, -1, 11, -1, 2046, 26 },
    { "ui_splash_killstreak_mod_1", nullptr, 4, 3, 0, -1, 11, -1, 2046, 27 },
    { "ui_splash_killstreak_mod_2", nullptr, 4, 3, 0, -1, 11, -1, 2046, 28 },
    { "ui_splash_killstreak_mod_3", nullptr, 4, 3, 0, -1, 11, -1, 2046, 29 },
    { "ui_splash_killstreak_clientnum", nullptr, 4, 3, 0, -1, 5, -1, 17, 30 },
    { "ui_splash_killstreak_optional_number", nullptr, 4, 3, 0, 0, 16, 0, 65535, 31 },
    { "ui_splash_playercard_idx", nullptr, 7, 3, 0, -1, 11, -1, 2046, 32 },
    { "ui_splash_playercard_clientnum", nullptr, 4, 3, 0, -1, 5, -1, 17, 33 },
    { "ui_splash_playercard_optional_number", nullptr, 4, 3, 0, 0, 16, 0, 65535, 34 },
    { "ui_securing", nullptr, 5, 3, 0, 0, 4, 0, 11, 38 },
    { "ui_securing_progress", nullptr, 4, 2, 0, 0, 0, 0, 0, 39 },
    { "ui_light_armor", nullptr, 5, 1, 0, 0, 1, 0, 0, 40 },
    { "ui_session_state", "none", 5, 5, 82, 0, 8, 0, 133, 41 },
    { "ks_count_updated", nullptr, 7, 1, 0, 0, 1, 0, 0, 52 },
    { "ks_selectedIndex", nullptr, 5, 3, 1, -1, 7, -1, 111, 53 },
    { "ui_killstreak_remote", nullptr, 5, 1, 0, 0, 1, 0, 0, 60 },
    { "ui_border_warning_toggle", nullptr, 5, 3, 0, 0, 1, 0, 1, 81 },
    { "ui_hud_shake", nullptr, 7, 1, 0, 0, 1, 0, 0, 94 },
    { "ui_hud_emp_artifact", nullptr, 5, 1, 0, 0, 1, 0, 0, 96 },
    { "ui_options_menu", nullptr, 7, 3, 1, -1, 3, -1, 3, 97 },
    { "ui_loadout_selected", nullptr, 5, 3, 0, -1, 8, -1, 211, 98 },
    { "ui_team_selected", nullptr, 5, 3, 0, -1, 3, -1, 3, 99 },
    { "ui_spectator_selected", nullptr, 5, 3, 0, -1, 2, -1, 1, 100 },
    { "ui_em1_heat", nullptr, 5, 2, 0, 0, 0, 0, 0, 110 },
    { "ui_exo_cooldown_in_use", nullptr, 5, 1, 0, 0, 1, 0, 0, 111 },
    { "ui_exo_cooldown_time", nullptr, 5, 3, 0, 0, 16, 0, 65535, 112 },
    { "ui_round_end", nullptr, 5, 3, 0, 0, 3, 0, 5, 113 },
    { "ui_round_end_title", nullptr, 4, 3, 0, 0, 5, 0, 20, 114 },
    { "ui_round_end_reason", nullptr, 4, 3, 0, 0, 5, 0, 25, 115 },
    { "ui_round_end_friendly_score", nullptr, 4, 3, 0, 0, 14, 0, 9999, 116 },
    { "ui_round_end_enemy_score", nullptr, 4, 3, 0, 0, 14, 0, 9999, 117 },
    { "ui_round_end_match_bonus", nullptr, 4, 3, 0, 0, 14, 0, 9999, 118 },
    { "ui_rankup_splash_idx", nullptr, 7, 3, 0, -1, 11, -1, 2046, 119 },
    { "ui_rank_splash_rank", nullptr, 4, 3, 0, 0, 16, 0, 65535, 120 },
    { "ui_rank_splash_prestige", nullptr, 4, 3, 0, 0, 16, 0, 65535, 121 },
    { "ui_challenge_splash_idx", nullptr, 7, 3, 0, -1, 11, -1, 2046, 122 },
    { "ui_challenge_splash_tier", nullptr, 4, 3, 0, 0, 16, 0, 65535, 123 },
    { "ui_challenge_splash_optional_number", nullptr, 4, 3, 0, 0, 16, 0, 65535, 124 },
    { "ui_map_location_selector", nullptr, 5, 3, 0, 0, 1, 0, 1, 125 },
    { "ui_map_location_blocked", nullptr, 5, 3, 0, 0, 1, 0, 1, 126 },
    { "ui_map_location_num_planes", nullptr, 4, 3, 0, 0, 2, 0, 2, 127 },
    { "ui_map_location_height", nullptr, 4, 2, 0, 0, 0, 0, 0, 128 },
    { "ui_map_location_use_carepackages", nullptr, 4, 1, 0, 0, 1, 0, 0, 129 },
    { "ui_tri_drone_count", nullptr, 5, 3, 0, 0, 14, 0, 9999, 130 },
    { "ui_horde_update_perk", nullptr, 7, 3, 0, 0, 11, 0, 2020, 139 },
    { "ui_horde_award_points", nullptr, 7, 3, 0, 0, 14, 0, 9999, 143 },
    { "ui_horde_show_armory", nullptr, 7, 3, 0, 0, 1, 0, 1, 144 },
    { "ui_horde_loot_unlocked", nullptr, 7, 1, 0, 0, 1, 0, 0, 145 },
    { "ui_horde_count_type", "none", 7, 5, 82, 0, 8, 0, 133, 146 },
    { "ui_horde_count", nullptr, 7, 3, 0, 0, 7, 0, 100, 147 },
    { "ui_horde_player_points", nullptr, 7, 3, 0, 0, 10, 0, 1000, 148 },
    { "ui_horde_show_rewards", nullptr, 7, 3, 0, 0, 4, 0, 10, 149 },
    { "ui_horde_armory_type", "none", 7, 5, 82, 0, 8, 0, 133, 151 },
    { "ui_horde_show_readyup", nullptr, 7, 3, 0, 0, 2, 0, 2, 152 },
    { "ui_horde_armory_purchase", nullptr, 7, 3, 0, 0, 14, 0, 10000, 161 },
    { "ui_horde_armory_purchase_fail", nullptr, 7, 3, 0, 0, 4, 0, 10, 162 },
    { "ui_horde_drone_heal", nullptr, 7, 3, 0, 0, 2, 0, 2, 164 },
    { "ui_horde_round_kills", nullptr, 7, 3, 0, 0, 6, 0, 50, 167 },
    { "ui_horde_round_headshots", nullptr, 7, 3, 0, 0, 8, 0, 200, 168 },
    { "ui_horde_round_points", nullptr, 7, 3, 0, 0, 5, 0, 25, 169 },
    { "horde_hide_drone_hud", nullptr, 7, 3, 0, 0, 1, 0, 1, 171 },
    { "horde_weapon_proficiency", nullptr, 7, 3, 0, 0, 5, 0, 25, 172 },
    { "horde_regen", nullptr, 7, 3, 1, 0, 5, 0, 25, 173 },
    { "horde_armor", nullptr, 7, 3, 0, 0, 5, 0, 25, 174 },
    { "horde_has_weaponsfree", nullptr, 7, 3, 0, 0, 1, 0, 1, 175 },
    { "horde_exo_battery", nullptr, 7, 3, 0, 0, 5, 0, 25, 176 },
    { "horde_first_spawn", nullptr, 7, 1, 1, 0, 1, 0, 0, 177 },
    { "ui_horde_player_class", "none", 7, 5, 82, 0, 8, 0, 133, 181 },
    { "ui_horde_laststand", nullptr, 7, 3, 0, 0, 2, 0, 2, 184 },
    { "ui_horde_secondary_index", nullptr, 7, 3, 1, -1, 14, -1, 10000, 185 },
    { "ui_cranked_bomb_timer_end_milliseconds", nullptr, 7, 4, 0, 0, 0, 0, 0, 186 },
    { "ui_cranked_bomb_timer_final_seconds", nullptr, 7, 3, 0, 0, 1, 0, 1, 187 },
    { "ui_cranked_bomb_timer_text", "none", 7, 5, 82, 0, 8, 0, 133, 188 },
    { "exo_ability_nrg_req1", nullptr, 5, 2, 0, 0, 0, 0, 0, 196 },
    { "exo_ability_nrg_total1", nullptr, 5, 2, 0, 0, 0, 0, 0, 197 },
    { "ui_hide_hints_hud", nullptr, 5, 1, 0, 0, 1, 0, 0, 198 },
    { "ui_hide_hud", nullptr, 5, 1, 0, 0, 1, 0, 0, 199 },
    { "ui_exo_battery_iconA", "none", 5, 5, 82, 0, 8, 0, 133, 202 },
    { "ui_exo_battery_iconB", "none", 5, 5, 82, 0, 8, 0, 133, 203 },
    { "allow_write_leaderboards", nullptr, 5, 1, 1, 0, 1, 0, 0, 206 },
    { "ui_use_bar_text", nullptr, 5, 3, 0, 0, 7, 0, 64, 211 },
    { "ui_use_bar_start_time", nullptr, 4, 4, 0, 0, 0, 0, 0, 212 },
    { "ui_use_bar_end_time", nullptr, 5, 4, 0, 0, 0, 0, 0, 213 },
    { "ui_reinforcement_timer_type", nullptr, 5, 3, 0, 0, 2, 0, 3, 220 },
    { "ui_reinforcement_timer", nullptr, 5, 2, 0, 0, 0, 0, 0, 221 },
    { "ui_reinforcement_active_perk_1", nullptr, 5, 3, 0, -1, 11, -1, 2046, 222 },
    { "ui_reinforcement_active_perk_2", nullptr, 5, 3, 0, -1, 11, -1, 2046, 223 },
    { "ui_use_mlg_hud", nullptr, 7, 1, 0, 0, 1, 0, 0, 243 },
    { "ui_vlobby_round_state", nullptr, 5, 3, 0, 0, 2, 0, 3, 247 },
    { "ui_vlobby_round_timer", nullptr, 5, 2, 0, 0, 0, 0, 0, 248 },
    { "ui_vlobby_round_damage", nullptr, 5, 3, 0, 0, 10, 0, 999, 249 },
    { "ui_vlobby_round_hits", nullptr, 5, 3, 0, 0, 14, 0, 9999, 250 },
    { "ui_vlobby_round_distance", nullptr, 5, 3, 0, 0, 7, 0, 100, 251 },
    { "ui_vlobby_round_fired", nullptr, 5, 3, 0, 0, 14, 0, 9999, 252 },
    { "ui_vlobby_round_accuracy", nullptr, 5, 3, 0, 0, 10, 0, 999, 253 },
    { "ui_ctf_friendly_status", nullptr, 4, 3, 0, 0, 2, 0, 2, 254 },
    { "ui_ctf_friendly_carrier_clientnum", nullptr, 4, 3, 0, -1, 5, -1, 17, 255 },
    { "ui_ctf_enemy_status", nullptr, 4, 3, 0, 0, 2, 0, 2, 256 },
    { "ui_ctf_enemy_carrier_clientnum", nullptr, 4, 3, 0, -1, 5, -1, 17, 257 },
    { "ui_ctf_status_changed", nullptr, 6, 1, 0, 0, 1, 0, 0, 258 },
    { "ui_uplink_can_pass", nullptr, 5, 1, 0, 0, 1, 0, 0, 265 },
    { "ui_light_armor_percent", nullptr, 5, 2, 0, 0, 0, 0, 0, 266 },
    { "ui_hardpoint", nullptr, 5, 3, 0, 0, 2, 0, 2, 267 },
    { "ui_energy_ammo", nullptr, 5, 2, 1065353216, 0, 0, 0, 0, 269 },
    { "ui_invalid_orbital_care_package", nullptr, 6, 1, 0, 0, 1, 0, 0, 270 },
    { "ui_round_end_stopwatch", nullptr, 4, 3, 0, 0, 12, 0, 4000, 271 },
    { "ui_dodge_meter_toggle", nullptr, 7, 1, 1, 0, 1, 0, 0, 273 },
    { "ui_mlg_loadout_primary_weapon", nullptr, 6, 3, 0, -1, 13, -1, 4096, 274 },
    { "ui_mlg_loadout_primary_attachment_0", nullptr, 4, 3, 0, -1, 9, -1, 255, 275 },
    { "ui_mlg_loadout_primary_attachment_1", nullptr, 4, 3, 0, -1, 9, -1, 255, 276 },
    { "ui_mlg_loadout_primary_attachment_2", nullptr, 4, 3, 0, -1, 9, -1, 255, 277 },
    { "ui_mlg_loadout_secondary_weapon", nullptr, 4, 3, 0, -1, 13, -1, 4096, 278 },
    { "ui_mlg_loadout_secondary_attachment_0", nullptr, 4, 3, 0, -1, 9, -1, 255, 279 },
    { "ui_mlg_loadout_secondary_attachment_1", nullptr, 4, 3, 0, -1, 9, -1, 255, 280 },
    { "ui_mlg_loadout_perk_0", nullptr, 4, 3, 0, -1, 9, -1, 255, 281 },
    { "ui_mlg_loadout_perk_1", nullptr, 4, 3, 0, -1, 9, -1, 255, 282 },
    { "ui_mlg_loadout_perk_2", nullptr, 4, 3, 0, -1, 9, -1, 255, 283 },
    { "ui_mlg_loadout_perk_3", nullptr, 4, 3, 0, -1, 9, -1, 255, 284 },
    { "ui_mlg_loadout_perk_4", nullptr, 4, 3, 0, -1, 9, -1, 255, 285 },
    { "ui_mlg_loadout_perk_5", nullptr, 4, 3, 0, -1, 9, -1, 255, 286 },
    { "ui_mlg_loadout_equipment_0", nullptr, 4, 3, 0, -1, 9, -1, 255, 287 },
    { "ui_mlg_loadout_equipment_1", nullptr, 4, 3, 0, -1, 9, -1, 255, 288 },
    { "ui_mlg_loadout_equipment_2", nullptr, 4, 3, 0, -1, 9, -1, 255, 289 },
    { "ui_mlg_loadout_streak_0", nullptr, 4, 3, 0, -1, 9, -1, 255, 290 },
    { "ui_mlg_loadout_streak_1", nullptr, 4, 3, 0, -1, 9, -1, 255, 291 },
    { "ui_mlg_loadout_streak_2", nullptr, 4, 3, 0, -1, 9, -1, 255, 292 },
    { "ui_mlg_loadout_streak_3", nullptr, 4, 3, 0, -1, 9, -1, 255, 293 },
    { "ui_damage_flash", nullptr, 7, 1, 0, 0, 1, 0, 0, 294 },
    { "ui_invalid_goliath", nullptr, 6, 1, 0, 0, 1, 0, 0, 295 },
    { "ui_disable_team_change", nullptr, 4, 1, 0, 0, 1, 0, 0, 297 },
    { "ui_splash_killstreak_slot_idx", nullptr, 4, 3, 0, -1, 3, -1, 4, 303 },
    { "ui_invalid_grapple", nullptr, 5, 3, 0, 0, 2, 0, 2, 351 },
    { "damage_feedback", "standard", 15, 5, 119, 0, 8, 0, 133, 3 },
    { "ui_carrying_bomb", nullptr, 13, 1, 0, 0, 1, 0, 0, 35 },
    { "ui_capture_icon", nullptr, 13, 3, 0, 0, 3, 0, 4, 36 },
    { "ui_capture_progress", nullptr, 12, 2, 0, 0, 0, 0, 0, 37 },
    { "ks_used", nullptr, 15, 1, 0, 0, 1, 0, 0, 42 },
    { "ks_acquired", nullptr, 15, 1, 0, 0, 1, 0, 0, 43 },
    { "ks_count1", nullptr, 13, 2, 0, 0, 0, 0, 0, 44 },
    { "ks_points1", nullptr, 13, 3, 0, 0, 16, 0, 65535, 45 },
    { "ks_count2", nullptr, 13, 2, 0, 0, 0, 0, 0, 46 },
    { "ks_points2", nullptr, 13, 3, 0, 0, 16, 0, 65535, 47 },
    { "ks_count3", nullptr, 13, 2, 0, 0, 0, 0, 0, 48 },
    { "ks_points3", nullptr, 13, 3, 0, 0, 16, 0, 65535, 49 },
    { "ks_count4", nullptr, 13, 2, 0, 0, 0, 0, 0, 50 },
    { "ks_points4", nullptr, 13, 3, 0, 0, 16, 0, 65535, 51 },
    { "ks_hasStreak", nullptr, 15, 3, 0, 0, 32, 0, 4294967295, 54 },
    { "ks_icon0", nullptr, 15, 3, 0, 0, 7, 0, 111, 55 },
    { "ks_icon1", nullptr, 15, 3, 0, 0, 7, 0, 111, 56 },
    { "ks_icon2", nullptr, 15, 3, 0, 0, 7, 0, 111, 57 },
    { "ks_icon3", nullptr, 15, 3, 0, 0, 7, 0, 111, 58 },
    { "ks_icon4", nullptr, 15, 3, 0, 0, 7, 0, 111, 59 },
    { "ui_killstreak_optic", nullptr, 13, 1, 0, 0, 1, 0, 0, 61 },
    { "ui_warbird_toggle", nullptr, 13, 3, 0, 0, 2, 0, 2, 62 },
    { "ui_warbird_countdown", nullptr, 13, 2, 0, 0, 0, 0, 0, 63 },
    { "ui_warbird_cloaktime", nullptr, 13, 2, 0, 0, 0, 0, 0, 64 },
    { "ui_warbird_cloak", nullptr, 13, 1, 0, 0, 1, 0, 0, 65 },
    { "ui_warbird_fire", nullptr, 13, 3, 0, 0, 2, 0, 2, 66 },
    { "ui_warbird_cloaktext", nullptr, 13, 3, 0, 0, 2, 0, 3, 67 },
    { "ui_warbird_missile", nullptr, 13, 3, 0, -1, 3, -1, 3, 68 },
    { "ui_warbird_heat", nullptr, 13, 2, 0, 0, 0, 0, 0, 69 },
    { "ui_warbird_weapon", nullptr, 13, 3, 0, 0, 2, 0, 3, 70 },
    { "ui_warbird_cloakdur", nullptr, 13, 2, 0, 0, 0, 0, 0, 71 },
    { "ui_warbird_flares", nullptr, 13, 3, 0, 0, 2, 0, 3, 72 },
    { "ui_coop_primary_num", nullptr, 13, 3, 0, 0, 5, 0, 17, 73 },
    { "ui_drone_cloak", nullptr, 13, 3, 0, 0, 2, 0, 3, 74 },
    { "ui_drone_cloak_time", nullptr, 13, 2, 0, 0, 0, 0, 0, 75 },
    { "ui_drone_cloak_cooldown", nullptr, 13, 2, 0, 0, 0, 0, 0, 76 },
    { "ui_assaultdrone_toggle", nullptr, 13, 1, 0, 0, 1, 0, 0, 77 },
    { "ui_assaultdrone_rockets", nullptr, 13, 3, 0, 0, 3, 0, 4, 78 },
    { "ui_assaultdrone_weapon", nullptr, 13, 3, 0, 0, 3, 0, 4, 79 },
    { "ui_assaultdrone_countdown", nullptr, 13, 2, 0, 0, 0, 0, 0, 80 },
    { "ui_damturret_toggle", nullptr, 13, 1, 0, 0, 1, 0, 0, 82 },
    { "ui_damturret_countdown", nullptr, 13, 2, 0, 0, 0, 0, 0, 83 },
    { "ui_ascend_countdown", nullptr, 13, 2, 0, 0, 0, 0, 0, 84 },
    { "ui_recondrone_countdown", nullptr, 13, 2, 0, 0, 0, 0, 0, 85 },
    { "ui_recondrone_toggle", nullptr, 13, 1, 0, 0, 1, 0, 0, 86 },
    { "ui_recondrone_paint", nullptr, 13, 3, 0, 0, 2, 0, 2, 87 },
    { "ui_recondrone_emp", nullptr, 13, 3, 0, 0, 2, 0, 2, 88 },
    { "ui_osp_toggle", nullptr, 13, 3, 0, 0, 2, 0, 2, 89 },
    { "ui_osp_reload_bitfield", nullptr, 13, 3, 0, 0, 3, 0, 7, 90 },
    { "ui_osp_rockets", nullptr, 13, 3, 0, 0, 7, 0, 100, 91 },
    { "ui_osp_weapon", nullptr, 13, 3, 0, 0, 3, 0, 4, 92 },
    { "ui_osp_avail_weapons", nullptr, 13, 3, 0, 0, 3, 0, 7, 93 },
    { "ui_hud_static", nullptr, 15, 3, 0, 0, 2, 0, 3, 95 },
    { "ui_predator_missile", nullptr, 13, 3, 0, 0, 2, 0, 2, 104 },
    { "ui_predator_missile_type", nullptr, 15, 3, 0, 0, 3, 0, 4, 105 },
    { "ui_predator_missile_count", nullptr, 15, 3, 0, 0, 14, 0, 9999, 106 },
    { "ui_predator_missile_text", nullptr, 13, 3, 0, 0, 3, 0, 6, 107 },
    { "blur_target", nullptr, 13, 2, 0, 0, 0, 0, 0, 108 },
    { "blur_duration_ms", nullptr, 12, 3, 0, 0, 13, 0, 5000, 109 },
    { "ui_sentry_toggle", nullptr, 13, 1, 0, 0, 1, 0, 0, 131 },
    { "ui_sentry_ammo_type", nullptr, 13, 3, 0, 0, 2, 0, 3, 132 },
    { "ui_sentry_lifespan", nullptr, 13, 2, 0, 0, 0, 0, 0, 133 },
    { "ui_orbital_laser", nullptr, 13, 1, 0, 0, 1, 0, 0, 134 },
    { "ui_orbital_laser_mode", nullptr, 13, 3, 0, 0, 2, 0, 2, 135 },
    { "ui_orbital_laser_bursts", nullptr, 13, 3, 0, 0, 2, 0, 3, 136 },
    { "ui_orbital_laser_charge", nullptr, 13, 2, 0, 0, 0, 0, 0, 137 },
    { "ui_orbital_laser_fire", nullptr, 13, 2, 0, 0, 0, 0, 0, 138 },
    { "ui_detroit_tram_turret", nullptr, 13, 1, 0, 0, 1, 0, 0, 189 },
    { "ui_exo_battery_toggle0", nullptr, 13, 1, 0, 0, 1, 0, 0, 190 },
    { "ui_exo_battery_level0", nullptr, 13, 2, 0, 0, 0, 0, 0, 191 },
    { "exo_ability_nrg_req0", nullptr, 13, 2, 0, 0, 0, 0, 0, 192 },
    { "exo_ability_nrg_total0", nullptr, 13, 2, 0, 0, 0, 0, 0, 193 },
    { "ui_exo_battery_toggle1", nullptr, 13, 1, 0, 0, 1, 0, 0, 194 },
    { "ui_exo_battery_level1", nullptr, 13, 2, 0, 0, 0, 0, 0, 195 },
    { "ui_points_popup", nullptr, 15, 3, 99998, -99999, 18, -99999, 99999, 200 },
    { "ui_points_popup_event", nullptr, 15, 3, 0, -1, 9, -1, 256, 201 },
    { "ui_detroit_tram_countdown", nullptr, 13, 2, 0, 0, 0, 0, 0, 204 },
    { "ui_exo_reboot_end_time", nullptr, 13, 4, 0, 0, 0, 0, 0, 207 },
    { "ui_exo_reboot_text", nullptr, 13, 3, 0, 0, 7, 0, 64, 208 },
    { "ui_exo_reboot_type", nullptr, 13, 3, 0, 0, 2, 0, 2, 209 },
    { "ui_uav_scrambler_on", nullptr, 13, 1, 0, 0, 1, 0, 0, 210 },
    { "ui_exo_suit_enabled", nullptr, 13, 1, 0, 0, 1, 0, 0, 214 },
    { "ui_exo_suit_health", nullptr, 13, 2, 0, 0, 0, 0, 0, 215 },
    { "ui_exo_suit_modules_on", nullptr, 13, 3, 0, 0, 9, 0, 256, 216 },
    { "ui_exo_suit_rockets_cd", nullptr, 12, 2, 1065353216, 0, 0, 0, 0, 217 },
    { "ui_exo_suit_punch_cd", nullptr, 12, 2, 1065353216, 0, 0, 0, 0, 218 },
    { "ui_exo_suit_recon_cd", nullptr, 13, 2, 1065353216, 0, 0, 0, 0, 219 },
    { "ui_playermech_swarmrecharge", nullptr, 13, 2, 0, 0, 0, 0, 0, 224 },
    { "ui_playermech_rocketrecharge", nullptr, 13, 2, 0, 0, 0, 0, 0, 225 },
    { "ui_streak_overlay_state", nullptr, 13, 3, 0, 0, 3, 0, 7, 240 },
    { "ui_solar_beam", nullptr, 13, 1, 0, 0, 1, 0, 0, 241 },
    { "ui_solar_beam_timer", nullptr, 13, 2, 0, 0, 0, 0, 0, 242 },
    { "fov_scale", nullptr, 12, 2, 1065353216, 0, 0, 0, 0, 296 },
    { "ui_killstreak_blackout", nullptr, 13, 1, 0, 0, 1, 0, 0, 300 },
    { "ui_killstreak_blackout_fade_end", nullptr, 12, 4, 0, 0, 0, 0, 0, 301 },
};

static constexpr int PC_OMNVAR_COUNT = (int)(sizeof(PC_OMNVARS) / sizeof(PC_OMNVARS[0]));

static const int32_t PC_ZOMBIES_COUNTS[OMNVAR_COUNTS] = { 95, 7, 228, 8, 151, 323 };
static constexpr int32_t PC_ZOMBIES_GAME_COUNT = 77;

static const pc_omnvar_t PC_ZOMBIES_OMNVARS[] = {
    { "ui_current_round", nullptr, 1, 3, 0, 1, 14, 1, 9999, 0 },
    { "ui_game_duration", nullptr, 1, 4, 0, 0, 0, 0, 0, 1 },
    { "ui_game_victor", nullptr, 0, 3, 0, 0, 2, 0, 2, 2 },
    { "ui_bomb_timer", nullptr, 1, 3, 0, 0, 3, 0, 4, 4 },
    { "ui_bomb_timer_endtime", nullptr, 0, 4, 0, 0, 0, 0, 0, 5 },
    { "ui_nuke_end_milliseconds", nullptr, 0, 4, 0, 0, 0, 0, 0, 6 },
    { "ui_match_countdown", nullptr, 1, 3, 0, 0, 7, 0, 80, 101 },
    { "ui_match_countdown_title", nullptr, 1, 3, 0, 0, 8, 0, 128, 102 },
    { "ui_match_countdown_toggle", nullptr, 1, 1, 0, 0, 1, 0, 0, 103 },
    { "ui_horde_support_drop_progress", nullptr, 3, 3, 0, 0, 7, 0, 100, 140 },
    { "ui_horde_round_number", nullptr, 3, 3, 0, 0, 14, 0, 9999, 141 },
    { "ui_horde_round_number_unlock", nullptr, 3, 3, 0, 0, 14, 0, 9999, 142 },
    { "ui_horde_enemies_left", nullptr, 3, 3, 0, 0, 7, 0, 100, 150 },
    { "ui_horde_show_objstatus", nullptr, 3, 3, 0, 0, 1, 0, 1, 153 },
    { "ui_horde_show_roundstats", nullptr, 3, 3, 0, 0, 1, 0, 1, 154 },
    { "ui_horde_objcount_1", nullptr, 3, 3, 0, 0, 7, 0, 100, 155 },
    { "ui_horde_objmax_1", nullptr, 3, 3, 0, 0, 7, 0, 100, 156 },
    { "ui_horde_objcount_2", nullptr, 3, 3, 0, 0, 7, 0, 100, 157 },
    { "ui_horde_objmax_2", nullptr, 3, 3, 0, 0, 7, 0, 100, 158 },
    { "ui_horde_objcount_3", nullptr, 3, 3, 0, 0, 7, 0, 100, 159 },
    { "ui_horde_objmax_3", nullptr, 3, 3, 0, 0, 7, 0, 100, 160 },
    { "ui_horde_support_bar_highlight", nullptr, 3, 3, 0, 0, 7, 0, 100, 163 },
    { "ui_horde_round_drops", nullptr, 3, 3, 0, 0, 7, 0, 100, 165 },
    { "ui_horde_round_time", nullptr, 3, 2, 0, 0, 0, 0, 0, 166 },
    { "ui_horde_flip", nullptr, 3, 3, 0, 0, 5, 0, 25, 170 },
    { "horde_game_ended", nullptr, 3, 1, 0, 0, 1, 0, 0, 178 },
    { "horde_hardcore", nullptr, 3, 1, 0, 0, 1, 0, 0, 179 },
    { "horde_bonus_pack", nullptr, 0, 3, 0, 0, 14, 0, 9999, 180 },
    { "ui_horde_allow_classchange", nullptr, 3, 1, 1, 0, 1, 0, 0, 182 },
    { "ui_horde_zombie_hud", nullptr, 3, 3, 0, 0, 1, 0, 1, 183 },
    { "lighting_state", nullptr, 1, 3, 0, 0, 2, 0, 2, 205 },
    { "ui_mlg_game_mode_status_1", nullptr, 1, 3, 254, -255, 9, -255, 255, 244 },
    { "ui_mlg_game_mode_status_2", nullptr, 1, 3, 254, -255, 9, -255, 255, 245 },
    { "ui_mlg_game_mode_status_3", nullptr, 1, 3, 254, -255, 9, -255, 255, 246 },
    { "ui_hardpoint_timer", nullptr, 1, 4, 0, 0, 0, 0, 0, 268 },
    { "ui_attacking_team", nullptr, 0, 3, 0, 0, 2, 0, 2, 272 },
    { "ui_cg_world_blur", nullptr, 3, 1, 0, 0, 1, 0, 0, 298 },
    { "ui_cg_world_blur_fade_out", nullptr, 3, 1, 0, 0, 1, 0, 0, 299 },
    { "ui_minimap_extend_grace_period", nullptr, 3, 1, 0, 0, 1, 0, 0, 302 },
    { "ui_zm_character_0", nullptr, 1, 3, 0, -1, 5, -1, 17, 312 },
    { "ui_zm_character_1", nullptr, 1, 3, 0, -1, 5, -1, 17, 313 },
    { "ui_zm_character_2", nullptr, 1, 3, 0, -1, 5, -1, 17, 314 },
    { "ui_zm_character_3", nullptr, 1, 3, 0, -1, 5, -1, 17, 315 },
    { "ui_zm_instakill", nullptr, 1, 4, 0, 0, 0, 0, 0, 316 },
    { "ui_zm_doublepoints", nullptr, 1, 4, 0, 0, 0, 0, 0, 317 },
    { "ui_zm_firesale", nullptr, 1, 4, 0, 0, 0, 0, 0, 318 },
    { "ui_zm_alltraps", nullptr, 1, 4, 0, 0, 0, 0, 0, 319 },
    { "ui_zm_overcharge", nullptr, 1, 4, 0, 0, 0, 0, 0, 321 },
    { "ui_zm_infinite_ammo", nullptr, 1, 4, 0, 0, 0, 0, 0, 322 },
    { "ui_zm_powerdown", nullptr, 1, 4, 0, 0, 0, 0, 0, 323 },
    { "ui_zm_bomb", nullptr, 1, 4, 0, 0, 0, 0, 0, 324 },
    { "ui_zm_round_countdown", nullptr, 3, 3, 0, 0, 5, 0, 31, 325 },
    { "ui_zm_round_type", nullptr, 3, 3, 0, 0, 5, 0, 31, 326 },
    { "ui_zm_round_start", nullptr, 1, 4, 0, 0, 0, 0, 0, 327 },
    { "ui_zm_ee_player_index", nullptr, 1, 3, 0, -1, 5, -1, 17, 329 },
    { "ui_zm_ee_int2", nullptr, 1, 4, 0, 0, 0, 0, 0, 331 },
    { "ui_zm_ee_bool", nullptr, 1, 1, 0, 0, 1, 0, 0, 332 },
    { "ui_zm_character_0_alive", nullptr, 1, 1, 0, 0, 1, 0, 0, 334 },
    { "ui_zm_character_1_alive", nullptr, 1, 1, 0, 0, 1, 0, 0, 335 },
    { "ui_zm_character_2_alive", nullptr, 1, 1, 0, 0, 1, 0, 0, 336 },
    { "ui_zm_character_3_alive", nullptr, 1, 1, 0, 0, 1, 0, 0, 337 },
    { "ui_zm_character_0_infected_endtime", nullptr, 1, 4, 0, 0, 0, 0, 0, 338 },
    { "ui_zm_character_1_infected_endtime", nullptr, 1, 4, 0, 0, 0, 0, 0, 339 },
    { "ui_zm_character_2_infected_endtime", nullptr, 1, 4, 0, 0, 0, 0, 0, 340 },
    { "ui_zm_character_3_infected_endtime", nullptr, 1, 4, 0, 0, 0, 0, 0, 341 },
    { "ui_zm_character_0_bleedout_endtime", nullptr, 1, 4, 0, 0, 0, 0, 0, 342 },
    { "ui_zm_character_1_bleedout_endtime", nullptr, 1, 4, 0, 0, 0, 0, 0, 343 },
    { "ui_zm_character_2_bleedout_endtime", nullptr, 1, 4, 0, 0, 0, 0, 0, 344 },
    { "ui_zm_character_3_bleedout_endtime", nullptr, 1, 4, 0, 0, 0, 0, 0, 345 },
    { "ui_zm_zone_timer_1", nullptr, 0, 4, 0, 0, 0, 0, 0, 352 },
    { "ui_zm_zone_timer_2", nullptr, 0, 4, 0, 0, 0, 0, 0, 353 },
    { "ui_zm_zone_timer_3", nullptr, 0, 4, 0, 0, 0, 0, 0, 354 },
    { "ui_zm_zone_identifier", nullptr, 1, 3, 0, 0, 20, 0, 999999, 355 },
    { "ui_zm_hard_mode", nullptr, 1, 1, 0, 0, 1, 0, 0, 357 },
    { "ui_zm_fight_shield", nullptr, 1, 1, 0, 0, 1, 0, 0, 358 },
    { "ui_zm_fight_health_max", nullptr, 1, 3, 0, 0, 20, 0, 999999, 359 },
    { "ui_zm_fight_health_current", nullptr, 1, 3, 0, 0, 20, 0, 999999, 360 },
    { "ui_killcam_end_milliseconds", nullptr, 5, 4, 0, 0, 0, 0, 0, 7 },
    { "ui_killcam_killedby_id", nullptr, 4, 3, 0, -1, 6, -1, 35, 8 },
    { "ui_killcam_killedby_killstreak", nullptr, 4, 3, 0, -1, 9, -1, 510, 9 },
    { "ui_killcam_killedby_weapon", nullptr, 4, 3, 0, -1, 12, -1, 4094, 10 },
    { "ui_killcam_killedby_attachment1", nullptr, 4, 3, 0, -1, 9, -1, 510, 11 },
    { "ui_killcam_killedby_attachment2", nullptr, 4, 3, 0, -1, 9, -1, 510, 12 },
    { "ui_killcam_killedby_attachment3", nullptr, 4, 3, 0, -1, 9, -1, 510, 13 },
    { "ui_killcam_killedby_attachment4", nullptr, 4, 3, 0, -1, 9, -1, 510, 14 },
    { "ui_killcam_text", "none", 4, 5, 82, 0, 8, 0, 133, 15 },
    { "ui_killcam_copycat", nullptr, 5, 1, 0, 0, 1, 0, 0, 16 },
    { "ui_killcam_type", nullptr, 4, 3, 0, 0, 1, 0, 1, 17 },
    { "ui_killcam_time_until_spawn", nullptr, 5, 2, 0, 0, 0, 0, 0, 18 },
    { "cam_scene_name", "unknown", 7, 5, 128, 0, 8, 0, 133, 19 },
    { "cam_scene_lead", nullptr, 4, 3, 0, -1, 11, -1, 2046, 20 },
    { "cam_scene_support", nullptr, 4, 3, 0, -1, 11, -1, 2046, 21 },
    { "cam_scene_lead_alt", nullptr, 4, 3, 0, -1, 11, -1, 2046, 22 },
    { "cam_scene_support_alt", nullptr, 4, 3, 0, -1, 11, -1, 2046, 23 },
    { "ui_splash_idx", nullptr, 7, 3, 0, -1, 11, -1, 2046, 24 },
    { "ui_splash_optional_number", nullptr, 4, 3, 0, 0, 16, 0, 65535, 25 },
    { "ui_splash_killstreak_idx", nullptr, 7, 3, 0, -1, 11, -1, 2046, 26 },
    { "ui_splash_killstreak_mod_1", nullptr, 4, 3, 0, -1, 11, -1, 2046, 27 },
    { "ui_splash_killstreak_mod_2", nullptr, 4, 3, 0, -1, 11, -1, 2046, 28 },
    { "ui_splash_killstreak_mod_3", nullptr, 4, 3, 0, -1, 11, -1, 2046, 29 },
    { "ui_splash_killstreak_clientnum", nullptr, 4, 3, 0, -1, 5, -1, 17, 30 },
    { "ui_splash_killstreak_optional_number", nullptr, 4, 3, 0, 0, 16, 0, 65535, 31 },
    { "ui_splash_playercard_idx", nullptr, 7, 3, 0, -1, 11, -1, 2046, 32 },
    { "ui_splash_playercard_clientnum", nullptr, 4, 3, 0, -1, 5, -1, 17, 33 },
    { "ui_splash_playercard_optional_number", nullptr, 4, 3, 0, 0, 16, 0, 65535, 34 },
    { "ui_securing", nullptr, 5, 3, 0, 0, 4, 0, 11, 38 },
    { "ui_securing_progress", nullptr, 4, 2, 0, 0, 0, 0, 0, 39 },
    { "ui_light_armor", nullptr, 5, 1, 0, 0, 1, 0, 0, 40 },
    { "ui_session_state", "none", 5, 5, 82, 0, 8, 0, 133, 41 },
    { "ks_count_updated", nullptr, 7, 1, 0, 0, 1, 0, 0, 52 },
    { "ui_killstreak_remote", nullptr, 5, 1, 0, 0, 1, 0, 0, 60 },
    { "ui_border_warning_toggle", nullptr, 5, 3, 0, 0, 1, 0, 1, 81 },
    { "ui_hud_shake", nullptr, 7, 1, 0, 0, 1, 0, 0, 94 },
    { "ui_hud_emp_artifact", nullptr, 5, 1, 0, 0, 1, 0, 0, 96 },
    { "ui_options_menu", nullptr, 7, 3, 1, -1, 3, -1, 3, 97 },
    { "ui_loadout_selected", nullptr, 5, 3, 0, -1, 8, -1, 211, 98 },
    { "ui_team_selected", nullptr, 5, 3, 0, -1, 3, -1, 3, 99 },
    { "ui_spectator_selected", nullptr, 5, 3, 0, -1, 2, -1, 1, 100 },
    { "ui_em1_heat", nullptr, 5, 2, 0, 0, 0, 0, 0, 110 },
    { "ui_exo_cooldown_in_use", nullptr, 5, 1, 0, 0, 1, 0, 0, 111 },
    { "ui_exo_cooldown_time", nullptr, 5, 3, 0, 0, 16, 0, 65535, 112 },
    { "ui_round_end", nullptr, 5, 3, 0, 0, 3, 0, 5, 113 },
    { "ui_round_end_title", nullptr, 4, 3, 0, 0, 5, 0, 20, 114 },
    { "ui_round_end_reason", nullptr, 4, 3, 0, 0, 5, 0, 25, 115 },
    { "ui_round_end_friendly_score", nullptr, 4, 3, 0, 0, 14, 0, 9999, 116 },
    { "ui_round_end_enemy_score", nullptr, 4, 3, 0, 0, 14, 0, 9999, 117 },
    { "ui_round_end_match_bonus", nullptr, 4, 3, 0, 0, 14, 0, 9999, 118 },
    { "ui_rankup_splash_idx", nullptr, 7, 3, 0, -1, 11, -1, 2046, 119 },
    { "ui_rank_splash_rank", nullptr, 4, 3, 0, 0, 16, 0, 65535, 120 },
    { "ui_rank_splash_prestige", nullptr, 4, 3, 0, 0, 16, 0, 65535, 121 },
    { "ui_challenge_splash_idx", nullptr, 7, 3, 0, -1, 11, -1, 2046, 122 },
    { "ui_challenge_splash_tier", nullptr, 4, 3, 0, 0, 16, 0, 65535, 123 },
    { "ui_challenge_splash_optional_number", nullptr, 4, 3, 0, 0, 16, 0, 65535, 124 },
    { "ui_map_location_selector", nullptr, 5, 3, 0, 0, 1, 0, 1, 125 },
    { "ui_map_location_blocked", nullptr, 5, 3, 0, 0, 1, 0, 1, 126 },
    { "ui_map_location_num_planes", nullptr, 4, 3, 0, 0, 2, 0, 2, 127 },
    { "ui_map_location_height", nullptr, 4, 2, 0, 0, 0, 0, 0, 128 },
    { "ui_map_location_use_carepackages", nullptr, 4, 1, 0, 0, 1, 0, 0, 129 },
    { "ui_tri_drone_count", nullptr, 5, 3, 0, 0, 14, 0, 9999, 130 },
    { "ui_horde_update_perk", nullptr, 7, 3, 0, 0, 11, 0, 2020, 139 },
    { "ui_horde_award_points", nullptr, 7, 3, 0, 0, 14, 0, 9999, 143 },
    { "ui_horde_show_armory", nullptr, 7, 3, 0, 0, 1, 0, 1, 144 },
    { "ui_horde_loot_unlocked", nullptr, 7, 1, 0, 0, 1, 0, 0, 145 },
    { "ui_horde_count_type", "none", 7, 5, 82, 0, 8, 0, 133, 146 },
    { "ui_horde_count", nullptr, 7, 3, 0, 0, 7, 0, 100, 147 },
    { "ui_horde_player_points", nullptr, 7, 3, 0, 0, 10, 0, 1000, 148 },
    { "ui_horde_show_rewards", nullptr, 7, 3, 0, 0, 4, 0, 10, 149 },
    { "ui_horde_armory_type", "none", 7, 5, 82, 0, 8, 0, 133, 151 },
    { "ui_horde_show_readyup", nullptr, 7, 3, 0, 0, 2, 0, 2, 152 },
    { "ui_horde_armory_purchase", nullptr, 7, 3, 0, 0, 14, 0, 10000, 161 },
    { "ui_horde_armory_purchase_fail", nullptr, 7, 3, 0, 0, 4, 0, 10, 162 },
    { "ui_horde_drone_heal", nullptr, 7, 3, 0, 0, 2, 0, 2, 164 },
    { "ui_horde_round_kills", nullptr, 7, 3, 0, 0, 6, 0, 50, 167 },
    { "ui_horde_round_headshots", nullptr, 7, 3, 0, 0, 8, 0, 200, 168 },
    { "ui_horde_round_points", nullptr, 7, 3, 0, 0, 5, 0, 25, 169 },
    { "horde_hide_drone_hud", nullptr, 7, 3, 0, 0, 1, 0, 1, 171 },
    { "horde_weapon_proficiency", nullptr, 7, 3, 0, 0, 5, 0, 25, 172 },
    { "horde_regen", nullptr, 7, 3, 1, 0, 5, 0, 25, 173 },
    { "horde_armor", nullptr, 7, 3, 0, 0, 5, 0, 25, 174 },
    { "horde_has_weaponsfree", nullptr, 7, 3, 0, 0, 1, 0, 1, 175 },
    { "horde_exo_battery", nullptr, 7, 3, 0, 0, 5, 0, 25, 176 },
    { "horde_first_spawn", nullptr, 7, 1, 1, 0, 1, 0, 0, 177 },
    { "ui_horde_player_class", "none", 7, 5, 82, 0, 8, 0, 133, 181 },
    { "ui_horde_laststand", nullptr, 7, 3, 0, 0, 2, 0, 2, 184 },
    { "ui_horde_secondary_index", nullptr, 7, 3, 1, -1, 14, -1, 10000, 185 },
    { "ui_cranked_bomb_timer_end_milliseconds", nullptr, 7, 4, 0, 0, 0, 0, 0, 186 },
    { "ui_cranked_bomb_timer_final_seconds", nullptr, 7, 3, 0, 0, 1, 0, 1, 187 },
    { "ui_cranked_bomb_timer_text", "none", 7, 5, 82, 0, 8, 0, 133, 188 },
    { "exo_ability_nrg_req1", nullptr, 5, 2, 0, 0, 0, 0, 0, 196 },
    { "exo_ability_nrg_total1", nullptr, 5, 2, 0, 0, 0, 0, 0, 197 },
    { "ui_hide_hints_hud", nullptr, 5, 1, 0, 0, 1, 0, 0, 198 },
    { "ui_hide_hud", nullptr, 5, 1, 0, 0, 1, 0, 0, 199 },
    { "ui_exo_battery_iconA", "none", 5, 5, 82, 0, 8, 0, 133, 202 },
    { "ui_exo_battery_iconB", "none", 5, 5, 82, 0, 8, 0, 133, 203 },
    { "allow_write_leaderboards", nullptr, 5, 1, 1, 0, 1, 0, 0, 206 },
    { "ui_use_bar_text", nullptr, 5, 3, 0, 0, 7, 0, 64, 211 },
    { "ui_use_bar_start_time", nullptr, 4, 4, 0, 0, 0, 0, 0, 212 },
    { "ui_use_bar_end_time", nullptr, 5, 4, 0, 0, 0, 0, 0, 213 },
    { "ui_reinforcement_timer_type", nullptr, 5, 3, 0, 0, 2, 0, 3, 220 },
    { "ui_reinforcement_timer", nullptr, 5, 2, 0, 0, 0, 0, 0, 221 },
    { "ui_reinforcement_active_perk_1", nullptr, 5, 3, 0, -1, 11, -1, 2046, 222 },
    { "ui_reinforcement_active_perk_2", nullptr, 5, 3, 0, -1, 11, -1, 2046, 223 },
    { "ui_use_mlg_hud", nullptr, 7, 1, 0, 0, 1, 0, 0, 243 },
    { "ui_vlobby_round_state", nullptr, 5, 3, 0, 0, 2, 0, 3, 247 },
    { "ui_vlobby_round_timer", nullptr, 5, 2, 0, 0, 0, 0, 0, 248 },
    { "ui_vlobby_round_damage", nullptr, 5, 3, 0, 0, 10, 0, 999, 249 },
    { "ui_vlobby_round_hits", nullptr, 5, 3, 0, 0, 14, 0, 9999, 250 },
    { "ui_vlobby_round_distance", nullptr, 5, 3, 0, 0, 7, 0, 100, 251 },
    { "ui_vlobby_round_fired", nullptr, 5, 3, 0, 0, 14, 0, 9999, 252 },
    { "ui_vlobby_round_accuracy", nullptr, 5, 3, 0, 0, 10, 0, 999, 253 },
    { "ui_ctf_friendly_status", nullptr, 4, 3, 0, 0, 2, 0, 2, 254 },
    { "ui_ctf_friendly_carrier_clientnum", nullptr, 4, 3, 0, -1, 5, -1, 17, 255 },
    { "ui_ctf_enemy_status", nullptr, 4, 3, 0, 0, 2, 0, 2, 256 },
    { "ui_ctf_enemy_carrier_clientnum", nullptr, 4, 3, 0, -1, 5, -1, 17, 257 },
    { "ui_ctf_status_changed", nullptr, 6, 1, 0, 0, 1, 0, 0, 258 },
    { "ui_uplink_can_pass", nullptr, 5, 1, 0, 0, 1, 0, 0, 265 },
    { "ui_light_armor_percent", nullptr, 5, 2, 0, 0, 0, 0, 0, 266 },
    { "ui_hardpoint", nullptr, 5, 3, 0, 0, 2, 0, 2, 267 },
    { "ui_invalid_orbital_care_package", nullptr, 6, 1, 0, 0, 1, 0, 0, 270 },
    { "ui_round_end_stopwatch", nullptr, 4, 3, 0, 0, 12, 0, 4000, 271 },
    { "ui_dodge_meter_toggle", nullptr, 7, 1, 1, 0, 1, 0, 0, 273 },
    { "ui_mlg_loadout_primary_weapon", nullptr, 6, 3, 0, -1, 13, -1, 4096, 274 },
    { "ui_mlg_loadout_primary_attachment_0", nullptr, 4, 3, 0, -1, 9, -1, 255, 275 },
    { "ui_mlg_loadout_primary_attachment_1", nullptr, 4, 3, 0, -1, 9, -1, 255, 276 },
    { "ui_mlg_loadout_primary_attachment_2", nullptr, 4, 3, 0, -1, 9, -1, 255, 277 },
    { "ui_mlg_loadout_secondary_weapon", nullptr, 4, 3, 0, -1, 13, -1, 4096, 278 },
    { "ui_mlg_loadout_secondary_attachment_0", nullptr, 4, 3, 0, -1, 9, -1, 255, 279 },
    { "ui_mlg_loadout_secondary_attachment_1", nullptr, 4, 3, 0, -1, 9, -1, 255, 280 },
    { "ui_mlg_loadout_perk_0", nullptr, 4, 3, 0, -1, 9, -1, 255, 281 },
    { "ui_mlg_loadout_perk_1", nullptr, 4, 3, 0, -1, 9, -1, 255, 282 },
    { "ui_mlg_loadout_perk_2", nullptr, 4, 3, 0, -1, 9, -1, 255, 283 },
    { "ui_mlg_loadout_perk_3", nullptr, 4, 3, 0, -1, 9, -1, 255, 284 },
    { "ui_mlg_loadout_perk_4", nullptr, 4, 3, 0, -1, 9, -1, 255, 285 },
    { "ui_mlg_loadout_perk_5", nullptr, 4, 3, 0, -1, 9, -1, 255, 286 },
    { "ui_mlg_loadout_equipment_0", nullptr, 4, 3, 0, -1, 9, -1, 255, 287 },
    { "ui_mlg_loadout_equipment_1", nullptr, 4, 3, 0, -1, 9, -1, 255, 288 },
    { "ui_mlg_loadout_equipment_2", nullptr, 4, 3, 0, -1, 9, -1, 255, 289 },
    { "ui_mlg_loadout_streak_0", nullptr, 4, 3, 0, -1, 9, -1, 255, 290 },
    { "ui_mlg_loadout_streak_1", nullptr, 4, 3, 0, -1, 9, -1, 255, 291 },
    { "ui_mlg_loadout_streak_2", nullptr, 4, 3, 0, -1, 9, -1, 255, 292 },
    { "ui_mlg_loadout_streak_3", nullptr, 4, 3, 0, -1, 9, -1, 255, 293 },
    { "ui_damage_flash", nullptr, 7, 1, 0, 0, 1, 0, 0, 294 },
    { "ui_invalid_goliath", nullptr, 6, 1, 0, 0, 1, 0, 0, 295 },
    { "ui_disable_team_change", nullptr, 4, 1, 0, 0, 1, 0, 0, 297 },
    { "ui_splash_killstreak_slot_idx", nullptr, 4, 3, 0, -1, 3, -1, 4, 303 },
    { "ui_zm_ee_bool2", nullptr, 5, 1, 0, 0, 1, 0, 0, 333 },
    { "ui_zm_token_count", nullptr, 5, 3, 1, -1, 14, -1, 9999, 350 },
    { "ui_invalid_grapple", nullptr, 5, 3, 0, 0, 2, 0, 2, 351 },
    { "damage_feedback", "standard", 15, 5, 119, 0, 8, 0, 133, 3 },
    { "ui_carrying_bomb", nullptr, 13, 1, 0, 0, 1, 0, 0, 35 },
    { "ui_capture_icon", nullptr, 13, 3, 0, 0, 3, 0, 4, 36 },
    { "ui_capture_progress", nullptr, 12, 2, 0, 0, 0, 0, 0, 37 },
    { "ks_used", nullptr, 15, 1, 0, 0, 1, 0, 0, 42 },
    { "ks_acquired", nullptr, 15, 1, 0, 0, 1, 0, 0, 43 },
    { "ks_count1", nullptr, 13, 2, 0, 0, 0, 0, 0, 44 },
    { "ks_points1", nullptr, 13, 3, 0, 0, 16, 0, 65535, 45 },
    { "ks_count2", nullptr, 13, 2, 0, 0, 0, 0, 0, 46 },
    { "ks_points2", nullptr, 13, 3, 0, 0, 16, 0, 65535, 47 },
    { "ks_count3", nullptr, 13, 2, 0, 0, 0, 0, 0, 48 },
    { "ks_points3", nullptr, 13, 3, 0, 0, 16, 0, 65535, 49 },
    { "ks_count4", nullptr, 13, 2, 0, 0, 0, 0, 0, 50 },
    { "ks_points4", nullptr, 13, 3, 0, 0, 16, 0, 65535, 51 },
    { "ks_hasStreak", nullptr, 15, 3, 0, 0, 32, 0, 4294967295, 54 },
    { "ks_icon0", nullptr, 15, 3, 0, 0, 7, 0, 111, 55 },
    { "ks_icon1", nullptr, 15, 3, 0, 0, 7, 0, 111, 56 },
    { "ks_icon2", nullptr, 15, 3, 0, 0, 7, 0, 111, 57 },
    { "ks_icon3", nullptr, 15, 3, 0, 0, 7, 0, 111, 58 },
    { "ks_icon4", nullptr, 15, 3, 0, 0, 7, 0, 111, 59 },
    { "ui_killstreak_optic", nullptr, 13, 1, 0, 0, 1, 0, 0, 61 },
    { "ui_warbird_toggle", nullptr, 13, 3, 0, 0, 2, 0, 2, 62 },
    { "ui_coop_primary_num", nullptr, 13, 3, 0, 0, 5, 0, 17, 73 },
    { "ui_drone_cloak", nullptr, 13, 3, 0, 0, 2, 0, 3, 74 },
    { "ui_drone_cloak_time", nullptr, 13, 2, 0, 0, 0, 0, 0, 75 },
    { "ui_drone_cloak_cooldown", nullptr, 13, 2, 0, 0, 0, 0, 0, 76 },
    { "ui_assaultdrone_toggle", nullptr, 13, 1, 0, 0, 1, 0, 0, 77 },
    { "ui_assaultdrone_rockets", nullptr, 13, 3, 0, 0, 3, 0, 4, 78 },
    { "ui_assaultdrone_weapon", nullptr, 13, 3, 0, 0, 3, 0, 4, 79 },
    { "ui_assaultdrone_countdown", nullptr, 13, 2, 0, 0, 0, 0, 0, 80 },
    { "ui_damturret_toggle", nullptr, 13, 1, 0, 0, 1, 0, 0, 82 },
    { "ui_ascend_countdown", nullptr, 13, 2, 0, 0, 0, 0, 0, 84 },
    { "ui_recondrone_toggle", nullptr, 13, 1, 0, 0, 1, 0, 0, 86 },
    { "ui_osp_toggle", nullptr, 13, 3, 0, 0, 2, 0, 2, 89 },
    { "ui_osp_reload_bitfield", nullptr, 13, 3, 0, 0, 3, 0, 7, 90 },
    { "ui_osp_rockets", nullptr, 13, 3, 0, 0, 7, 0, 100, 91 },
    { "ui_osp_weapon", nullptr, 13, 3, 0, 0, 3, 0, 4, 92 },
    { "ui_osp_avail_weapons", nullptr, 13, 3, 0, 0, 3, 0, 7, 93 },
    { "ui_hud_static", nullptr, 15, 3, 0, 0, 2, 0, 3, 95 },
    { "ui_predator_missile", nullptr, 13, 3, 0, 0, 2, 0, 2, 104 },
    { "ui_predator_missile_type", nullptr, 15, 3, 0, 0, 3, 0, 4, 105 },
    { "ui_predator_missile_count", nullptr, 15, 3, 0, 0, 14, 0, 9999, 106 },
    { "ui_predator_missile_text", nullptr, 13, 3, 0, 0, 3, 0, 6, 107 },
    { "blur_target", nullptr, 13, 2, 0, 0, 0, 0, 0, 108 },
    { "blur_duration_ms", nullptr, 12, 3, 0, 0, 13, 0, 5000, 109 },
    { "ui_sentry_toggle", nullptr, 13, 1, 0, 0, 1, 0, 0, 131 },
    { "ui_sentry_ammo_type", nullptr, 13, 3, 0, 0, 2, 0, 3, 132 },
    { "ui_sentry_lifespan", nullptr, 13, 2, 0, 0, 0, 0, 0, 133 },
    { "ui_orbital_laser", nullptr, 13, 1, 0, 0, 1, 0, 0, 134 },
    { "ui_orbital_laser_mode", nullptr, 13, 3, 0, 0, 2, 0, 2, 135 },
    { "ui_orbital_laser_bursts", nullptr, 13, 3, 0, 0, 2, 0, 3, 136 },
    { "ui_orbital_laser_charge", nullptr, 13, 2, 0, 0, 0, 0, 0, 137 },
    { "ui_orbital_laser_fire", nullptr, 13, 2, 0, 0, 0, 0, 0, 138 },
    { "ui_detroit_tram_turret", nullptr, 13, 1, 0, 0, 1, 0, 0, 189 },
    { "ui_exo_battery_toggle0", nullptr, 13, 1, 0, 0, 1, 0, 0, 190 },
    { "ui_exo_battery_level0", nullptr, 13, 2, 0, 0, 0, 0, 0, 191 },
    { "exo_ability_nrg_req0", nullptr, 13, 2, 0, 0, 0, 0, 0, 192 },
    { "exo_ability_nrg_total0", nullptr, 13, 2, 0, 0, 0, 0, 0, 193 },
    { "ui_exo_battery_toggle1", nullptr, 13, 1, 0, 0, 1, 0, 0, 194 },
    { "ui_exo_battery_level1", nullptr, 13, 2, 0, 0, 0, 0, 0, 195 },
    { "ui_points_popup", nullptr, 15, 3, 99998, -99999, 18, -99999, 99999, 200 },
    { "ui_points_popup_event", nullptr, 15, 3, 0, -1, 9, -1, 256, 201 },
    { "ui_exo_reboot_end_time", nullptr, 13, 4, 0, 0, 0, 0, 0, 207 },
    { "ui_exo_reboot_text", nullptr, 13, 3, 0, 0, 7, 0, 64, 208 },
    { "ui_exo_reboot_type", nullptr, 13, 3, 0, 0, 2, 0, 2, 209 },
    { "ui_uav_scrambler_on", nullptr, 13, 1, 0, 0, 1, 0, 0, 210 },
    { "ui_exo_suit_enabled", nullptr, 13, 1, 0, 0, 1, 0, 0, 214 },
    { "ui_exo_suit_health", nullptr, 13, 2, 0, 0, 0, 0, 0, 215 },
    { "ui_exo_suit_modules_on", nullptr, 13, 3, 0, 0, 9, 0, 256, 216 },
    { "ui_exo_suit_rockets_cd", nullptr, 12, 2, 1065353216, 0, 0, 0, 0, 217 },
    { "ui_exo_suit_punch_cd", nullptr, 12, 2, 1065353216, 0, 0, 0, 0, 218 },
    { "ui_exo_suit_recon_cd", nullptr, 13, 2, 1065353216, 0, 0, 0, 0, 219 },
    { "ui_playermech_swarmrecharge", nullptr, 13, 2, 0, 0, 0, 0, 0, 224 },
    { "ui_playermech_rocketrecharge", nullptr, 13, 2, 0, 0, 0, 0, 0, 225 },
    { "ui_streak_overlay_state", nullptr, 13, 3, 0, 0, 3, 0, 7, 240 },
    { "ui_solar_beam", nullptr, 13, 1, 0, 0, 1, 0, 0, 241 },
    { "fov_scale", nullptr, 12, 2, 1065353216, 0, 0, 0, 0, 296 },
    { "ui_killstreak_blackout", nullptr, 13, 1, 0, 0, 1, 0, 0, 300 },
    { "ui_killstreak_blackout_fade_end", nullptr, 12, 4, 0, 0, 0, 0, 0, 301 },
    { "ui_zm_exo_suit", nullptr, 13, 1, 0, 0, 1, 0, 0, 304 },
    { "ui_zm_exo_health", nullptr, 13, 3, 0, 0, 2, 0, 2, 305 },
    { "ui_zm_exo_reload", nullptr, 13, 3, 0, 0, 2, 0, 2, 306 },
    { "ui_zm_exo_revive", nullptr, 13, 3, 0, 0, 2, 0, 2, 307 },
    { "ui_zm_exo_stabilizer", nullptr, 13, 3, 0, 0, 2, 0, 2, 308 },
    { "ui_zm_exo_slam", nullptr, 13, 3, 0, 0, 2, 0, 2, 309 },
    { "ui_zm_exo_tacticalarmor", nullptr, 13, 3, 0, 0, 2, 0, 2, 310 },
    { "ui_zm_exo_slam_next_time", nullptr, 13, 4, 0, 0, 0, 0, 0, 311 },
    { "ui_zm_camo", nullptr, 13, 4, 0, 0, 0, 0, 0, 320 },
    { "ui_zm_award_points", nullptr, 15, 3, 9999, -9999, 15, -9999, 9999, 328 },
    { "ui_zm_ee_int", nullptr, 13, 3, 100, -100, 8, -100, 100, 330 },
    { "ui_zm_hud_static", nullptr, 13, 3, 0, 0, 2, 0, 2, 346 },
    { "ui_zm_perk_order", nullptr, 12, 3, 0, 0, 20, 0, 1048575, 347 },
    { "ks_selectedIndex", nullptr, 13, 3, 1, -1, 7, -1, 111, 348 },
    { "ui_energy_ammo", nullptr, 13, 2, 1065353216, 0, 0, 0, 0, 349 },
    { "zm_unlimited_ammo", nullptr, 13, 1, 0, 0, 1, 0, 0, 356 },
};
static constexpr int PC_ZOMBIES_OMNVAR_COUNT = (int)(sizeof(PC_ZOMBIES_OMNVARS) / sizeof(PC_ZOMBIES_OMNVARS[0]));
static constexpr int MODE_ZOMBIES = 5;

struct pc_omnvar_set_t
{
    const pc_omnvar_t* rows;
    int count;
    const int32_t* counts;
    int32_t game_count;
};

static const pc_omnvar_set_t PC_SETS[] = {
    { PC_OMNVARS, PC_OMNVAR_COUNT, PC_COUNTS, PC_GAME_COUNT },
    { PC_ZOMBIES_OMNVARS, PC_ZOMBIES_OMNVAR_COUNT, PC_ZOMBIES_COUNTS, PC_ZOMBIES_GAME_COUNT },
};

static const pc_omnvar_set_t* g_set = &PC_SETS[0];

static const pc_omnvar_set_t& mode_set()
{
    return PC_SETS[s1_mode_current() == MODE_ZOMBIES ? 1 : 0];
}

static uintptr_t g_base = 0;
static bool g_pc = false;
static bool g_saved = false;
static uint8_t g_console_defs[OMNVAR_CAPACITY * OMNVAR_SIZE];
static int32_t g_console_counts[OMNVAR_COUNTS];
static int32_t g_console_game_count = 0;

static uint8_t* defs()
{
    return (uint8_t*)(g_base + s1_addr::net::omnvarDefs);
}

static int32_t* counts()
{
    return (int32_t*)(g_base + s1_addr::net::omnvarPlayerCount);
}

static int32_t* game_count()
{
    return (int32_t*)(g_base + s1_addr::net::omnvarGameCount);
}

static void write_row(uint8_t* entry, const pc_omnvar_t& row)
{
    memset(entry, 0, OMNVAR_SIZE);
    *(const char**)entry = row.name;
    entry[OMNVAR_FLAGS] = row.flags;
    *(int32_t*)(entry + OMNVAR_TYPE) = row.type;
    *(int32_t*)(entry + OMNVAR_VALUE) = row.value;

    if (row.text)
        *(const char**)(entry + OMNVAR_TEXT) = row.text;

    *(int32_t*)(entry + OMNVAR_MIN) = row.minimum;
    *(int32_t*)(entry + OMNVAR_BITS) = row.bits;
    *(int32_t*)(entry + OMNVAR_LOW) = row.low;
    *(int64_t*)(entry + OMNVAR_MAX) = row.maximum;
    *(int32_t*)(entry + OMNVAR_ROW) = row.row;
}

static const uintptr_t CACHED_INDEXES[] = {
    s1_addr::net::fovScaleOmnvarIndex,
    s1_addr::net::lightingStateOmnvarIndex,
    s1_addr::net::lightingStateRenderOmnvarIndex,
    s1_addr::net::zmUnlimitedAmmoOmnvarIndex,
    s1_addr::net::zmExoSlamNextTimeOmnvarIndex,
};

static void forget_cached_indexes()
{
    for (const uintptr_t slot : CACHED_INDEXES)
        *(int32_t*)(g_base + slot) = -1;
}

int s1_omnvars_pc_table(uint8_t* out, int capacity, int32_t counts_out[4])
{
    const pc_omnvar_set_t& set = mode_set();
    const int rows = set.count < capacity ? set.count : capacity;

    for (int i = 0; i < rows; ++i)
        write_row(out + (size_t)i * OMNVAR_SIZE, set.rows[i]);

    for (int i = 0; i < 4; ++i)
        counts_out[i] = set.counts[i];

    return rows;
}

void s1_omnvars_pc(bool on)
{
    if (!g_base)
        g_base = (uintptr_t)get_base_address();

    if (on == g_pc)
        return;

    if (on)
    {
        memcpy(g_console_defs, defs(), sizeof(g_console_defs));
        memcpy(g_console_counts, counts(), sizeof(g_console_counts));
        g_console_game_count = *game_count();
        g_saved = true;

        uint8_t* const table = defs();
        g_set = &mode_set();

        memset(table, 0, OMNVAR_CAPACITY * OMNVAR_SIZE);

        for (int i = 0; i < g_set->count; ++i)
            write_row(table + (size_t)i * OMNVAR_SIZE, g_set->rows[i]);

        memcpy(counts(), g_set->counts, sizeof(int32_t) * OMNVAR_COUNTS);
        *game_count() = g_set->game_count;
        g_pc = true;
        forget_cached_indexes();
        return;
    }

    if (g_saved)
    {
        memcpy(defs(), g_console_defs, sizeof(g_console_defs));
        memcpy(counts(), g_console_counts, sizeof(g_console_counts));
        *game_count() = g_console_game_count;
    }

    g_pc = false;
    forget_cached_indexes();
}

void s1_omnvars_mode_reload()
{
    if (!g_base)
        g_base = (uintptr_t)get_base_address();

    ((void (*)())(g_base + s1_addr::mode::Omnvar_Init))();
    forget_cached_indexes();
    g_saved = false;
    g_pc = false;
}

void s1_omnvars_gamestate()
{
    if (!g_pc)
        return;

    uint8_t* const table = defs();

    for (int i = 0; i < g_set->count; ++i)
    {
        if (g_set->rows[i].type != OMNVAR_STRING)
            continue;

        uint8_t* const entry = table + (size_t)i * OMNVAR_SIZE;

        *(int32_t*)(entry + OMNVAR_BITS) = g_set->rows[i].bits;
        *(int32_t*)(entry + OMNVAR_LOW) = g_set->rows[i].low;
        *(int64_t*)(entry + OMNVAR_MAX) = g_set->rows[i].maximum;
    }
}

