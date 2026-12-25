#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/asset_pools.hpp"

EMBED_FILE(t7_cursor_png, "source/data/T7/assets/pc/cursor.png");
EMBED_RODATA(t7_checkerboard_png, "source/data/T7/assets/checkerboard.png");
EMBED_RODATA(t7_watermelon_png, "source/data/T7/assets/t7_icon_blackmarket_promo_watermelon_small.png");

#define T7_ICONS(X) \
    X(mouse_left, "mousebuttonleft", 64, 128) \
    X(mouse_right, "mousebuttonright", 64, 128) \
    X(ad_new_decal, "t7_pc_ps_menu_ad_new_decal", 64, 64) \
    X(chang_decal, "t7_pc_ps_menu_chang_decal", 64, 64) \
    X(color_mixer, "t7_pc_ps_menu_color_mixer", 64, 64) \
    X(color_picker, "t7_pc_ps_menu_color_picker", 64, 64) \
    X(copy_layer, "t7_pc_ps_menu_copy_layer", 64, 64) \
    X(cut_layer, "t7_pc_ps_menu_cut_layer", 64, 64) \
    X(fixed_scale, "t7_pc_ps_menu_fixed_scale", 64, 64) \
    X(flip_image, "t7_pc_ps_menu_flip_image", 64, 64) \
    X(free_scale, "t7_pc_ps_menu_free_scale", 64, 64) \
    X(gradient, "t7_pc_ps_menu_gradient", 64, 64) \
    X(linear_gradient, "t7_pc_ps_menu_linear_gradient", 64, 64) \
    X(material_picker, "t7_pc_ps_menu_material_picker", 64, 64) \
    X(move_layer_down, "t7_pc_ps_menu_move_layer_down", 64, 64) \
    X(move_layer_up, "t7_pc_ps_menu_move_layer_up", 64, 64) \
    X(new_layer, "t7_pc_ps_menu_new_layer", 64, 64) \
    X(opacity, "t7_pc_ps_menu_opacity", 64, 64) \
    X(paste_layer, "t7_pc_ps_menu_paste_layer", 64, 64) \
    X(radial_gradient, "t7_pc_ps_menu_radial_gradient", 64, 64) \
    X(rotate, "t7_pc_ps_menu_rotate", 64, 64) \
    X(solid_mode, "t7_pc_ps_menu_solid_mode", 64, 64) \
    X(swatches, "t7_pc_ps_menu_swatches", 64, 64) \
    X(toggle_blend, "t7_pc_ps_menu_toggle_blend", 64, 64) \
    X(toggle_outline_fill, "t7_pc_ps_menu_toggle_outline_fill", 64, 64) \
    X(toggle_solid_fill, "t7_pc_ps_menu_toggle_solid_fill", 64, 64) \
    X(toggle_sticker, "t7_pc_ps_menu_toggle_sticker", 64, 64)

#define T7_ICON_EMBED(symbol, name, width, height) EMBED_FILE(t7_icon_##symbol, "source/data/T7/assets/pc/" name ".png");

T7_ICONS(T7_ICON_EMBED)

#define T7_GAME_PICTURES(X) \
    X(menu_camo_codxp, "menu_camo_codxp", 168, 168) \
    X(menu_camo_cwl_all, "menu_camo_cwl_all", 168, 168) \
    X(menu_camo_cwl_apotheon, "menu_camo_cwl_apotheon", 168, 168) \
    X(menu_camo_cwl_australia, "menu_camo_cwl_australia", 168, 168) \
    X(menu_camo_cwl_base, "menu_camo_cwl_base", 168, 168) \
    X(menu_camo_cwl_chiefs, "menu_camo_cwl_chiefs", 168, 168) \
    X(menu_camo_cwl_cloud9, "menu_camo_cwl_cloud9", 168, 168) \
    X(menu_camo_cwl_complexity, "menu_camo_cwl_complexity", 168, 168) \
    X(menu_camo_cwl_elevate, "menu_camo_cwl_elevate", 168, 168) \
    X(menu_camo_cwl_envyus, "menu_camo_cwl_envyus", 168, 168) \
    X(menu_camo_cwl_epsilon, "menu_camo_cwl_epsilon", 168, 168) \
    X(menu_camo_cwl_europe, "menu_camo_cwl_europe", 168, 168) \
    X(menu_camo_cwl_excellence, "menu_camo_cwl_excellence", 168, 168) \
    X(menu_camo_cwl_exertus, "menu_camo_cwl_exertus", 168, 168) \
    X(menu_camo_cwl_faze, "menu_camo_cwl_faze", 168, 168) \
    X(menu_camo_cwl_giants, "menu_camo_cwl_giants", 168, 168) \
    X(menu_camo_cwl_h2k, "menu_camo_cwl_h2k", 168, 168) \
    X(menu_camo_cwl_hypergames, "menu_camo_cwl_hypergames", 168, 168) \
    X(menu_camo_cwl_immunity, "menu_camo_cwl_immunity", 168, 168) \
    X(menu_camo_cwl_infused, "menu_camo_cwl_infused", 168, 168) \
    X(menu_camo_cwl_ldlc, "menu_camo_cwl_ldlc", 168, 168) \
    X(menu_camo_cwl_luminosity, "menu_camo_cwl_luminosity", 168, 168) \
    X(menu_camo_cwl_millenium, "menu_camo_cwl_millenium", 168, 168) \
    X(menu_camo_cwl_northamerica, "menu_camo_cwl_northamerica", 168, 168) \
    X(menu_camo_cwl_nv, "menu_camo_cwl_nv", 168, 168) \
    X(menu_camo_cwl_opticgaming, "menu_camo_cwl_opticgaming", 168, 168) \
    X(menu_camo_cwl_orbit, "menu_camo_cwl_orbit", 168, 168) \
    X(menu_camo_cwl_rise_nation, "menu_camo_cwl_rise_nation", 168, 168) \
    X(menu_camo_cwl_splyce, "menu_camo_cwl_splyce", 168, 168) \
    X(menu_camo_cwl_supremacy, "menu_camo_cwl_supremacy", 168, 168) \
    X(menu_camo_cwl_tainted_minds, "menu_camo_cwl_tainted_minds", 168, 168) \
    X(menu_camo_cwl_vitality, "menu_camo_cwl_vitality", 168, 168) \
    X(menu_camo_dlc3_pap_01, "menu_camo_dlc3_pap_01", 168, 168) \
    X(menu_camo_dlc3_pap_02, "menu_camo_dlc3_pap_02", 168, 168) \
    X(menu_camo_dlc3_pap_04, "menu_camo_dlc3_pap_04", 168, 168) \
    X(menu_camo_dlc3_pap_base, "menu_camo_dlc3_pap_base", 168, 168) \
    X(menu_camo_loot_contract_crystals, "menu_camo_loot_contract_crystals", 168, 168) \
    X(menu_camo_loot_contract_crystals_menu, "menu_camo_loot_contract_crystals_menu", 300, 204) \
    X(menu_camo_pap_dlc4_02, "menu_camo_pap_dlc4_02", 168, 168) \
    X(menu_camo_pap_dlc4_04, "menu_camo_pap_dlc4_04", 168, 168) \
    X(menu_camo_pap_island, "menu_camo_pap_island", 168, 168) \
    X(menu_camo_patricks_03, "menu_camo_patricks_03", 168, 168) \
    X(menu_camo_summertime_cherry_fiz, "menu_camo_summertime_cherry_fiz", 168, 168) \
    X(menu_camo_summertime_vip_bubbles, "menu_camo_summertime_vip_bubbles", 168, 168) \
    X(menu_camo_zm_dlc2_pap01, "menu_camo_zm_dlc2_pap01", 168, 168) \
    X(menu_camo_zm_dlc2_pap02, "menu_camo_zm_dlc2_pap02", 168, 168) \
    X(menu_camo_zm_dlc2_pap03, "menu_camo_zm_dlc2_pap03", 168, 168) \
    X(menu_camo_zm_dlc2_pap04, "menu_camo_zm_dlc2_pap04", 168, 168) \
    X(menu_camo_zm_dlc2_pap05, "menu_camo_zm_dlc2_pap05", 168, 168) \
    X(cac_icons_warning, "uie_cac_icons_warning", 64, 64) \
    X(cp_outline_upgrade, "uie_cp_outline_upgrade", 256, 256) \
    X(default_black_0_alpha_0, "uie_default_black_0_alpha_0", 8, 8) \
    X(img_t7_menu_cacselection_infoboxameterfill, "uie_img_t7_menu_cacselection_infoboxameterfill", 420, 24) \
    X(img_t7_menu_cacselection_plussymbol, "uie_img_t7_menu_cacselection_plussymbol", 16, 12) \
    X(img_t7_menu_welcome_icontokenxlarge, "uie_img_t7_menu_welcome_icontokenxlarge", 300, 300) \
    X(img_t7_menu_welcome_icontokenxlarge_cp, "uie_img_t7_menu_welcome_icontokenxlarge_cp", 300, 300) \
    X(menu_mp_star_rating, "uie_menu_mp_star_rating", 32, 32) \
    X(t7_cac_cp_upgrade0_icon, "uie_t7_cac_cp_upgrade0_icon", 64, 64) \
    X(t7_cac_cp_upgrade_icon, "uie_t7_cac_cp_upgrade_icon", 64, 64) \
    X(t7_cp_hud_enemytargetbw_glow, "uie_t7_cp_hud_enemytargetbw_glow", 256, 344) \
    X(t7_hud_cac_lock_64, "uie_t7_hud_cac_lock_64", 64, 64) \
    X(t7_hud_cac_warning_16, "uie_t7_hud_cac_warning_16", 16, 16) \
    X(t7_icon_pregame_warning, "uie_t7_icon_pregame_warning", 60, 48) \
    X(t7_link_cybercore_tree, "uie_t7_link_cybercore_tree", 32, 32) \
    X(t7_menu_cac_iconnewbanner, "uie_t7_menu_cac_iconnewbanner", 156, 36) \
    X(t7_menu_cac_icontoken, "uie_t7_menu_cac_icontoken", 72, 72) \
    X(t7_menu_cac_icontokenbox, "uie_t7_menu_cac_icontokenbox", 48, 48) \
    X(t7_menu_cac_weaponmeterfill, "uie_t7_menu_cac_weaponmeterfill", 348, 48) \
    X(t7_menu_cac_weaponmeterframe, "uie_t7_menu_cac_weaponmeterframe", 264, 60) \
    X(t7_menu_cac_weaponmeterside, "uie_t7_menu_cac_weaponmeterside", 48, 48) \
    X(t7_menu_cac_weaponstatsframe, "uie_t7_menu_cac_weaponstatsframe", 264, 132) \
    X(t7_menu_cacselection_icontokeninactivexl, "uie_t7_menu_cacselection_icontokeninactivexl", 300, 300) \
    X(t7_menu_cacselection_icontokeninactivexl_cp, "uie_t7_menu_cacselection_icontokeninactivexl_cp", 300, 300) \
    X(t7_menu_cacselection_personalizebutton, "uie_t7_menu_cacselection_personalizebutton", 24, 24) \
    X(t7_menu_cacselection_removebutton, "uie_t7_menu_cacselection_removebutton", 24, 24) \
    X(t7_menu_frontend_featuredlline, "uie_t7_menu_frontend_featuredlline", 12, 288) \
    X(t7_menu_gunsmith_arrow, "uie_t7_menu_gunsmith_arrow", 64, 64) \
    X(t7_mp_menu_cac_version5_backdrop720p, "uie_t7_mp_menu_cac_version5_backdrop720p", 640, 360) \
    X(pz_ability_hero_clone_available, "personalize_t7_hud_mp_ability_hero_clone_available", 168, 168) \
    X(pz_ability_hero_clone_unavailable, "personalize_t7_hud_mp_ability_hero_clone_unavailable", 168, 168) \
    X(pz_ability_hero_combatefficiency_available, "personalize_t7_hud_mp_ability_hero_combatefficiency_available", 168, 168) \
    X(pz_ability_hero_combatefficiency_unavailable, "personalize_t7_hud_mp_ability_hero_combatefficiency_unavailable", 168, 168) \
    X(pz_ability_hero_flashback_available, "personalize_t7_hud_mp_ability_hero_flashback_available", 168, 168) \
    X(pz_ability_hero_flashback_unavailable, "personalize_t7_hud_mp_ability_hero_flashback_unavailable", 168, 168) \
    X(pz_ability_hero_ironskin_available, "personalize_t7_hud_mp_ability_hero_ironskin_available", 168, 168) \
    X(pz_ability_hero_ironskin_unavailable, "personalize_t7_hud_mp_ability_hero_ironskin_unavailable", 168, 168) \
    X(pz_ability_hero_opticcamo_available, "personalize_t7_hud_mp_ability_hero_opticcamo_available", 168, 168) \
    X(pz_ability_hero_opticcamo_unavailable, "personalize_t7_hud_mp_ability_hero_opticcamo_unavailable", 168, 168) \
    X(pz_ability_hero_resurrect_available, "personalize_t7_hud_mp_ability_hero_resurrect_available", 168, 168) \
    X(pz_ability_hero_resurrect_unavailable, "personalize_t7_hud_mp_ability_hero_resurrect_unavailable", 168, 168) \
    X(pz_ability_hero_speedburst_available, "personalize_t7_hud_mp_ability_hero_speedburst_available", 168, 168) \
    X(pz_ability_hero_speedburst_unavailable, "personalize_t7_hud_mp_ability_hero_speedburst_unavailable", 168, 168) \
    X(pz_ability_hero_visionpulse_available, "personalize_t7_hud_mp_ability_hero_visionpulse_available", 168, 168) \
    X(pz_ability_hero_visionpulse_unavailable, "personalize_t7_hud_mp_ability_hero_visionpulse_unavailable", 168, 168) \
    X(pz_weapon_hero_annihilator_unavailable, "personalize_t7_hud_mp_weapon_hero_annihilator_unavailable", 168, 168) \
    X(pz_weapon_hero_armblade_unavailable, "personalize_t7_hud_mp_weapon_hero_armblade_unavailable", 168, 168) \
    X(pz_weapon_hero_bowlauncher_unavailable, "personalize_t7_hud_mp_weapon_hero_bowlauncher_unavailable", 168, 168) \
    X(pz_weapon_hero_chemgun_unavailable, "personalize_t7_hud_mp_weapon_hero_chemgun_unavailable", 168, 168) \
    X(pz_weapon_hero_gravityspikes_unavailable, "personalize_t7_hud_mp_weapon_hero_gravityspikes_unavailable", 168, 168) \
    X(pz_weapon_hero_lightninggun_unavailable, "personalize_t7_hud_mp_weapon_hero_lightninggun_unavailable", 168, 168) \
    X(pz_weapon_hero_minigun_unavailable, "personalize_t7_hud_mp_weapon_hero_minigun_unavailable", 168, 168) \
    X(pz_weapon_hero_pineapplegun_unavailable, "personalize_t7_hud_mp_weapon_hero_pineapplegun_unavailable", 168, 168) \
    X(t7_hud_hero_icon_filetype_details, "t7_hud_hero_icon_filetype_details", 64, 36) \
    X(t7_hud_hero_icon_filetype_text, "t7_hud_hero_icon_filetype_text", 64, 36) \
    X(t7_menu_choosespecialist_default_battery, "t7_menu_choosespecialist_default_battery", 92, 500) \
    X(t7_menu_choosespecialist_default_nomad, "t7_menu_choosespecialist_default_nomad", 92, 500) \
    X(t7_menu_choosespecialist_default_outrider, "t7_menu_choosespecialist_default_outrider", 92, 500) \
    X(t7_menu_choosespecialist_default_prophet, "t7_menu_choosespecialist_default_prophet", 92, 500) \
    X(t7_menu_choosespecialist_default_reaper, "t7_menu_choosespecialist_default_reaper", 92, 500) \
    X(t7_menu_choosespecialist_default_ruin, "t7_menu_choosespecialist_default_ruin", 92, 500) \
    X(t7_menu_choosespecialist_default_seraph, "t7_menu_choosespecialist_default_seraph", 92, 500) \
    X(t7_menu_choosespecialist_default_spectre, "t7_menu_choosespecialist_default_spectre", 92, 500) \
    X(t7_menu_mp_hero_background_enforcer, "t7_menu_mp_hero_background_enforcer", 642, 362) \
    X(t7_menu_mp_hero_background_reaper, "t7_menu_mp_hero_background_reaper", 642, 362) \
    X(t7_menu_mp_hero_background_spectre, "t7_menu_mp_hero_background_spectre", 408, 230) \
    X(t7_menu_mp_hero_background_trapper, "t7_menu_mp_hero_background_trapper", 408, 230) \
    X(t7_menu_mp_hero_background_with_enforcer, "t7_menu_mp_hero_background_with_enforcer", 642, 362) \
    X(t7_menu_mp_hero_background_with_grenadier, "t7_menu_mp_hero_background_with_grenadier", 642, 362) \
    X(t7_menu_mp_hero_background_with_mercenary, "t7_menu_mp_hero_background_with_mercenary", 642, 362) \
    X(t7_menu_mp_hero_background_with_outrider, "t7_menu_mp_hero_background_with_outrider", 642, 362) \
    X(t7_menu_mp_hero_background_with_reaper, "t7_menu_mp_hero_background_with_reaper", 642, 362) \
    X(t7_menu_mp_hero_background_with_spectre, "t7_menu_mp_hero_background_with_spectre", 642, 362) \
    X(t7_menu_mp_hero_background_with_technomancer, "t7_menu_mp_hero_background_with_technomancer", 642, 362) \
    X(t7_menu_mp_hero_background_with_trapper, "t7_menu_mp_hero_background_with_trapper", 642, 362) \
    X(img_t7_hud_mp_weapon_hero_orangering, "uie_img_t7_hud_mp_weapon_hero_orangering", 168, 168) \
    X(t7_hud_minimap_arrow, "uie_t7_hud_minimap_arrow", 32, 32) \
    X(t7_menu_mp_hero_mouse_hover_placeholder, "uie_t7_menu_mp_hero_mouse_hover_placeholder", 128, 128) \
    X(voice_on, "uie_voice_on", 64, 64) \
    X(pz_ability_hero_clone, "personalize_t7_hud_mp_ability_hero_clone", 234, 234) \
    X(pz_ability_hero_combatefficiency, "personalize_t7_hud_mp_ability_hero_combatefficiency", 234, 234) \
    X(pz_ability_hero_flashback, "personalize_t7_hud_mp_ability_hero_flashback", 234, 234) \
    X(pz_ability_hero_glitch_available, "personalize_t7_hud_mp_ability_hero_glitch_available", 168, 168) \
    X(pz_ability_hero_heat_wave, "personalize_t7_hud_mp_ability_hero_heat_wave", 234, 234) \
    X(pz_ability_hero_heat_wave_available, "personalize_t7_hud_mp_ability_hero_heat_wave_available", 168, 168) \
    X(pz_ability_hero_heat_wave_unavailable, "personalize_t7_hud_mp_ability_hero_heat_wave_unavailable", 168, 168) \
    X(pz_ability_hero_ironskin, "personalize_t7_hud_mp_ability_hero_ironskin", 234, 234) \
    X(pz_ability_hero_opticcamo, "personalize_t7_hud_mp_ability_hero_opticcamo", 234, 234) \
    X(pz_ability_hero_resurrect, "personalize_t7_hud_mp_ability_hero_resurrect", 234, 234) \
    X(pz_ability_hero_roulette, "personalize_t7_hud_mp_ability_hero_roulette", 234, 234) \
    X(pz_ability_hero_speedburst, "personalize_t7_hud_mp_ability_hero_speedburst", 234, 234) \
    X(pz_ability_hero_thief, "personalize_t7_hud_mp_ability_hero_thief", 234, 234) \
    X(pz_ability_hero_visionpulse, "personalize_t7_hud_mp_ability_hero_visionpulse", 234, 234) \
    X(pz_weapon_hero_annihilator, "personalize_t7_hud_mp_weapon_hero_annihilator", 234, 234) \
    X(pz_weapon_hero_armblade, "personalize_t7_hud_mp_weapon_hero_armblade", 234, 234) \
    X(pz_weapon_hero_bowlauncher, "personalize_t7_hud_mp_weapon_hero_bowlauncher", 234, 234) \
    X(pz_weapon_hero_chemgun, "personalize_t7_hud_mp_weapon_hero_chemgun", 234, 234) \
    X(pz_weapon_hero_flamethrower, "personalize_t7_hud_mp_weapon_hero_flamethrower", 234, 234) \
    X(pz_weapon_hero_flamethrower_unavailable, "personalize_t7_hud_mp_weapon_hero_flamethrower_unavailable", 168, 168) \
    X(pz_weapon_hero_gravityspikes, "personalize_t7_hud_mp_weapon_hero_gravityspikes", 234, 234) \
    X(pz_weapon_hero_lightninggun, "personalize_t7_hud_mp_weapon_hero_lightninggun", 234, 234) \
    X(pz_weapon_hero_minigun, "personalize_t7_hud_mp_weapon_hero_minigun", 234, 234) \
    X(pz_weapon_hero_pineapplegun, "personalize_t7_hud_mp_weapon_hero_pineapplegun", 234, 234) \
    X(t7_menu_choosespecialist_default_firebreak, "t7_menu_choosespecialist_default_firebreak", 92, 500) \
    X(t7_menu_hero_bio_headshot_firebreak, "t7_menu_hero_bio_headshot_firebreak", 276, 168) \
    X(t7_menu_hero_bio_headshot_nomad, "t7_menu_hero_bio_headshot_nomad", 276, 168) \
    X(t7_menu_hero_bio_headshot_outrider, "t7_menu_hero_bio_headshot_outrider", 276, 168) \
    X(t7_menu_hero_bio_headshot_reaper, "t7_menu_hero_bio_headshot_reaper", 276, 168) \
    X(t7_menu_hero_bio_headshot_seraph, "t7_menu_hero_bio_headshot_seraph", 276, 168) \
    X(t7_menu_hero_bio_headshot_unknown, "t7_menu_hero_bio_headshot_unknown", 276, 168) \
    X(t7_menu_mp_hero_background_firebreak, "t7_menu_mp_hero_background_firebreak", 408, 230) \
    X(t7_menu_mp_hero_background_with_firebreak, "t7_menu_mp_hero_background_with_firebreak", 408, 230) \
    X(t7_hud_hero_cardback_gradient, "uie_t7_hud_hero_cardback_gradient", 120, 120) \
    X(menu_camo_honeycomb, "menu_camo_honeycomb", 168, 168) \
    X(menu_camo_nightmare, "menu_camo_nightmare", 168, 168) \
    X(menu_camo_watermelon, "menu_camo_watermelon", 168, 168) \
    X(menu_camo_winter_soviet_blue, "menu_camo_winter_soviet_blue", 168, 168) \
    X(menu_camo_zmb_lucid_emissive, "menu_camo_zmb_lucid_emissive", 168, 168) \
    X(t7_blackmarket_promo_ribbon_center, "uie_t7_blackmarket_promo_ribbon_center", 168, 48) \
    X(t7_blackmarket_promo_ribbon_left, "uie_t7_blackmarket_promo_ribbon_left", 36, 48) \
    X(t7_blackmarket_promo_ribbon_right, "uie_t7_blackmarket_promo_ribbon_right", 36, 48) \
    X(t7_icon_blackmarket_lock_large, "uie_t7_icon_blackmarket_lock_large", 256, 256) \
    X(t7_icon_cac_bm_label, "uie_t7_icon_cac_bm_label", 228, 72) \
    X(t7_icon_contextual_purchase, "uie_t7_icon_contextual_purchase", 64, 64) \
    X(t7_icons_prestige_permanenttoken, "uie_t7_icons_prestige_permanenttoken", 64, 64) \
    X(t7_menu_cac_weaponmeterfill_2xp, "uie_t7_menu_cac_weaponmeterfill_2xp", 348, 48) \
    X(t7_menu_pattern_01, "uie_t7_menu_pattern_01", 64, 64) \
    X(t7_menu_zm_bgb_blueglow, "uie_t7_menu_zm_bgb_blueglow", 360, 360) \
    X(t7_menu_zm_bgb_greenglow, "uie_t7_menu_zm_bgb_greenglow", 360, 360) \
    X(t7_menu_zm_bgb_orangeglow, "uie_t7_menu_zm_bgb_orangeglow", 360, 360) \
    X(t7_menu_zm_bgb_purpleglow, "uie_t7_menu_zm_bgb_purpleglow", 360, 360) \
    X(t7_zombie_dlclabel_center, "uie_t7_zombie_dlclabel_center", 24, 60) \
    X(t7_zombie_dlclabel_center_greyscale, "uie_t7_zombie_dlclabel_center_greyscale", 24, 60) \
    X(t7_zombie_dlclabel_left, "uie_t7_zombie_dlclabel_left", 24, 60) \
    X(t7_zombie_dlclabel_left_greyscale, "uie_t7_zombie_dlclabel_left_greyscale", 24, 60) \
    X(t7_zombie_dlclabel_right, "uie_t7_zombie_dlclabel_right", 24, 60) \
    X(t7_zombie_dlclabel_right_greyscale, "uie_t7_zombie_dlclabel_right_greyscale", 24, 60) \
    X(t7_blackmarket_contracts_character_btn_bg_left, "uie_t7_blackmarket_contracts_character_btn_bg_left", 96, 60) \
    X(t7_blackmarket_contracts_character_btn_bg_right, "uie_t7_blackmarket_contracts_character_btn_bg_right", 24, 60) \
    X(t7_blackmarket_contracts_character_btn_center, "uie_t7_blackmarket_contracts_character_btn_center", 24, 60) \
    X(t7_blackmarket_specialist_bribe_label_left, "uie_t7_blackmarket_specialist_bribe_label_left", 60, 84) \
    X(t7_blackmarket_specialist_bribe_label_middle, "uie_t7_blackmarket_specialist_bribe_label_middle", 12, 84) \
    X(t7_blackmarket_specialist_bribe_label_right, "uie_t7_blackmarket_specialist_bribe_label_right", 48, 84) \
    X(t7_menu_cac_buttonboxlrgstrokemr, "uie_t7_menu_cac_buttonboxlrgstrokemr", 24, 120) \
    X(t7_menu_cp_datavault_topbottombarsfull, "uie_t7_menu_cp_datavault_topbottombarsfull", 24, 24) \
    X(t7_menu_frontend_blackmarket_breadcrumb_large, "uie_t7_menu_frontend_blackmarket_breadcrumb_large", 72, 72) \
    X(t7_menu_frontend_titlenumbrdrum, "uie_t7_menu_frontend_titlenumbrdrum", 228, 12) \
    X(t7_specialist_footer_btn_frame_back, "uie_t7_specialist_footer_btn_frame_back", 288, 120) \
    X(t7_specialist_footer_btn_frame_left, "uie_t7_specialist_footer_btn_frame_left", 336, 120) \
    X(t7_specialist_footer_btn_frame_right, "uie_t7_specialist_footer_btn_frame_right", 288, 120) \
    X(pz_ability_hero_thief_available, "personalize_t7_hud_mp_ability_hero_thief_available", 168, 168) \
    X(pz_ability_hero_thief_unavailable, "personalize_t7_hud_mp_ability_hero_thief_unavailable", 168, 168) \
    X(pz_weapon_hero_roulette_unavailable, "personalize_t7_hud_mp_weapon_hero_roulette_unavailable", 168, 168) \
    X(t7_hud_mp_ability_hero_combatefficiency_available_sm, "t7_hud_mp_ability_hero_combatefficiency_available_sm", 84, 84) \
    X(t7_menu_choosespecialist_default_blackmarket, "t7_menu_choosespecialist_default_blackmarket", 92, 500) \
    X(t7_menu_mp_hero_background_with_blackmarket, "t7_menu_mp_hero_background_with_blackmarket", 612, 376) \
    X(t7_icon_blackmarket_encryptedicon, "uie_t7_icon_blackmarket_encryptedicon", 96, 96) \
    X(t7_menu_frontend_titlenumbrdrlr, "uie_t7_menu_frontend_titlenumbrdrlr", 12, 12) \
    X(t7_menu_cp_datavault_focustab_highlightl, "uie_t7_menu_cp_datavault_focustab_highlightl", 24, 48) \
    X(t7_menu_cp_datavault_focustab_highlightcenter, "uie_t7_menu_cp_datavault_focustab_highlightcenter", 300, 48) \
    X(t7_menu_cp_datavault_focustab_tip, "uie_t7_menu_cp_datavault_focustab_tip", 24, 12) \
    X(t7_menu_cp_datavault_focustab_center, "uie_t7_menu_cp_datavault_focustab_center", 404, 12) \
    X(t7_menu_cp_datavault_focustab_tip2, "uie_t7_menu_cp_datavault_focustab_tip2", 24, 12) \
    X(menu_camo_cwl_mindfreak, "menu_camo_cwl_Mindfreak", 168, 168) \
    X(t7_menu_hero_bio_headshot_blackjack, "t7_menu_hero_bio_headshot_blackjack", 276, 168) \
    X(t7_hud_mp_notifications_xp_blue, "uie_t7_hud_mp_notifications_xp_blue", 72, 72)

using image_create_t = uint64_t (*)(uint64_t width, uint64_t height, uint64_t format, uint64_t flags, const char* name);
using find_asset_t = uint64_t (*)(uint64_t type, const char* name, uint64_t error_if_missing, uint64_t wait);
using draw_t = void (*)(uint8_t* pixels, int width, int height, int pitch);

static constexpr uint64_t IMAGE_ASSET_TYPE = 9;
static constexpr char STOCK_NAME[] = "$default";
static constexpr char MAP_PREVIEW_REQUEST[] = "codx_map_preview";
static constexpr char MAP_LOADING_REQUEST[] = "codx_map_loading";
static constexpr char MAP_PREVIEW_PREFIX[] = "codx_map_preview_";
static constexpr char MAP_LOADING_PREFIX[] = "codx_map_loading_";
static constexpr char MAP_FOLDER[] = "maps";
static constexpr char PREVIEW_FILE[] = "previewimage.png";
static constexpr char LOADING_FILE[] = "loadingimage.png";
static constexpr size_t MAP_TOKEN_MAX = 40;
static constexpr int MAP_SLOTS_MAX = 48;
static constexpr int MAP_IMAGES_LIVE = 12;
static constexpr int SWEEP_EVERY_FRAMES = 15;
static constexpr int SWEEP_KNOWN_MAX = 512;
static constexpr size_t STOCK_PREVIEW_BYTES = 3825;
static constexpr size_t STOCK_LOADING_BYTES = 11303;
static constexpr size_t PICTURE_FILE_MAX = 48u * 1024 * 1024;
static constexpr size_t PATH_MAX_LENGTH = 320;
static_assert(sizeof(MAP_PREVIEW_PREFIX) == sizeof(MAP_LOADING_PREFIX), "the two map picture prefixes must be the same length");
static constexpr char MISSING_PROBE_A[] = "codx_missing_image_a";
static constexpr char MISSING_PROBE_B[] = "codx_missing_image_b";
static constexpr char SOLID_WHITE[] = "white";
static constexpr int PIXEL_FORMAT = 0x14;
static constexpr int IMAGE_FLAGS = 4;
static constexpr int CHECKER_SIZE = 512;
static constexpr int MAP_COLUMNS = 20;
static constexpr int MAP_ROWS = 11;
static constexpr int PREVIEW_WIDTH = 640;
static constexpr int PREVIEW_HEIGHT = 352;
static constexpr int LOADING_WIDTH = 960;
static constexpr int LOADING_HEIGHT = 544;
static constexpr int ICON_SIZE = 64;
static constexpr int LOGO_MOTD_WIDTH = 512;
static constexpr int LOGO_MOTD_HEIGHT = 512;
static constexpr int CLEAR_SIZE = 8;
static constexpr char CLEAR_REQUEST[] = "codx_clear";
static constexpr char BADGE_PART[] = "dlclabel";
static const char* const CLEAR_NAMES[] = { "blacktransparent_sm", "uie_t7_menu_cac_characterboxfull" };
static constexpr int CURSOR_SOURCE_SIZE = 32;
static constexpr int MAX_ELEMENTS = 0x4E20;
static constexpr uint64_t GPU_HEAP_SPAN = 16777224;
static constexpr size_t NAME_COMPARE = 63;
static constexpr size_t ARGUMENT_LENGTH_MAX = 256;
static constexpr int STAMP_SAMPLES = 8;
static constexpr uint64_t STAMP_BASIS = 1469598103934665603ull;
static constexpr uint64_t STAMP_PRIME = 1099511628211ull;

static constexpr size_t IMAGE_TEXTURE_REGS = 168;
static constexpr size_t IMAGE_WIDTH = 238;
static constexpr size_t IMAGE_HEIGHT = 240;
static constexpr size_t IMAGE_STREAMED = 250;
static constexpr size_t IMAGE_PIXELS = 256;
static constexpr size_t IMAGE_PIXEL_BYTES = 272;

static constexpr size_t SLOT_NAME = 304;
static constexpr size_t SLOT_IN_USE = 368;
static constexpr size_t SLOT_RELEASED = 384;

static constexpr size_t ELEMENT_STRIDE = 408;
static constexpr size_t ELEMENT_FLAGS = 16;
static constexpr size_t ELEMENT_IMAGE = 208;
static constexpr size_t ELEMENT_STREAMING = 216;
static constexpr size_t ELEMENT_UPDATE = 272;

struct picture_t
{
    const char*    request;
    const char*    made;
    int            width;
    int            height;
    draw_t         draw;
    uint64_t       image;
    const char*    file;
    const uint8_t* png;
    const uint8_t* png_end;
    uint8_t*       pixels;
    int            pitch;
    uint64_t       stamp;
    bool           web = false;
};

struct map_slot_t
{
    bool      used;
    uint32_t  used_at;
    char      request[96];
    char      made[64];
    char      path[PATH_MAX_LENGTH];
    picture_t picture;
};

struct web_slot_t
{
    char      request[64];
    char      made[32];
    uint32_t  used_at;
    picture_t picture;
};

static void* RegisterImage_s = nullptr;
static void* setImage_s = nullptr;
static void* Rank_GetRankIconName_s = nullptr;

static constexpr int REPLACED_LOGGED_MAX = 400;

static uintptr_t g_base = 0;
static uint64_t g_missing[2] = {};
static uint64_t g_white = 0;
static bool g_missing_known = false;

static constexpr size_t IMAGE_HEADER_BYTES = 0x130;
static constexpr int PLACEHOLDER_SLOTS = 1024;
static constexpr size_t PLACEHOLDER_NAME_MAX = 96;

struct placeholder_t
{
    uint64_t   image;
    picture_t* picture;
};

static int g_name_offset = -1;
static placeholder_t g_placeholders[PLACEHOLDER_SLOTS] = {};
static int g_placeholder_count = 0;
static int g_replaced_logged = 0;
static uint32_t g_replaced_names[REPLACED_LOGGED_MAX] = {};
static map_slot_t g_map_slots[MAP_SLOTS_MAX] = {};

static constexpr int WEB_SLOTS_MAX = 32;
static constexpr char WEB_BLANK_REQUEST[] = "codx_web_blank";
static constexpr uint32_t WEB_BLANK_COLOR = 0xFF1A1614;
static web_slot_t g_web_slots[WEB_SLOTS_MAX] = {};
static uint32_t g_web_made = 0;

struct retired_t
{
    uint64_t   image;
    picture_t* picture;
};

static constexpr int RETIRED_MAX = 256;
static retired_t g_retired[RETIRED_MAX] = {};
static int g_retired_next = 0;

static constexpr size_t MAP_NAME_SEEN = 64;
static char g_map_seen[MAP_NAME_SEEN] = {};
static uint32_t g_map_use = 0;
static int g_sweep_frames = 0;

static void draw_cursor(uint8_t* pixels, int width, int height, int pitch)
{
    uint32_t source[CURSOR_SOURCE_SIZE * CURSOR_SOURCE_SIZE];
    png_image_t image;
    const char* error = nullptr;

    memset(pixels, 0, (size_t)pitch * 4 * (size_t)height);

    if (!png_open(t7_cursor_png, (size_t)(t7_cursor_png_end - t7_cursor_png), &image, &error) || image.width != CURSOR_SOURCE_SIZE || image.height != CURSOR_SOURCE_SIZE || !png_scale(image, (uint8_t*)source, CURSOR_SOURCE_SIZE, CURSOR_SOURCE_SIZE, sizeof(uint32_t) * CURSOR_SOURCE_SIZE, &error))
    {
        log_warning("images", "The cursor picture could not be read: %s", error ? error : "wrong size");
        return;
    }

    image_draw_scaled(source, CURSOR_SOURCE_SIZE, CURSOR_SOURCE_SIZE, pixels, width, height, pitch);
}

static void draw_clear(uint8_t* pixels, int width, int height, int pitch)
{
    (void)width;
    memset(pixels, 0, (size_t)pitch * 4 * (size_t)height);
}

static void draw_web_blank(uint8_t* pixels, int width, int height, int pitch)
{
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            ((uint32_t*)pixels)[y * pitch + x] = WEB_BLANK_COLOR;
}

static void draw_map_board(uint8_t* pixels, int width, int height, int pitch)
{
    image_draw_cells(pixels, width, height, pitch, MAP_COLUMNS, MAP_ROWS);
}

#define T7_ICON_PICTURE(symbol, name, width, height) { name, "codx_pc_" #symbol, width, height, nullptr, 0, nullptr, t7_icon_##symbol, t7_icon_##symbol##_end, nullptr, 0, 0 },

static picture_t g_pictures[] = {
    { STOCK_NAME, "codx_default", CHECKER_SIZE, CHECKER_SIZE, nullptr, 0, nullptr, t7_checkerboard_png, t7_checkerboard_png_end, nullptr, 0, 0 },
    { MAP_PREVIEW_REQUEST, "codx_map_preview_board", PREVIEW_WIDTH, PREVIEW_HEIGHT, draw_map_board, 0, nullptr, nullptr, nullptr, nullptr, 0, 0 },
    { MAP_LOADING_REQUEST, "codx_map_loading_board", LOADING_WIDTH, LOADING_HEIGHT, draw_map_board, 0, nullptr, nullptr, nullptr, nullptr, 0, 0 },
    { "uie_t7_icon_serverbrowser_protected", "codx_icon_protected", ICON_SIZE, ICON_SIZE, image_draw_lock, 0, nullptr, nullptr, nullptr, nullptr, 0, 0 },
    { "uie_t7_icon_serverbrowser_dedicated", "codx_icon_dedicated", ICON_SIZE, ICON_SIZE, image_draw_server, 0, nullptr, nullptr, nullptr, nullptr, 0, 0 },
    { "uie_t7_icon_serverbrowser_ranked", "codx_icon_ranked", ICON_SIZE, ICON_SIZE, image_draw_rank, 0, nullptr, nullptr, nullptr, nullptr, 0, 0 },
    { "uie_t7_icon_serverbrowser_skull", "codx_icon_skull", ICON_SIZE, ICON_SIZE, image_draw_skull, 0, nullptr, nullptr, nullptr, nullptr, 0, 0 },
    { "codx_cursor", "codx_cursor_image", ICON_SIZE, ICON_SIZE, draw_cursor, 0, nullptr, nullptr, nullptr, nullptr, 0, 0 },
    { "codx_clear", "codx_clear_image", CLEAR_SIZE, CLEAR_SIZE, draw_clear, 0, nullptr, nullptr, nullptr, nullptr, 0, 0 },
    { WEB_BLANK_REQUEST, "codx_web_blank_image", CLEAR_SIZE, CLEAR_SIZE, draw_web_blank, 0, nullptr, nullptr, nullptr, nullptr, 0, 0 },
    { "codx_logo_motd", "codx_logo_motd_image", LOGO_MOTD_WIDTH, LOGO_MOTD_HEIGHT, nullptr, 0, nullptr, codx_logo_png, codx_logo_png_end, nullptr, 0, 0 },
    T7_ICONS(T7_ICON_PICTURE)
};

#define T7_GAME_PICTURE(symbol, name, width, height) { name, "cxp_" #symbol, width, height, draw_map_board, 0, nullptr, nullptr, nullptr, nullptr, 0, 0 },

static picture_t g_pc_pictures[] = {
    T7_GAME_PICTURES(T7_GAME_PICTURE)
    { "t7_icon_blackmarket_promo_watermelon_small", "cxp_t7_icon_blackmarket_promo_watermelon_small", 256, 256, draw_map_board, 0, nullptr, t7_watermelon_png, t7_watermelon_png_end, nullptr, 0, 0 },
};

static uint8_t* pixel_memory(uint64_t image)
{
    uint64_t pixels = *(uint64_t*)(image + IMAGE_PIXELS);

    if (pixels == (uint64_t)-1)
        return nullptr;

    const uint64_t heap = *(uint64_t*)(g_base + t7_addr::images::gpuHeap);

    if (heap && pixels >= heap && pixels < heap + GPU_HEAP_SPAN)
    {
        const uint64_t index = (*(uint64_t*)(pixels + 8) >> 2) & 0x7FFFFFFF;
        pixels = index ? 16 * index + *(uint64_t*)(*(uint64_t*)(g_base + t7_addr::images::gpuHeapTable) + 8) - 16 : 0;
    }

    return (uint8_t*)pixels;
}

static void release_image(uint64_t image)
{
    *(uint8_t*)(image + SLOT_NAME) = 0;
    *(uint8_t*)(image + SLOT_IN_USE) = 0;
    *(uint64_t*)(image + SLOT_RELEASED) = *(uint64_t*)(g_base + t7_addr::images::imageFrame) + 3;
}

static uint64_t pixel_stamp(const uint8_t* pixels, int width, int height, int pitch)
{
    uint64_t hash = STAMP_BASIS;

    for (int y = 0; y < STAMP_SAMPLES; ++y)
    {
        const int row = (height - 1) * y / (STAMP_SAMPLES - 1);

        for (int x = 0; x < STAMP_SAMPLES; ++x)
        {
            const int column = (width - 1) * x / (STAMP_SAMPLES - 1);

            hash = (hash ^ *(const uint32_t*)(pixels + 4 * ((size_t)row * (size_t)pitch + (size_t)column))) * STAMP_PRIME;
        }
    }

    return hash;
}

static uint64_t make_image(picture_t& picture)
{
    const uint64_t image = ((image_create_t)(g_base + t7_addr::images::Image_CreateDynamic))((uint64_t)picture.width, (uint64_t)picture.height, PIXEL_FORMAT, IMAGE_FLAGS, picture.made);

    if (!image)
        return 0;

    const uint32_t reg4 = *(uint32_t*)(image + IMAGE_TEXTURE_REGS + 16);
    const int pitch = (int)((reg4 >> 13) & 0x3FFF) + 1;
    const uint32_t bytes = *(uint32_t*)(image + IMAGE_PIXEL_BYTES);
    uint8_t* const pixels = pixel_memory(image);
    const int width = *(uint16_t*)(image + IMAGE_WIDTH);
    const int height = *(uint16_t*)(image + IMAGE_HEIGHT);

    if (!pixels || width != picture.width || height != picture.height || pitch < width || pitch > width + 64 || (uint64_t)pitch * 4 * (uint64_t)height > bytes)
    {
        release_image(image);
        return 0;
    }

    if (picture.web)
    {
        if (!t7_workshop_picture_draw(picture.request, pixels, picture.width, picture.height, pitch))
            draw_web_blank(pixels, picture.width, picture.height, pitch);

        picture.pixels = pixels;
        picture.pitch = pitch;
        picture.stamp = pixel_stamp(pixels, picture.width, picture.height, pitch);

        return image;
    }

    char game_error[MENU_PICTURE_ERROR] = {};
    const bool from_game = t7_menu_picture_draw(picture.request, pixels, picture.width, picture.height, pitch, game_error, sizeof(game_error));

    if (from_game)
    {
        picture.pixels = pixels;
        picture.pitch = pitch;
        picture.stamp = pixel_stamp(pixels, picture.width, picture.height, pitch);

        return image;
    }

    if (picture.png)
    {
        png_image_t source;
        const char* error = nullptr;

        if (!png_open(picture.png, (size_t)(picture.png_end - picture.png), &source, &error) || !image_draw_fit(source, pixels, picture.width, picture.height, pitch))
        {
            log_warning("images", "Failed to load image %s: %s", picture.request, error ? error : "out of memory");
            release_image(image);
            return 0;
        }
    }
    else if (!picture.file || !image_draw_file(picture.file, PICTURE_FILE_MAX, pixels, picture.width, picture.height, pitch))
    {
        if (picture.file)
            log_warning("images", "Failed to load image %s", picture.file);

        if (game_error[0])
            log_warning("images", "Failed to load image %s: %s", picture.request, game_error);

        picture.draw(pixels, picture.width, picture.height, pitch);
    }

    picture.pixels = pixels;
    picture.pitch = pitch;
    picture.stamp = pixel_stamp(pixels, picture.width, picture.height, pitch);

    return image;
}

static bool still_ours(const picture_t& picture)
{
    return picture.image && *(uint8_t*)(picture.image + SLOT_IN_USE) && !strncmp((const char*)(picture.image + SLOT_NAME), picture.made, NAME_COMPARE);
}

static bool pixels_intact(const picture_t& picture)
{
    return picture.pixels && pixel_memory(picture.image) == picture.pixels &&
           pixel_stamp(picture.pixels, picture.width, picture.height, picture.pitch) == picture.stamp;
}

static void retire(picture_t& picture)
{
    if (!picture.image)
        return;

    g_retired[g_retired_next] = { picture.image, &picture };
    g_retired_next = (g_retired_next + 1) % RETIRED_MAX;
}

static map_slot_t* slot_of(const picture_t& picture)
{
    for (map_slot_t& slot : g_map_slots)
        if (slot.used && &slot.picture == &picture)
            return &slot;

    return nullptr;
}

static void make_room(const picture_t& picture)
{
    if (!slot_of(picture))
        return;

    for (;;)
    {
        int live = 0;
        map_slot_t* oldest = nullptr;

        for (map_slot_t& slot : g_map_slots)
        {
            if (!slot.used || &slot.picture == &picture || !slot.picture.file || !still_ours(slot.picture))
                continue;

            ++live;

            if (!oldest || slot.used_at < oldest->used_at)
                oldest = &slot;
        }

        if (live < MAP_IMAGES_LIVE || !oldest)
            return;

        retire(oldest->picture);
        release_image(oldest->picture.image);
        oldest->picture.image = 0;
        oldest->picture.pixels = nullptr;
    }
}

static uint64_t image_of(picture_t& picture)
{
    if (still_ours(picture) && !pixels_intact(picture))
    {
        release_image(picture.image);
        retire(picture);
        picture.image = 0;
    }

    if (!still_ours(picture))
    {
        retire(picture);
        make_room(picture);
        picture.image = make_image(picture);
    }

    return picture.image;
}

static picture_t* static_picture(const char* name)
{
    for (picture_t& picture : g_pictures)
        if (!strcmp(picture.request, name))
            return &picture;

    return nullptr;
}

static bool map_token(const char* text)
{
    size_t length = 0;

    while (text[length])
    {
        const char c = text[length];

        if (length >= MAP_TOKEN_MAX || !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
            return false;

        ++length;
    }

    return length > 0;
}

static bool find_map_file(const char* map, const char* file, char* out, size_t size)
{
    char leaf[PATH_MAX_LENGTH];

    out[0] = 0;

    if (snprintf(leaf, sizeof(leaf), "%s/%s/%s", MAP_FOLDER, map, file) < (int)sizeof(leaf) && sandbox_title_file(leaf, out, size))
        return true;

    return t7_usermaps_picture(map, file, out, size);
}

static picture_t* map_picture(const char* name)
{
    const bool loading = !strncmp(name, MAP_LOADING_PREFIX, sizeof(MAP_LOADING_PREFIX) - 1);

    if (!loading && strncmp(name, MAP_PREVIEW_PREFIX, sizeof(MAP_PREVIEW_PREFIX) - 1))
        return nullptr;

    picture_t* const generic = static_picture(loading ? MAP_LOADING_REQUEST : MAP_PREVIEW_REQUEST);
    const char* const map = name + sizeof(MAP_PREVIEW_PREFIX) - 1;

    if (!map_token(map))
        return generic;

    map_slot_t* slot = nullptr;

    for (map_slot_t& candidate : g_map_slots)
    {
        if (candidate.used && !strcmp(candidate.request, name))
        {
            candidate.used_at = ++g_map_use;
            return candidate.picture.file ? &candidate.picture : generic;
        }

        if (!candidate.used && !slot)
            slot = &candidate;
    }

    if (!slot)
        return generic;

    uint64_t bytes = 0;
    bool found = find_map_file(map, loading ? LOADING_FILE : PREVIEW_FILE, slot->path, sizeof(slot->path)) && file_size(slot->path, &bytes);
    bool stock = found && bytes == (loading ? STOCK_LOADING_BYTES : STOCK_PREVIEW_BYTES);

    if (!found || stock)
    {
        char path[sizeof(slot->path)];
        uint64_t other_bytes = 0;

        if (find_map_file(map, loading ? PREVIEW_FILE : LOADING_FILE, path, sizeof(path)) && file_size(path, &other_bytes) &&
            other_bytes != (loading ? STOCK_PREVIEW_BYTES : STOCK_LOADING_BYTES))
        {
            snprintf(slot->path, sizeof(slot->path), "%s", path);
            found = true;
            stock = false;
        }
    }

    slot->used = true;
    slot->used_at = ++g_map_use;
    snprintf(slot->request, sizeof(slot->request), "%s", name);
    snprintf(slot->made, sizeof(slot->made), "cx%c_%s", loading ? 'l' : 'p', map);

    slot->picture = { slot->request, slot->made, loading ? LOADING_WIDTH : PREVIEW_WIDTH, loading ? LOADING_HEIGHT : PREVIEW_HEIGHT, draw_map_board, 0, found && !stock ? slot->path : nullptr, nullptr, nullptr, nullptr, 0, 0 };

    return slot->picture.file ? &slot->picture : generic;
}

static void forget_picture(picture_t& picture);

static picture_t* web_picture(const char* name)
{
    int width = 0;
    int height = 0;
    web_slot_t* slot = nullptr;

    if (strncmp(name, T7_WORKSHOP_PICTURE, sizeof(T7_WORKSHOP_PICTURE) - 1))
        return nullptr;

    if (strlen(name) >= sizeof(slot->request) || !t7_workshop_picture_size(name, &width, &height))
        return static_picture(WEB_BLANK_REQUEST);

    for (web_slot_t& candidate : g_web_slots)
    {
        if (!strcmp(candidate.request, name))
        {
            candidate.used_at = ++g_map_use;
            return &candidate.picture;
        }

        if (!slot || (slot->request[0] && (!candidate.request[0] || candidate.used_at < slot->used_at)))
            slot = &candidate;
    }

    if (slot->request[0])
        forget_picture(slot->picture);

    for (retired_t& old : g_retired)
        if (old.picture == &slot->picture)
            old = {};

    slot->used_at = ++g_map_use;
    str_copy(slot->request, sizeof(slot->request), name);
    snprintf(slot->made, sizeof(slot->made), "cxw_%u", ++g_web_made);
    slot->picture = { slot->request, slot->made, width, height, draw_web_blank, 0, nullptr, nullptr, nullptr, nullptr, 0, 0 };
    slot->picture.web = true;

    return &slot->picture;
}

static bool is_missing_image(uint64_t image);

static constexpr const char* CAMPAIGN_PRESTIGE_ICONS[] = {
    "t6_icon_rank_mp_prestige_01_lrg", "t6_icon_rank_mp_prestige_02_lrg", "t6_icon_rank_mp_prestige_03_lrg",
    "t6_icon_rank_mp_prestige_04_lrg", "t6_icon_rank_mp_prestige_05_lrg", "t6_icon_rank_mp_prestige_06_lrg",
    "t6_icon_rank_mp_prestige_07_lrg", "t6_icon_rank_mp_prestige_08_lrg", "t6_icon_rank_mp_prestige_09_lrg",
    "t6_icon_rank_mp_prestige_10_lrg", "t6_icon_rank_mp_prestige_11_lrg", "t5_icon_rank_mp_prestige_08_lrg",
    "t5_icon_rank_mp_prestige_13_lrg", "t5_icon_rank_mp_prestige_06_lrg", "t5_icon_rank_mp_prestige_14_lrg"
};
static constexpr char CAMPAIGN_PRESTIGE_FORMAT[] = "rank_prestige%2d_lrg%n";

static uint64_t campaign_prestige_icon(const char* name)
{
    int number = 0;
    int used = 0;

    if (sscanf(name, CAMPAIGN_PRESTIGE_FORMAT, &number, &used) != 1 || name[used] || strlen(name) != sizeof("rank_prestige00_lrg") - 1)
        return 0;

    if (number < 1 || number > (int)(sizeof(CAMPAIGN_PRESTIGE_ICONS) / sizeof(CAMPAIGN_PRESTIGE_ICONS[0])))
        return 0;

    const char* const target = CAMPAIGN_PRESTIGE_ICONS[number - 1];
    const find_asset_t find = (find_asset_t)(g_base + t7_addr::assets::DB_FindXAssetHeader);
    const uint64_t image = find(IMAGE_ASSET_TYPE, target, 0, 0);

    if (!image || is_missing_image(image))
        return 0;

    return image;
}

static constexpr char LARGE_SUFFIX[] = "_lrg";
static constexpr size_t SMALL_NAME_MAX = 96;

static uint64_t small_rank_icon(const char* name)
{
    const size_t length = strlen(name);
    const size_t suffix = sizeof(LARGE_SUFFIX) - 1;

    if (length <= suffix || length - suffix >= SMALL_NAME_MAX || strcmp(name + length - suffix, LARGE_SUFFIX))
        return 0;

    if (!strstr(name, "rank") || !strstr(name, "prestige"))
        return 0;

    char small[SMALL_NAME_MAX];
    memcpy(small, name, length - suffix);
    small[length - suffix] = 0;

    const find_asset_t find = (find_asset_t)(g_base + t7_addr::assets::DB_FindXAssetHeader);
    const uint64_t image = find(IMAGE_ASSET_TYPE, small, 0, 0);

    if (!image || is_missing_image(image))
        return 0;

    return image;
}

static picture_t* pc_picture(const char* name);

static constexpr char MENU_SUFFIX[] = "_menu";

static uint64_t menu_base_icon(const char* name)
{
    const size_t length = strlen(name);
    const size_t suffix = sizeof(MENU_SUFFIX) - 1;

    if (length <= suffix || length - suffix >= SMALL_NAME_MAX || strcmp(name + length - suffix, MENU_SUFFIX))
        return 0;

    char base[SMALL_NAME_MAX];
    memcpy(base, name, length - suffix);
    base[length - suffix] = 0;

    uint64_t image = 0;

    if (picture_t* const picture = pc_picture(base))
        image = image_of(*picture);

    if (!image)
    {
        const find_asset_t find = (find_asset_t)(g_base + t7_addr::assets::DB_FindXAssetHeader);
        const uint64_t found = find(IMAGE_ASSET_TYPE, base, 0, 0);

        if (found && !is_missing_image(found))
            image = found;
    }

    return image;
}

static picture_t* pc_picture(const char* name)
{
    for (picture_t& picture : g_pc_pictures)
        if (!strcasecmp(picture.request, name))
            return &picture;

    return nullptr;
}

static constexpr const char* FORCED_PC_PICTURES[] = { "t7_icon_blackmarket_promo_watermelon_small" };

static picture_t* forced_picture(const char* name)
{
    for (const char* const forced : FORCED_PC_PICTURES)
        if (!strcasecmp(forced, name))
            return pc_picture(name);

    return nullptr;
}

static picture_t* picture_for_request(const char* name)
{
    if (picture_t* const forced = forced_picture(name))
        return forced;

    if (picture_t* const web = web_picture(name))
        return web;

    picture_t* const picture = static_picture(name);

    return picture ? picture : map_picture(name);
}

static picture_t* picture_by_image(uint64_t image)
{
    if (!image)
        return nullptr;

    for (picture_t& picture : g_pictures)
        if (picture.image == image)
            return &picture;

    for (picture_t& picture : g_pc_pictures)
        if (picture.image == image)
            return &picture;

    for (map_slot_t& slot : g_map_slots)
        if (slot.used && slot.picture.image == image)
            return &slot.picture;

    for (web_slot_t& slot : g_web_slots)
        if (slot.request[0] && slot.picture.image == image)
            return &slot.picture;

    for (const retired_t& old : g_retired)
        if (old.image == image && old.picture)
        {
            const char* const name = (const char*)(image + SLOT_NAME);

            if (!*name || !strncmp(name, old.picture->made, NAME_COMPARE))
                return old.picture;
        }

    return nullptr;
}

static bool is_picture(uint64_t image)
{
    return picture_by_image(image) != nullptr;
}

static bool span_readable(uint64_t address, size_t size)
{
    return address && readable(address, 1) && readable(address + size - 1, 1);
}

static void learn_name_offset(uint64_t image, const char* name)
{
    if (g_name_offset >= 0 || !image || !name || !*name || !span_readable(image, IMAGE_HEADER_BYTES))
        return;

    const size_t length = strlen(name) + 1;

    for (size_t offset = 0; offset + sizeof(uint64_t) <= IMAGE_HEADER_BYTES; offset += sizeof(uint64_t))
    {
        const uint64_t text = *(const uint64_t*)(image + offset);

        if (span_readable(text, length) && !memcmp((const void*)text, name, length))
        {
            g_name_offset = (int)offset;
            return;
        }
    }
}

static void learn_missing()
{
    if (g_missing_known)
        return;

    g_missing_known = true;

    const find_asset_t find = (find_asset_t)(g_base + t7_addr::assets::DB_FindXAssetHeader);

    g_missing[0] = find(IMAGE_ASSET_TYPE, MISSING_PROBE_A, 1, 0);
    g_missing[1] = find(IMAGE_ASSET_TYPE, MISSING_PROBE_B, 1, 0);
    g_white = find(IMAGE_ASSET_TYPE, "$white", 1, 0);

    learn_name_offset(g_missing[0], MISSING_PROBE_A);
}

static picture_t* placeholder_picture(uint64_t image)
{
    if (g_name_offset < 0)
        return nullptr;

    size_t slot = (size_t)(image >> 4) & (PLACEHOLDER_SLOTS - 1);

    for (int probe = 0; probe < PLACEHOLDER_SLOTS; ++probe, slot = (slot + 1) & (PLACEHOLDER_SLOTS - 1))
    {
        placeholder_t& entry = g_placeholders[slot];

        if (entry.image == image)
            return entry.picture;

        if (entry.image)
            continue;

        if (g_placeholder_count >= PLACEHOLDER_SLOTS * 3 / 4)
            return nullptr;

        picture_t* picture = nullptr;

        if (span_readable(image, IMAGE_HEADER_BYTES) && is_missing_image(image))
        {
            const uint64_t text = *(const uint64_t*)(image + (size_t)g_name_offset);

            if (span_readable(text, PLACEHOLDER_NAME_MAX))
            {
                char name[PLACEHOLDER_NAME_MAX];
                snprintf(name, sizeof(name), "%.*s", (int)(PLACEHOLDER_NAME_MAX - 1), (const char*)text);
                picture = pc_picture(name);
            }
        }

        entry.image = image;
        entry.picture = picture;
        ++g_placeholder_count;

        return picture;
    }

    return nullptr;
}

static bool shares_white_texture(uint64_t image)
{
    if (!g_white || image == g_white)
        return false;

    return *(uint16_t*)(image + IMAGE_WIDTH) == *(uint16_t*)(g_white + IMAGE_WIDTH) &&
           *(uint16_t*)(image + IMAGE_HEIGHT) == *(uint16_t*)(g_white + IMAGE_HEIGHT) &&
           *(uint64_t*)(image + IMAGE_PIXELS) == *(uint64_t*)(g_white + IMAGE_PIXELS) &&
           !memcmp((const void*)(image + IMAGE_TEXTURE_REGS), (const void*)(g_white + IMAGE_TEXTURE_REGS), 32);
}

static bool is_missing_image(uint64_t image)
{
    if (!image || is_picture(image))
        return false;

    return image == g_missing[0] || image == g_missing[1] || shares_white_texture(image);
}

static const char* string_argument(uint64_t state, int index)
{
    const uint64_t at = *(uint64_t*)(state + LUA_STATE_BASE) + 16 * (uint64_t)index;

    if (at >= *(uint64_t*)(state + LUA_STATE_TOP) || (*(uint32_t*)at & 0xF) != LUA_STRING)
        return nullptr;

    const uint64_t string = *(uint64_t*)(at + 8);

    if (!string || (*(uint64_t*)(string + 8) & 0x3FFFFFFFFFFFFFFFull) >= ARGUMENT_LENGTH_MAX)
        return nullptr;

    return (const char*)(string + 20);
}

static constexpr uint64_t LUA_USERDATA_BODY = 32;

static uint64_t element_argument(uint64_t state)
{
    const uint64_t at = *(uint64_t*)(state + LUA_STATE_BASE);

    if (at >= *(uint64_t*)(state + LUA_STATE_TOP))
        return 0;

    const uint32_t type = *(uint32_t*)at & 0xF;
    uint64_t handle = 0;

    if (type == LUA_LIGHTUSERDATA)
        handle = *(uint64_t*)(at + 8);
    else if (type == LUA_USERDATA && *(uint64_t*)(at + 8))
        handle = *(uint64_t*)(at + 8) + LUA_USERDATA_BODY;

    if (!handle)
        return 0;

    const uint16_t index = *(uint16_t*)handle;

    if (index >= MAX_ELEMENTS || *(uint16_t*)(handle + 2) != *(uint16_t*)(g_base + t7_addr::images::uiElementGenerations + 2 * (uint64_t)index))
        return 0;

    return g_base + t7_addr::images::uiElements + ELEMENT_STRIDE * (uint64_t)index;
}

static void push_image(uint64_t state, uint64_t image)
{
    const uint64_t top = *(uint64_t*)(state + LUA_STATE_TOP);

    *(uint32_t*)top = LUA_LIGHTUSERDATA;
    *(uint64_t*)(top + 8) = image;
    *(uint64_t*)(state + LUA_STATE_TOP) = top + 16;
}

static void forget_picture(picture_t& picture)
{
    retire(picture);

    if (still_ours(picture))
        release_image(picture.image);

    picture.image = 0;
    picture.pixels = nullptr;
}

static void check_map_change()
{
    const uintptr_t map = g_base + t7_addr::client::currentMap;

    if (!readable(map, MAP_NAME_SEEN))
        return;

    if (!strncmp((const char*)map, g_map_seen, MAP_NAME_SEEN - 1))
        return;

    const bool first = !g_map_seen[0];

    snprintf(g_map_seen, sizeof(g_map_seen), "%.*s", (int)(MAP_NAME_SEEN - 1), (const char*)map);

    memset(g_placeholders, 0, sizeof(g_placeholders));
    g_placeholder_count = 0;

    if (first)
        return;

    for (picture_t& picture : g_pictures)
        forget_picture(picture);

    for (picture_t& picture : g_pc_pictures)
        forget_picture(picture);

    for (map_slot_t& slot : g_map_slots)
        if (slot.used)
            forget_picture(slot.picture);

    for (web_slot_t& slot : g_web_slots)
        if (slot.request[0])
            forget_picture(slot.picture);
}

void t7_images_forget_web()
{
    for (web_slot_t& slot : g_web_slots)
    {
        if (!slot.request[0])
            continue;

        forget_picture(slot.picture);

        for (retired_t& old : g_retired)
            if (old.picture == &slot.picture)
                old = {};

        slot = {};
    }
}

static uint64_t RegisterImage_d(HOOK_ARGS)
{
    check_map_change();

    const char* const name = string_argument(a1, 0);

    if (name && *name)
    {
        if (picture_t* const picture = picture_for_request(name))
        {
            const uint64_t image = image_of(*picture);

            if (image)
            {
                push_image(a1, image);

                return 1;
            }
        }

        if (picture_t* const built = pc_picture(name))
        {
            learn_missing();

            const uint64_t found = ((find_asset_t)(g_base + t7_addr::assets::DB_FindXAssetHeader))(IMAGE_ASSET_TYPE, name, 0, 0);

            if (!found || is_missing_image(found))
            {
                const uint64_t image = image_of(*built);

                if (image)
                {
                    push_image(a1, image);
                    return 1;
                }
            }
        }
    }

    const uint64_t result = ((hook_passthrough_t)RegisterImage_s)(HOOK_FORWARD);

    if ((uint32_t)result == 1 && name && *name && strcmp(name, SOLID_WHITE) != 0)
    {
        learn_missing();

        const uint64_t top = *(uint64_t*)(a1 + LUA_STATE_TOP);

        const bool returned_image = (*(uint32_t*)(top - 16) & 0xF) == LUA_LIGHTUSERDATA;

        if (returned_image && is_missing_image(*(uint64_t*)(top - 8)))
        {
            learn_name_offset(*(uint64_t*)(top - 8), name);

            const uint64_t campaign = campaign_prestige_icon(name);

            if (campaign)
            {
                *(uint64_t*)(top - 8) = campaign;

                return result;
            }

            picture_t* const fallback = pc_picture(name);
            uint64_t image = fallback ? image_of(*fallback) : 0;

            bool clear_wanted = strstr(name, BADGE_PART) != nullptr;

            for (const char* const clear_name : CLEAR_NAMES)
                clear_wanted = clear_wanted || !strcmp(name, clear_name);

            if (!image && clear_wanted)
            {
                if (picture_t* const clear = static_picture(CLEAR_REQUEST))
                    image = image_of(*clear);

                if (image)
                {
                    *(uint64_t*)(top - 8) = image;

                    return result;
                }
            }

            if (!image)
            {
                const uint64_t small = small_rank_icon(name);

                if (small)
                {
                    *(uint64_t*)(top - 8) = small;

                    return result;
                }

                const uint64_t base = menu_base_icon(name);

                if (base)
                {
                    *(uint64_t*)(top - 8) = base;

                    return result;
                }
            }

            const bool from_pc = image != 0 && fallback != nullptr;

            if (!image)
                image = image_of(g_pictures[0]);

            if (image)
            {
                *(uint64_t*)(top - 8) = image;

                if (!from_pc && g_replaced_logged < REPLACED_LOGGED_MAX)
                {
                    uint32_t hash = 2166136261u;

                    for (const char* c = name; *c; ++c)
                        hash = (hash ^ (uint8_t)*c) * 16777619u;

                    bool seen = false;

                    for (int i = 0; i < g_replaced_logged && !seen; ++i)
                        seen = g_replaced_names[i] == hash;

                    if (!seen)
                    {
                        g_replaced_names[g_replaced_logged++] = hash;
                        log_strict("images", "Missing image %s", name);
                    }
                }
            }
        }
    }

    return result;
}

static void point_element(uint64_t element, uint64_t image)
{
    if (*(uint8_t*)(image + IMAGE_STREAMED))
        return;

    *(uint64_t*)(element + ELEMENT_IMAGE) = image;
    *(uint8_t*)(element + ELEMENT_FLAGS) &= (uint8_t)~2;

    if (*(uint64_t*)(element + ELEMENT_UPDATE) == g_base + t7_addr::images::streamedImageDraw)
        *(uint16_t*)(element + ELEMENT_STREAMING) = 255;
}

static void add_known(uint64_t* known, int* count, uint64_t image)
{
    if (image && *count < SWEEP_KNOWN_MAX)
        known[(*count)++] = image;
}

static bool known_image(const uint64_t* known, int count, uint64_t image)
{
    int low = 0;
    int high = count;

    while (low < high)
    {
        const int middle = (low + high) / 2;

        if (known[middle] < image)
            low = middle + 1;
        else
            high = middle;
    }

    return low < count && known[low] == image;
}

static void sweep_elements()
{
    uint64_t known[SWEEP_KNOWN_MAX];
    int count = 0;

    for (const retired_t& old : g_retired)
        add_known(known, &count, old.image);

    for (const picture_t& picture : g_pictures)
        add_known(known, &count, picture.image);

    for (const picture_t& picture : g_pc_pictures)
        add_known(known, &count, picture.image);

    for (const map_slot_t& slot : g_map_slots)
        if (slot.used)
            add_known(known, &count, slot.picture.image);

    for (const web_slot_t& slot : g_web_slots)
        if (slot.request[0])
            add_known(known, &count, slot.picture.image);

    if (!count && g_name_offset < 0)
        return;

    if (count)
        qsort(known, (size_t)count, sizeof(uint64_t), compare_u64);

    const uint64_t elements = g_base + t7_addr::images::uiElements;

    for (int i = 0; i < MAX_ELEMENTS; ++i)
    {
        const uint64_t element = elements + ELEMENT_STRIDE * (uint64_t)i;
        const uint64_t image = *(const uint64_t*)(element + ELEMENT_IMAGE);

        if (!image)
            continue;

        if (!known_image(known, count, image))
        {
            picture_t* const wanted = placeholder_picture(image);
            const uint64_t built = wanted ? image_of(*wanted) : 0;

            if (!built)
                continue;

            point_element(element, built);
            continue;
        }

        picture_t* const picture = picture_by_image(image);

        if (!picture || (picture->image == image && still_ours(*picture) && pixels_intact(*picture)))
            continue;

        const uint64_t fresh = image_of(*picture);

        if (!fresh || fresh == image)
            continue;

        point_element(element, fresh);
    }
}

void t7_images_frame()
{
    if (!g_base || ++g_sweep_frames < SWEEP_EVERY_FRAMES)
        return;

    g_sweep_frames = 0;
    check_map_change();
    sweep_elements();
}

static uint64_t setImage_d(HOOK_ARGS)
{
    check_map_change();

    const uint64_t at = *(uint64_t*)(a1 + LUA_STATE_BASE) + 16;

    if (at < *(uint64_t*)(a1 + LUA_STATE_TOP) && (*(uint32_t*)at & 0xF) == LUA_LIGHTUSERDATA && is_picture(*(uint64_t*)(at + 8)))
    {
        picture_t* const picture = picture_by_image(*(uint64_t*)(at + 8));
        const uint64_t fresh = picture ? image_of(*picture) : 0;

        if (fresh)
            *(uint64_t*)(at + 8) = fresh;

        const uint64_t image = *(uint64_t*)(at + 8);
        const uint64_t element = element_argument(a1);

        if (element)
            point_element(element, image);

        return 0;
    }

    if (at < *(uint64_t*)(a1 + LUA_STATE_TOP))
    {
        const uint32_t type = *(uint32_t*)at & 0xF;
        const uint64_t value = *(uint64_t*)(at + 8);
        const uint64_t image = type == LUA_LIGHTUSERDATA ? value : type == LUA_USERDATA && value ? value + LUA_USERDATA_BODY : 0;

        if (t7_pool_room_extra_image(image))
        {
            const uint64_t element = element_argument(a1);

            if (element)
                point_element(element, image);

            return 0;
        }
    }

    return ((hook_passthrough_t)setImage_s)(HOOK_FORWARD);
}

static constexpr const char* RANK_ICON_MODES[] = { "zm", "mp", "cp" };
static constexpr int RANK_ICON_NAMES = 4;
static constexpr size_t RANK_ICON_NAME_MAX = 64;
static constexpr int ZM_PRESTIGE_CHECKERBOARD = 12;

static uint64_t Rank_GetRankIconName_d(HOOK_ARGS)
{
    const uint64_t result = ((hook_passthrough_t)Rank_GetRankIconName_s)(HOOK_FORWARD);
    const int mode = (int)(int32_t)a1;
    const int prestige = (int)(int32_t)a3;

    const bool past_zm_icons = mode == 0 && prestige >= ZM_PRESTIGE_CHECKERBOARD;

    if (!past_zm_icons && result && *(const char*)result)
        return result;

    if (prestige <= 0 || mode < 0 || mode >= (int)(sizeof(RANK_ICON_MODES) / sizeof(RANK_ICON_MODES[0])))
        return result;

    static thread_local char names[RANK_ICON_NAMES][RANK_ICON_NAME_MAX];
    static thread_local int next = 0;

    char* const name = names[next];
    next = (next + 1) % RANK_ICON_NAMES;
    snprintf(name, RANK_ICON_NAME_MAX, past_zm_icons ? "codx_rank_%s_prestige_%d" : "t7_icon_rank_%s_prestige_%d", RANK_ICON_MODES[mode], prestige);

    return (uint64_t)name;
}

bool t7_images_install()
{
    g_base = (uintptr_t)get_base_address();

    if (!HOOK(setImage, g_base + t7_addr::images::setImage))
        return false;

    if (!HOOK(Rank_GetRankIconName, g_base + t7_addr::images::Rank_GetRankIconName))
        log_warning("images", "Prestige icons past the game's own may stay blank, a hook failed.");

    const bool registered = HOOK(RegisterImage, g_base + t7_addr::images::RegisterImage);

    t7_menu_pictures_start();

    if (!registered)
        log_warning("images", "Missing menu pictures stay blank, a hook failed.");

    return registered;
}
