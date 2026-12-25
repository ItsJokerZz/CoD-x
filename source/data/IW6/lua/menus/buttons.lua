local hidden_buttons = {
	btn_MPMain_1 = true,
	btn_MPMain_2 = true,
	btn_MPMain_5 = true,
	btn_MPMain_8 = true,
	store_button_id = true,
	coda_button_id = true,
	leaderboards_button_id = true,
	leaderboard_button_id = true,
	option_ui_r_mode = true,
	option_ui_r_displayMode = true,
	option_ui_r_aspectratio = true,
	option_ui_r_displayRefresh = true,
	option_ui_r_imageQuality = true,
	option_ui_r_picmip_manual = true,
	option_ui_r_picmip = true,
	option_ui_r_picmip_bump = true,
	option_ui_r_picmip_spec = true,
	option_ui_r_picmip_water = true,
	option_ui_r_fur_shader = true,
	option_ui_r_apex_turbulence = true,
	option_gpadEnabled = true,
	option_useDevKeyboard = true,
	voice_options_id = true
}

local relabeled_buttons = {
	find_match_button_id = {
		text = codx_text( "CODX_SERVER_BROWSER" ),
		desc = codx_text( "CODX_SERVER_BROWSER_DESC" ),
		action = codx_browser.open
	}
}

local RESET_STATS_PRESTIGE = 10

local function reset_stats_locked()
	local controller = Engine.GetFirstActiveController()
	if Engine.IsUserAGuest( controller ) then
		return true
	end
	return ( tonumber( Cac.GetPrestigeLevel( controller, Cac.GetSquadLoc() ) ) or 0 ) < RESET_STATS_PRESTIGE
end

local reworked_buttons = {
	reset_stats_button_id = function ( item )
		item.disabled = reset_stats_locked()
		item.handlers = item.handlers or {}
		item.handlers.element_refresh = function ( element, event )
			element:processEvent( {
				name = reset_stats_locked() and "disable" or "enable"
			} )
		end
	end
}

local hidden_widgets = {
	"online_friends_widget"
}

local added_buttons = {
	option_ui_codx_marks = {
		id = "option_cg_drawFPS",
		make = codx_options.fps_option
	},
	option_ui_r_vsync = {
		id = "option_ui_com_maxfps",
		make = codx_options.maxfps_option
	},
	option_ui_cg_fov = {
		id = "option_ui_codx_weaponfov",
		make = codx_options.weaponfov_option
	},
	main_choose_cancel_button = {
		id = "main_choose_exit_button",
		make = codx_menus.exit_item
	},
	btn_MPMain_6 = {
		id = "btn_MPMain_codx_mods",
		make = function ( anchor )
			local item = codx_menus.copy_table( anchor )
			item.id = "btn_MPMain_codx_mods"
			item.properties = codx_menus.copy_table( anchor.properties or {} )
			item.properties.text = codx_text( "CODX_MODS_CAPS" )
			item.properties.button_text = item.properties.text
			item.properties.desc_text = codx_text( "CODX_MODS_DESC" )
			item.properties.button_action_func = codx_menus.open_mods
			return item
		end
	}
}

for index = 1, #codx_options.extra_rows, 1 do
	local entry = codx_options.extra_rows[index]
	added_buttons[entry.after] = {
		id = "option_" .. entry.dvar,
		make = function ()
			return codx_options.extra_option( entry )
		end
	}
end

local appended_buttons = {
	{
		id = "codx_stats_button_id",
		when_any = {
			reset_stats_button_id = true,
			create_clan_button_id = true,
			clan_details_button_id = true,
			clan_invite_button_id = true,
			cod_anywhere_button_id = true
		},
		make = function ( anchor )
			local item = codx_menus.copy_table( anchor )
			item.id = "codx_stats_button_id"
			item.disabled = nil
			item.handlers = nil
			item.properties = codx_menus.copy_table( anchor.properties or {} )
			item.properties.text = codx_text( "CODX_STATS_CAPS" )
			item.properties.button_text = item.properties.text
			item.properties.desc_text = codx_text( "CODX_STATS_DESC" )
			item.properties.disabled = nil
			item.properties.button_action_func = open_stats_menu
			return item
		end
	},
	{
		id = "codx_alien_stats_button_id",
		only = function ()
			return Engine.IsAliensMode() == true
		end,
		when_any = {
			aliens_loadout_btn_id = true,
			private_match_button_id = true,
			solo_match_button_id = true
		},
		make = function ( anchor )
			local item = codx_menus.copy_table( anchor )
			item.id = "codx_alien_stats_button_id"
			item.disabled = nil
			item.disabledFunc = nil
			item.handlers = nil
			item.properties = codx_menus.copy_table( anchor.properties or {} )
			item.properties.text = codx_text( "CODX_STATS_CAPS" )
			item.properties.button_text = item.properties.text
			item.properties.desc_text = codx_text( "CODX_STATS_DESC" )
			item.properties.disabled = nil
			item.properties.disabledFunc = nil
			item.properties.additional_handlers = nil
			item.properties.button_action_func = open_stats_menu
			return item
		end
	}
}
