#include "TITLES/T7/includes.hpp"
#include "SHARED/image/bc.hpp"
#include "SHARED/memory/arena.hpp"

struct menu_picture_t
{
    const char* name;
    uint8_t     zone;
    uint8_t     kind;
    uint16_t    swizzle;
    uint16_t    width;
    uint16_t    height;
    uint16_t    pitch;
    uint32_t    size;
    uint64_t    offset;
};

static const char* const MENU_ZONES[] = { "/app0/zone/core_frontend.ff", "/app0/zone/core_frontend_patch.ff", "/app0/zone/core_frontend.ff", "/app0/zone/base_patch_tu18.xpak", "/app0/zone/core_ui.ff" };
static constexpr uint8_t ZONE_UPDATED = 2;
static constexpr uint8_t ZONE_STREAMED = 3;
static constexpr char UPDATE_PATH[] = "/app0/zone/core_frontend.fd";
static constexpr size_t UPDATE_STACK = 256 * 1024;
static constexpr uint64_t UPDATE_WAIT_US = 20000000;
static constexpr uint32_t UPDATE_POLL_US = 2000;

static const menu_picture_t MENU_PICTURES[] = {
    { "menu_camo_codxp", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5E7E8E1 },
    { "menu_camo_cwl_all", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F8C8E1 },
    { "menu_camo_cwl_apotheon", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5E908E1 },
    { "menu_camo_cwl_australia", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F838E1 },
    { "menu_camo_cwl_base", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5E878E1 },
    { "menu_camo_cwl_chiefs", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5E998E1 },
    { "menu_camo_cwl_cloud9", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F328E1 },
    { "menu_camo_cwl_complexity", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F3B8E1 },
    { "menu_camo_cwl_elevate", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F448E1 },
    { "menu_camo_cwl_envyus", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F4D8E1 },
    { "menu_camo_cwl_epsilon", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5ED88E1 },
    { "menu_camo_cwl_europe", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F958E1 },
    { "menu_camo_cwl_excellence", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5EA28E1 },
    { "menu_camo_cwl_exertus", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5EE18E1 },
    { "menu_camo_cwl_faze", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F568E1 },
    { "menu_camo_cwl_giants", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5EEA8E1 },
    { "menu_camo_cwl_h2k", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F5F8E1 },
    { "menu_camo_cwl_hypergames", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5EF38E1 },
    { "menu_camo_cwl_immunity", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5EAB8E1 },
    { "menu_camo_cwl_infused", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5EFC8E1 },
    { "menu_camo_cwl_ldlc", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F058E1 },
    { "menu_camo_cwl_luminosity", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F688E1 },
    { "menu_camo_cwl_millenium", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F0E8E1 },
    { "menu_camo_cwl_northamerica", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F9E8E1 },
    { "menu_camo_cwl_nv", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5EBD8E1 },
    { "menu_camo_cwl_opticgaming", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F718E1 },
    { "menu_camo_cwl_orbit", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5EC68E1 },
    { "menu_camo_cwl_rise_nation", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F7A8E1 },
    { "menu_camo_cwl_splyce", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F178E1 },
    { "menu_camo_cwl_supremacy", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F208E1 },
    { "menu_camo_cwl_tainted_minds", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5ECF8E1 },
    { "menu_camo_cwl_vitality", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5F298E1 },
    { "menu_camo_dlc3_pap_01", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x600A8E1 },
    { "menu_camo_dlc3_pap_02", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x60138E1 },
    { "menu_camo_dlc3_pap_04", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x601C8E1 },
    { "menu_camo_dlc3_pap_base", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5FB98E1 },
    { "menu_camo_honeycomb", 2, 7, 0xFAC, 168, 168, 192, 36864, 0x13960C64 },
    { "menu_camo_loot_contract_crystals", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5FA78E1 },
    { "menu_camo_loot_contract_crystals_menu", 1, 7, 0xFAC, 300, 204, 320, 71680, 0x6C758E1 },
    { "menu_camo_nightmare", 2, 7, 0xFAC, 168, 168, 192, 36864, 0x1394EC64 },
    { "menu_camo_pap_dlc4_02", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5FC28E1 },
    { "menu_camo_pap_dlc4_04", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5FCB8E1 },
    { "menu_camo_pap_island", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5FD48E1 },
    { "menu_camo_patricks_03", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5FB08E1 },
    { "menu_camo_summertime_cherry_fiz", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x60258E1 },
    { "menu_camo_summertime_vip_bubbles", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x602E8E1 },
    { "menu_camo_watermelon", 2, 7, 0xFAC, 168, 168, 192, 36864, 0x13969C64 },
    { "menu_camo_winter_soviet_blue", 2, 7, 0xFAC, 168, 168, 192, 36864, 0x13957C64 },
    { "menu_camo_zm_dlc2_pap01", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5FDD8E1 },
    { "menu_camo_zm_dlc2_pap02", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5FE68E1 },
    { "menu_camo_zm_dlc2_pap03", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5FEF8E1 },
    { "menu_camo_zm_dlc2_pap04", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5FF88E1 },
    { "menu_camo_zm_dlc2_pap05", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x60018E1 },
    { "menu_camo_zmb_lucid_emissive", 2, 7, 0xFAC, 168, 168, 192, 36864, 0x13945C64 },
    { "uie_cac_icons_warning", 0, 7, 0xFAC, 64, 64, 64, 4096, 0x15107D0F },
    { "uie_cp_outline_upgrade", 0, 7, 0xFAC, 256, 256, 256, 65536, 0x15745D0F },
    { "uie_default_black_0_alpha_0", 0, 7, 0xFAC, 8, 8, 32, 1024, 0x1510720F },
    { "uie_img_t7_menu_cacselection_infoboxameterfill", 0, 7, 0xFAC, 420, 24, 448, 14336, 0x151EDD0F },
    { "uie_img_t7_menu_cacselection_plussymbol", 0, 7, 0xFAC, 16, 12, 32, 1024, 0x150D610F },
    { "uie_img_t7_menu_welcome_icontokenxlarge", 0, 7, 0xFAC, 300, 300, 320, 102400, 0x15ABE10F },
    { "uie_img_t7_menu_welcome_icontokenxlarge_cp", 0, 7, 0xFAC, 300, 300, 320, 102400, 0x15AD710F },
    { "uie_menu_mp_star_rating", 0, 7, 0xFAC, 32, 32, 32, 1024, 0x150D6D0F },
    { "uie_t7_blackmarket_promo_ribbon_center", 2, 7, 0xFAC, 168, 48, 192, 12288, 0x13440E64 },
    { "uie_t7_blackmarket_promo_ribbon_left", 2, 7, 0xFAC, 36, 48, 64, 4096, 0x132D0E64 },
    { "uie_t7_blackmarket_promo_ribbon_right", 2, 7, 0xFAC, 36, 48, 64, 4096, 0x132D1E64 },
    { "uie_t7_cac_cp_upgrade0_icon", 0, 7, 0xFAC, 64, 64, 64, 4096, 0x150F6D0F },
    { "uie_t7_cac_cp_upgrade_icon", 0, 7, 0xFAC, 64, 64, 64, 4096, 0x150F5D0F },
    { "uie_t7_cp_hud_enemytargetbw_glow", 0, 7, 0xFAC, 256, 344, 256, 90112, 0x15A16D0F },
    { "uie_t7_hud_cac_lock_64", 0, 7, 0xFAC, 64, 64, 64, 4096, 0x15101D0F },
    { "uie_t7_hud_cac_warning_16", 0, 7, 0xFAC, 16, 16, 32, 1024, 0x150CB90F },
    { "uie_t7_icon_blackmarket_lock_large", 2, 7, 0xFAC, 256, 256, 256, 65536, 0x142B9C64 },
    { "uie_t7_icon_cac_bm_label", 2, 7, 0xFAC, 228, 72, 256, 24576, 0x135B6A64 },
    { "uie_t7_icon_contextual_purchase", 2, 7, 0xFAC, 64, 64, 64, 4096, 0x132D9E64 },
    { "uie_t7_icon_pregame_warning", 0, 7, 0xFAC, 60, 48, 64, 4096, 0x150F4D0F },
    { "uie_t7_icons_prestige_permanenttoken", 2, 7, 0xFAC, 64, 64, 64, 4096, 0x132D8E64 },
    { "uie_t7_link_cybercore_tree", 0, 7, 0xFAC, 32, 32, 32, 1024, 0x150D090F },
    { "uie_t7_menu_cac_iconnewbanner", 0, 7, 0xFAC, 156, 36, 160, 10240, 0x151DE10F },
    { "uie_t7_menu_cac_icontoken", 0, 7, 0xFAC, 72, 72, 96, 9216, 0x151C790F },
    { "uie_t7_menu_cac_icontokenbox", 0, 7, 0xFAC, 48, 48, 64, 4096, 0x150E230F },
    { "uie_t7_menu_cac_weaponmeterfill", 0, 7, 0xFAC, 348, 48, 352, 22528, 0x1522B90F },
    { "uie_t7_menu_cac_weaponmeterfill_2xp", 2, 7, 0xFAC, 348, 48, 352, 22528, 0x13593E64 },
    { "uie_t7_menu_cac_weaponmeterframe", 0, 7, 0xFAC, 264, 60, 288, 18432, 0x1521CD0F },
    { "uie_t7_menu_cac_weaponmeterside", 0, 7, 0xFAC, 48, 48, 64, 4096, 0x15120D0F },
    { "uie_t7_menu_cac_weaponstatsframe", 0, 7, 0xFAC, 264, 132, 288, 46080, 0x1538D50F },
    { "uie_t7_menu_cacselection_icontokeninactivexl", 0, 7, 0xFAC, 300, 300, 320, 102400, 0x15A8C10F },
    { "uie_t7_menu_cacselection_icontokeninactivexl_cp", 0, 7, 0xFAC, 300, 300, 320, 102400, 0x15AA510F },
    { "uie_t7_menu_cacselection_personalizebutton", 0, 7, 0xFAC, 24, 24, 32, 1024, 0x150CD50F },
    { "uie_t7_menu_cacselection_removebutton", 0, 7, 0xFAC, 24, 24, 32, 1024, 0x150CD10F },
    { "uie_t7_menu_frontend_featuredlline", 0, 7, 0xFAC, 12, 288, 32, 9216, 0x151C9D0F },
    { "uie_t7_menu_gunsmith_arrow", 0, 7, 0xFAC, 64, 64, 64, 4096, 0x15106D0F },
    { "uie_t7_menu_pattern_01", 2, 7, 0xFAC, 64, 64, 64, 4096, 0x132E5E64 },
    { "uie_t7_menu_zm_bgb_blueglow", 2, 7, 0xFAC, 360, 360, 384, 147456, 0x151B4464 },
    { "uie_t7_menu_zm_bgb_greenglow", 2, 7, 0xFAC, 360, 360, 384, 147456, 0x15190464 },
    { "uie_t7_menu_zm_bgb_orangeglow", 2, 7, 0xFAC, 360, 360, 384, 147456, 0x151D8464 },
    { "uie_t7_menu_zm_bgb_purpleglow", 2, 7, 0xFAC, 360, 360, 384, 147456, 0x1516C464 },
    { "uie_t7_mp_menu_cac_version5_backdrop720p", 0, 7, 0xFAC, 1280, 720, 1280, 942080, 0x1824790F },
    { "uie_t7_zombie_dlclabel_center", 2, 7, 0xFAC, 24, 60, 32, 2048, 0x132B9264 },
    { "uie_t7_zombie_dlclabel_center_greyscale", 2, 7, 0xFAC, 24, 60, 32, 2048, 0x132BAA64 },
    { "uie_t7_zombie_dlclabel_left", 2, 7, 0xFAC, 24, 60, 32, 2048, 0x132B9A64 },
    { "uie_t7_zombie_dlclabel_left_greyscale", 2, 7, 0xFAC, 24, 60, 32, 2048, 0x132BB264 },
    { "uie_t7_zombie_dlclabel_right", 2, 7, 0xFAC, 24, 60, 32, 2048, 0x132B8A64 },
    { "uie_t7_zombie_dlclabel_right_greyscale", 2, 7, 0xFAC, 24, 60, 32, 2048, 0x132BA264 },
    { "personalize_t7_hud_mp_ability_hero_clone_available", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xC7E910F },
    { "personalize_t7_hud_mp_ability_hero_clone_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xC7FB10F },
    { "personalize_t7_hud_mp_ability_hero_combatefficiency_available", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xC2DD50F },
    { "personalize_t7_hud_mp_ability_hero_combatefficiency_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xC2EF50F },
    { "personalize_t7_hud_mp_ability_hero_flashback_available", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xBE6390F },
    { "personalize_t7_hud_mp_ability_hero_flashback_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xBE7590F },
    { "personalize_t7_hud_mp_ability_hero_ironskin_available", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xC01250F },
    { "personalize_t7_hud_mp_ability_hero_ironskin_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xC02450F },
    { "personalize_t7_hud_mp_ability_hero_opticcamo_available", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xCA29D0F },
    { "personalize_t7_hud_mp_ability_hero_opticcamo_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xCA3BD0F },
    { "personalize_t7_hud_mp_ability_hero_resurrect_available", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xC51E10F },
    { "personalize_t7_hud_mp_ability_hero_resurrect_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xC53010F },
    { "personalize_t7_hud_mp_ability_hero_speedburst_available", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xBA8DD0F },
    { "personalize_t7_hud_mp_ability_hero_speedburst_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xBA9FD0F },
    { "personalize_t7_hud_mp_ability_hero_visionpulse_available", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xBCBDD0F },
    { "personalize_t7_hud_mp_ability_hero_visionpulse_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xBCCFD0F },
    { "personalize_t7_hud_mp_weapon_hero_annihilator_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xC2E650F },
    { "personalize_t7_hud_mp_weapon_hero_armblade_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xCA32D0F },
    { "personalize_t7_hud_mp_weapon_hero_bowlauncher_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xBCC6D0F },
    { "personalize_t7_hud_mp_weapon_hero_chemgun_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xC52710F },
    { "personalize_t7_hud_mp_weapon_hero_gravityspikes_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xBA96D0F },
    { "personalize_t7_hud_mp_weapon_hero_lightninggun_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xBE6C90F },
    { "personalize_t7_hud_mp_weapon_hero_minigun_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xC7F210F },
    { "personalize_t7_hud_mp_weapon_hero_pineapplegun_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xC01B50F },
    { "t7_hud_hero_icon_filetype_details", 0, 7, 0xFAC, 64, 36, 64, 4096, 0x1512FD0F },
    { "t7_hud_hero_icon_filetype_text", 0, 7, 0xFAC, 64, 36, 64, 4096, 0x15131D0F },
    { "t7_menu_choosespecialist_default_battery", 0, 7, 0xFAC, 92, 500, 96, 49152, 0xC00650F },
    { "t7_menu_choosespecialist_default_nomad", 0, 7, 0xFAC, 92, 500, 96, 49152, 0xC51210F },
    { "t7_menu_choosespecialist_default_outrider", 0, 7, 0xFAC, 92, 500, 96, 49152, 0xBCB1D0F },
    { "t7_menu_choosespecialist_default_prophet", 0, 7, 0xFAC, 92, 500, 96, 49152, 0xBE5790F },
    { "t7_menu_choosespecialist_default_reaper", 0, 7, 0xFAC, 92, 500, 96, 49152, 0xC7DD10F },
    { "t7_menu_choosespecialist_default_ruin", 0, 7, 0xFAC, 92, 500, 96, 49152, 0xBA81D0F },
    { "t7_menu_choosespecialist_default_seraph", 0, 7, 0xFAC, 92, 500, 96, 49152, 0xC2D150F },
    { "t7_menu_choosespecialist_default_spectre", 0, 7, 0xFAC, 92, 500, 96, 49152, 0xCA1DD0F },
    { "t7_menu_mp_hero_background_enforcer", 0, 7, 0xFAC, 1284, 724, 1312, 965632, 0xC05ED0F },
    { "t7_menu_mp_hero_background_reaper", 0, 7, 0xFAC, 1284, 724, 1312, 965632, 0xC56A90F },
    { "t7_menu_mp_hero_background_spectre", 0, 7, 0xFAC, 816, 460, 832, 399360, 0xC83590F },
    { "t7_menu_mp_hero_background_trapper", 0, 7, 0xFAC, 816, 460, 832, 399360, 0xC329D0F },
    { "t7_menu_mp_hero_background_with_enforcer", 0, 7, 0xFAC, 1284, 724, 1312, 965632, 0xC14A90F },
    { "t7_menu_mp_hero_background_with_grenadier", 0, 7, 0xFAC, 1284, 724, 1312, 965632, 0xBF1A90F },
    { "t7_menu_mp_hero_background_with_mercenary", 0, 7, 0xFAC, 1284, 724, 1312, 965632, 0xB99610F },
    { "t7_menu_mp_hero_background_with_outrider", 0, 7, 0xFAC, 1284, 724, 1312, 965632, 0xBBC610F },
    { "t7_menu_mp_hero_background_with_reaper", 0, 7, 0xFAC, 1284, 724, 1312, 965632, 0xC65650F },
    { "t7_menu_mp_hero_background_with_spectre", 0, 7, 0xFAC, 1284, 724, 1312, 965632, 0xC89710F },
    { "t7_menu_mp_hero_background_with_technomancer", 0, 7, 0xFAC, 1284, 724, 1312, 965632, 0xBD6BD0F },
    { "t7_menu_mp_hero_background_with_trapper", 0, 7, 0xFAC, 1284, 724, 1312, 965632, 0xC38B50F },
    { "uie_img_t7_hud_mp_weapon_hero_orangering", 0, 7, 0xFAC, 168, 168, 192, 36864, 0x1535FD0F },
    { "uie_t7_blackmarket_contracts_character_btn_bg_left", 2, 7, 0xFAC, 96, 60, 96, 6144, 0x1333B264 },
    { "uie_t7_blackmarket_contracts_character_btn_bg_right", 2, 7, 0xFAC, 24, 60, 32, 2048, 0x132BCA64 },
    { "uie_t7_blackmarket_contracts_character_btn_center", 2, 7, 0xFAC, 24, 60, 32, 2048, 0x132BC264 },
    { "uie_t7_blackmarket_specialist_bribe_label_left", 2, 7, 0xFAC, 60, 84, 64, 6144, 0x1333CA64 },
    { "uie_t7_blackmarket_specialist_bribe_label_middle", 2, 7, 0xFAC, 12, 84, 32, 3072, 0x132C8264 },
    { "uie_t7_blackmarket_specialist_bribe_label_right", 2, 7, 0xFAC, 48, 84, 64, 6144, 0x1333E264 },
    { "uie_t7_hud_minimap_arrow", 0, 7, 0xFAC, 32, 32, 32, 1024, 0x150CBD0F },
    { "uie_t7_menu_cac_buttonboxlrgstrokemr", 2, 7, 0xFAC, 24, 120, 32, 4096, 0x132E7E64 },
    { "uie_t7_menu_cp_datavault_topbottombarsfull", 2, 7, 0xFAC, 24, 24, 32, 1024, 0x132ABE64 },
    { "uie_t7_menu_frontend_blackmarket_breadcrumb_large", 2, 7, 0xFAC, 72, 72, 96, 9216, 0x13403E64 },
    { "uie_t7_menu_frontend_titlenumbrdrum", 2, 7, 0xFAC, 228, 12, 256, 8192, 0x13372264 },
    { "uie_t7_menu_mp_hero_mouse_hover_placeholder", 0, 7, 0xFAC, 128, 128, 128, 16384, 0x15200D0F },
    { "uie_t7_specialist_footer_btn_frame_back", 2, 7, 0xFAC, 288, 120, 288, 36864, 0x138ACC64 },
    { "uie_t7_specialist_footer_btn_frame_left", 2, 7, 0xFAC, 336, 120, 352, 45056, 0x13A0BC64 },
    { "uie_t7_specialist_footer_btn_frame_right", 2, 7, 0xFAC, 288, 120, 288, 36864, 0x138A3C64 },
    { "uie_voice_on", 0, 7, 0xFAC, 64, 64, 64, 4096, 0x150FDD0F },
    { "personalize_t7_hud_mp_ability_hero_clone", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x7EA24E1 },
    { "personalize_t7_hud_mp_ability_hero_combatefficiency", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x7EDA8E1 },
    { "personalize_t7_hud_mp_ability_hero_flashback", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x7F12CE1 },
    { "personalize_t7_hud_mp_ability_hero_glitch_available", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xBEB010F },
    { "personalize_t7_hud_mp_ability_hero_heat_wave", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x7F4B0E1 },
    { "personalize_t7_hud_mp_ability_hero_heat_wave_available", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xCBE050F },
    { "personalize_t7_hud_mp_ability_hero_heat_wave_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xCBF250F },
    { "personalize_t7_hud_mp_ability_hero_ironskin", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x7F834E1 },
    { "personalize_t7_hud_mp_ability_hero_opticcamo", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x7FBB8E1 },
    { "personalize_t7_hud_mp_ability_hero_resurrect", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x7FF3CE1 },
    { "personalize_t7_hud_mp_ability_hero_roulette", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x7E31CE1 },
    { "personalize_t7_hud_mp_ability_hero_speedburst", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x802C0E1 },
    { "personalize_t7_hud_mp_ability_hero_thief", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x7E6A0E1 },
    { "personalize_t7_hud_mp_ability_hero_thief_available", 2, 7, 0xFAC, 168, 168, 192, 36864, 0xE858464 },
    { "personalize_t7_hud_mp_ability_hero_thief_unavailable", 2, 7, 0xFAC, 168, 168, 192, 36864, 0xE861464 },
    { "personalize_t7_hud_mp_ability_hero_visionpulse", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x80644E1 },
    { "personalize_t7_hud_mp_weapon_hero_annihilator", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x825E8E1 },
    { "personalize_t7_hud_mp_weapon_hero_armblade", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x82264E1 },
    { "personalize_t7_hud_mp_weapon_hero_bowlauncher", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x81EE0E1 },
    { "personalize_t7_hud_mp_weapon_hero_chemgun", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x81B5CE1 },
    { "personalize_t7_hud_mp_weapon_hero_flamethrower", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x817D8E1 },
    { "personalize_t7_hud_mp_weapon_hero_flamethrower_unavailable", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xCBE950F },
    { "personalize_t7_hud_mp_weapon_hero_gravityspikes", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x81454E1 },
    { "personalize_t7_hud_mp_weapon_hero_lightninggun", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x810D0E1 },
    { "personalize_t7_hud_mp_weapon_hero_minigun", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x80D4CE1 },
    { "personalize_t7_hud_mp_weapon_hero_pineapplegun", 1, 7, 0xFAC, 468, 468, 480, 230400, 0x809C8E1 },
    { "personalize_t7_hud_mp_weapon_hero_roulette_unavailable", 2, 7, 0xFAC, 168, 168, 192, 36864, 0xE86A464 },
    { "t7_hud_mp_ability_hero_combatefficiency_available_sm", 0, 7, 0xFAC, 168, 168, 192, 36864, 0xC2DD50F },
    { "t7_menu_choosespecialist_default_blackmarket", 2, 7, 0xFAC, 92, 500, 96, 49152, 0xE84C464 },
    { "t7_menu_choosespecialist_default_firebreak", 0, 7, 0xFAC, 92, 500, 96, 49152, 0xCBD450F },
    { "t7_menu_hero_bio_headshot_firebreak", 0, 7, 0xFAC, 552, 336, 576, 202752, 0xCBFB50F },
    { "t7_menu_hero_bio_headshot_nomad", 0, 7, 0xFAC, 552, 336, 576, 202752, 0xC53910F },
    { "t7_menu_hero_bio_headshot_outrider", 0, 7, 0xFAC, 552, 336, 576, 202752, 0xBCD8D0F },
    { "t7_menu_hero_bio_headshot_reaper", 0, 7, 0xFAC, 552, 336, 576, 202752, 0xC80410F },
    { "t7_menu_hero_bio_headshot_seraph", 0, 7, 0xFAC, 552, 336, 576, 202752, 0xC2F850F },
    { "t7_menu_hero_bio_headshot_unknown", 1, 7, 0xFAC, 552, 336, 576, 202752, 0x72D2CE1 },
    { "t7_menu_mp_hero_background_firebreak", 0, 7, 0xFAC, 816, 460, 832, 399360, 0xCA7650F },
    { "t7_menu_mp_hero_background_with_blackmarket", 2, 7, 0xFAC, 1224, 752, 1248, 958464, 0xE762464 },
    { "t7_menu_mp_hero_background_with_firebreak", 0, 7, 0xFAC, 816, 460, 832, 399360, 0xCAD7D0F },
    { "uie_t7_hud_hero_cardback_gradient", 0, 7, 0xFAC, 120, 120, 128, 16384, 0x15204D0F },
    { "uie_t7_icon_blackmarket_encryptedicon", 2, 7, 0xFAC, 96, 96, 96, 9216, 0x13408664 },
    { "uie_t7_menu_frontend_titlenumbrdrlr", 2, 7, 0xFAC, 12, 12, 32, 1024, 0x132AC264 },
    { "uie_t7_menu_cp_datavault_focustab_highlightl", 0, 7, 0xFAC, 24, 48, 32, 2048, 0x150E9D0F },
    { "uie_t7_menu_cp_datavault_focustab_highlightcenter", 0, 7, 0xFAC, 300, 48, 320, 20480, 0x1522150F },
    { "uie_t7_menu_cp_datavault_focustab_tip", 0, 7, 0xFAC, 24, 12, 32, 1024, 0x150D150F },
    { "uie_t7_menu_cp_datavault_focustab_center", 0, 7, 0xFAC, 404, 12, 416, 13312, 0x151E390F },
    { "uie_t7_menu_cp_datavault_focustab_tip2", 0, 7, 0xFAC, 24, 12, 32, 1024, 0x150D190F },
    { "menu_camo_cwl_Mindfreak", 1, 7, 0xFAC, 168, 168, 192, 36864, 0x5EB48E1 },
    { "t7_menu_hero_bio_headshot_blackjack", 3, 7, 0xFAC, 552, 336, 576, 202752, 0x6570D608107B923 },
    { "uie_t7_hud_mp_notifications_xp_blue", 4, 7, 0xFAC, 72, 72, 96, 9216, 0x1E6301C },
};

static constexpr int MENU_PICTURE_TOTAL = (int)(sizeof(MENU_PICTURES) / sizeof(MENU_PICTURES[0]));
static constexpr int TILE_EDGE = 8;
static constexpr int TILE_BLOCKS = 64;
static constexpr int BLOCK_EDGE = 4;
static constexpr int SWIZZLE_ZERO = 0;
static constexpr int SWIZZLE_ONE = 1;
static constexpr int SWIZZLE_FIRST_CHANNEL = 4;

static const uint8_t MORTON[TILE_BLOCKS] = {
    0, 1, 4, 5, 16, 17, 20, 21,
    2, 3, 6, 7, 18, 19, 22, 23,
    8, 9, 12, 13, 24, 25, 28, 29,
    10, 11, 14, 15, 26, 27, 30, 31,
    32, 33, 36, 37, 48, 49, 52, 53,
    34, 35, 38, 39, 50, 51, 54, 55,
    40, 41, 44, 45, 56, 57, 60, 61,
    42, 43, 46, 47, 58, 59, 62, 63,
};

enum update_state_t
{
    UPDATE_IDLE,
    UPDATE_RUNNING,
    UPDATE_READY,
    UPDATE_FAILED,
};

static volatile int g_update_state = UPDATE_IDLE;
static uint8_t* g_update_data = nullptr;
static uint32_t g_update_at[MENU_PICTURE_TOTAL] = {};
static char g_update_error[MENU_PICTURE_ERROR] = {};

static void* update_thread(void*)
{
    zone_patch_range_t ranges[MENU_PICTURE_TOTAL];
    int count = 0;
    size_t total = 0;

    for (int i = 0; i < MENU_PICTURE_TOTAL; ++i)
    {
        if (MENU_PICTURES[i].zone != ZONE_UPDATED)
            continue;

        g_update_at[i] = (uint32_t)total;
        total += MENU_PICTURES[i].size;
    }

    g_update_data = (uint8_t*)codx_malloc(total);
    bool ok = g_update_data != nullptr;

    if (!ok)
        snprintf(g_update_error, sizeof(g_update_error), "no memory for %zu bytes", total);

    for (int i = 0; ok && i < MENU_PICTURE_TOTAL; ++i)
        if (MENU_PICTURES[i].zone == ZONE_UPDATED)
            ranges[count++] = { MENU_PICTURES[i].offset, MENU_PICTURES[i].size, g_update_data + g_update_at[i] };

    ok = ok && t7_zone_patch_read(MENU_ZONES[ZONE_UPDATED], UPDATE_PATH, ranges, count, g_update_error, sizeof(g_update_error));

    if (!ok)
    {
        log_warning("images", "Failed to load the menu pictures: %s", g_update_error);
        codx_free(g_update_data);
        g_update_data = nullptr;
    }

    __sync_synchronize();
    g_update_state = ok ? UPDATE_READY : UPDATE_FAILED;

    return nullptr;
}

static bool updated_bytes(const menu_picture_t& picture, uint8_t* out, char* error, size_t error_size)
{
    const uint64_t started = sceKernelGetProcessTime();

    while (g_update_state == UPDATE_RUNNING && sceKernelGetProcessTime() - started < UPDATE_WAIT_US)
        sceKernelUsleep(UPDATE_POLL_US);

    __sync_synchronize();

    if (g_update_state != UPDATE_READY)
    {
        snprintf(error, error_size, "%s", g_update_state == UPDATE_RUNNING ? "the update is still being rebuilt" : g_update_error[0] ? g_update_error : "the update was not rebuilt");
        return false;
    }

    memcpy(out, g_update_data + g_update_at[&picture - MENU_PICTURES], picture.size);
    return true;
}

static bool read_file(void* context, uint64_t offset, void* buffer, size_t size)
{
    uint8_t* const out = (uint8_t*)buffer;
    size_t done = 0;

    while (done < size)
    {
        const ssize_t got = sceKernelPread(*(int*)context, out + done, size - done, (off_t)(offset + done));

        if (got <= 0)
            return false;

        done += (size_t)got;
    }

    return true;
}

static bool streamed_bytes(const menu_picture_t& picture, uint8_t* out, char* error, size_t error_size)
{
    const char* const path = MENU_ZONES[ZONE_STREAMED];
    int fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);

    if (fd < 0)
    {
        snprintf(error, error_size, "%s cannot be opened", path);
        return false;
    }

    xpak_t xpak;
    xpak_entry_t entry;
    xpak_parts_t parts = {};
    bool ok = t7_xpak_open_scratch(&xpak, read_file, &fd, error, error_size);

    if (ok)
    {
        if (!t7_xpak_find(&xpak, picture.offset, &entry))
        {
            snprintf(error, error_size, "%s has no entry %016llx", path, (unsigned long long)picture.offset);
            ok = false;
        }
        else if (!t7_xpak_read_parts(&xpak, &entry, &parts, error, error_size))
            ok = false;
        else if (parts.size < picture.size)
        {
            snprintf(error, error_size, "%s entry %016llx holds %zu bytes, %u are needed", path, (unsigned long long)picture.offset, parts.size, picture.size);
            ok = false;
        }
        else
            memcpy(out, parts.data, picture.size);

        t7_xpak_free_parts(&parts);
        t7_xpak_close(&xpak);
    }

    sceKernelClose(fd);

    return ok;
}

void t7_menu_pictures_start()
{
    bool any = false;

    for (const menu_picture_t& picture : MENU_PICTURES)
        any = any || picture.zone == ZONE_UPDATED;

    if (!any || g_update_state != UPDATE_IDLE)
        return;

    g_update_state = UPDATE_RUNNING;

    ScePthread thread;

    if (!thread_start(&thread, update_thread, "codx_menu_update", UPDATE_STACK, true))
    {
        snprintf(g_update_error, sizeof(g_update_error), "%s", "the worker thread could not start");
        g_update_state = UPDATE_FAILED;
    }
}

static const menu_picture_t* find_picture(const char* name)
{
    if (!name || !*name)
        return nullptr;

    for (const menu_picture_t& picture : MENU_PICTURES)
        if (!strcmp(picture.name, name))
            return &picture;

    return nullptr;
}

static void set_error(char* error, size_t error_size, const char* format, ...) __attribute__((format(printf, 3, 4)));

static void set_error(char* error, size_t error_size, const char* format, ...)
{
    if (!error || !error_size)
        return;

    va_list arguments;
    va_start(arguments, format);
    vsnprintf(error, error_size, format, arguments);
    va_end(arguments);
}

static uint8_t select_channel(const uint8_t* texel, int select)
{
    if (select == SWIZZLE_ZERO)
        return 0;

    if (select == SWIZZLE_ONE)
        return 255;

    const int channel = select - SWIZZLE_FIRST_CHANNEL;

    return channel >= 0 && channel < 4 ? texel[channel] : 0;
}

static bool decode_picture(const menu_picture_t& picture, const uint8_t* tiled, uint8_t* rgba, int row_pitch)
{
    const int block_bytes = image_bc_block_bytes(picture.kind);
    const int blocks_wide = (picture.width + BLOCK_EDGE - 1) / BLOCK_EDGE;
    const int blocks_high = (picture.height + BLOCK_EDGE - 1) / BLOCK_EDGE;
    const int tiles_per_row = picture.pitch / BLOCK_EDGE / TILE_EDGE;
    int selects[4];

    for (int c = 0; c < 4; ++c)
        selects[c] = (picture.swizzle >> (3 * c)) & 7;

    for (int by = 0; by < blocks_high; ++by)
    {
        for (int bx = 0; bx < blocks_wide; ++bx)
        {
            const size_t at = ((size_t)((by / TILE_EDGE) * tiles_per_row + bx / TILE_EDGE) * TILE_BLOCKS + MORTON[(by % TILE_EDGE) * TILE_EDGE + bx % TILE_EDGE]) * (size_t)block_bytes;
            uint8_t texels[IMAGE_BC_PIXELS * 4];

            if (at + (size_t)block_bytes > picture.size || !image_bc_block(picture.kind, tiled + at, texels))
                return false;

            for (int i = 0; i < IMAGE_BC_PIXELS; ++i)
            {
                const int x = bx * BLOCK_EDGE + i % BLOCK_EDGE;
                const int y = by * BLOCK_EDGE + i / BLOCK_EDGE;

                if (x >= picture.width || y >= picture.height)
                    continue;

                uint8_t* const out = rgba + ((size_t)y * row_pitch + x) * 4;

                for (int c = 0; c < 4; ++c)
                    out[c] = select_channel(texels + i * 4, selects[c]);
            }
        }
    }

    return true;
}

static void resample(const uint8_t* source, int source_width, int source_height, uint8_t* pixels, int width, int height, int pitch)
{
    for (int y = 0; y < height; ++y)
    {
        const int top = (int)((int64_t)y * source_height / height);
        int bottom = (int)((int64_t)(y + 1) * source_height / height);

        bottom = bottom > top ? bottom : top + 1;

        for (int x = 0; x < width; ++x)
        {
            const int left = (int)((int64_t)x * source_width / width);
            int right = (int)((int64_t)(x + 1) * source_width / width);

            right = right > left ? right : left + 1;

            uint64_t weighted[3] = {};
            uint64_t plain[3] = {};
            uint64_t alpha = 0;
            uint64_t count = 0;

            for (int sy = top; sy < bottom; ++sy)
            {
                const uint8_t* const row = source + ((size_t)sy * source_width + left) * 4;

                for (int sx = 0; sx < right - left; ++sx)
                {
                    const uint8_t* const texel = row + sx * 4;

                    for (int c = 0; c < 3; ++c)
                    {
                        weighted[c] += (uint64_t)texel[c] * texel[3];
                        plain[c] += texel[c];
                    }

                    alpha += texel[3];
                    ++count;
                }
            }

            uint8_t* const out = pixels + ((size_t)y * pitch + x) * 4;

            for (int c = 0; c < 3; ++c)
                out[c] = (uint8_t)(alpha ? (weighted[c] + alpha / 2) / alpha : (plain[c] + count / 2) / count);

            out[3] = (uint8_t)((alpha + count / 2) / count);
        }
    }
}

static void* picture_alloc(size_t size)
{
    if (void* const pointer = codx_malloc(size))
        return pointer;

    return t7_zoneload_scratch_alloc(size);
}

static void picture_free(void* pointer)
{
    if (pointer && !t7_zoneload_scratch_free(pointer))
        codx_free(pointer);
}

bool t7_menu_picture_draw(const char* name, uint8_t* pixels, int width, int height, int pitch, char* error, size_t error_size)
{
    set_error(error, error_size, "%s", "");

    const menu_picture_t* const picture = find_picture(name);

    if (!picture || width <= 0 || height <= 0 || pitch < width)
        return false;

    const bool direct = width == picture->width && height == picture->height;
    uint8_t* const tiled = (uint8_t*)picture_alloc(picture->size);
    uint8_t* const rgba = direct ? pixels : (uint8_t*)picture_alloc((size_t)picture->width * picture->height * 4);
    char reason[MENU_PICTURE_ERROR] = {};
    bool ok = false;

    if (!tiled || !rgba)
        set_error(error, error_size, "no memory for %u + %u bytes", picture->size, direct ? 0u : (unsigned)picture->width * picture->height * 4);
    else if (picture->zone == ZONE_UPDATED    ? !updated_bytes(*picture, tiled, reason, sizeof(reason))
             : picture->zone == ZONE_STREAMED ? !streamed_bytes(*picture, tiled, reason, sizeof(reason))
                                              : !t7_zone_read_range(MENU_ZONES[picture->zone], picture->offset, picture->size, tiled, reason, sizeof(reason)))
        set_error(error, error_size, "%s", reason);
    else if (!decode_picture(*picture, tiled, rgba, direct ? pitch : picture->width))
        set_error(error, error_size, "the texture data does not decode as BC%d", picture->kind);
    else
    {
        if (!direct)
            resample(rgba, picture->width, picture->height, pixels, width, height, pitch);

        ok = true;
    }

    picture_free(tiled);

    if (!direct)
        picture_free(rgba);

    return ok;
}
