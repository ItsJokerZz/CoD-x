local shown_buttons = {
	mp_main_menu = {
		["@PLATFORM_PLAY_ONLINE"] = true
	}
}

local hidden_buttons = {
	OperatorMenu = {
		["@LUA_MENU_RANKED_PLAY_SUMMARY"] = true,
		["@LUA_MENU_LEADERBOARD"] = true,
		["LUA_MENU_COD_ANYWHERE"] = true,
		["@LUA_MENU_COD_ANYWHERE"] = true
	},
	menu_xboxlive = {
		["@LUA_MENU_LEADERBOARD"] = function ()
			return Engine.IsZombiesMode()
		end
	}
}

local replaced_buttons = {
	menu_xboxlive = {
		["@PLATFORM_FIND_GAME"] = {
			label = "@CODX_SERVER_BROWSER_BUTTON",
			action = codx_browser.open
		}
	}
}

local MODE_CORE = 1
local MODE_ZOMBIES = 5

local function mode_target()
	return Engine.IsZombiesMode() and MODE_CORE or MODE_ZOMBIES
end

local function mode_switch_label()
	return mode_target() == MODE_CORE and "@LUA_MENU_MULTIPLAYER" or "@PRESENCE_ZOMBIES"
end

local function zombies_owned()
	local done_ok, done = pcall( Engine.Content_IsEnumerationDone )
	local owned_ok, owned = pcall( Engine.HasZombieDlc )
	if not done_ok or not owned_ok or not done then
		return false
	end
	return owned == true
end

LUI.MenuBuilder.registerDef( "codx_zombies_dlc_popmenu", function ()
	return {
		type = "generic_yesno_popup",
		id = "codx_zombies_dlc_popmenu_id",
		properties = {
			popup_title = codx_text( "MENU_NOTICE" ),
			message_text = codx_text( "CODX_ZOMBIES_DLC_NEEDED" ),
			yes_text = codx_text( "MENU_OK" ),
			no_text = codx_text( "MENU_OK" ),
			yes_action = function ( element, event )
			end
		}
	}
end )

local function mode_switch( element, event )
	if mode_target() == MODE_ZOMBIES and not zombies_owned() then
		local controller = event and event.controller or Engine.GetFirstActiveController()
		pcall( LUI.FlowManager.RequestPopupMenu, element, "codx_zombies_dlc_popmenu", true, controller, false )
		return
	end
	Engine.Exec( "set codx_mode_switch " .. mode_target() )
end

local added_buttons = {
	["@PLATFORM_PLAY_ONLINE"] = {
		id = "codx_mode_button",
		make = function ( anchor, menu, add_button )
			return add_button( menu, mode_switch_label(), mode_switch )
		end
	},
	codx_mode_button = {
		id = "codx_mods_button",
		make = function ( anchor, menu, add_button )
			return add_button( menu, "@CODX_MODS", "codx_mods_menu" )
		end
	},
	["@LUA_MENU_CUSTOMIZATION"] = {
		id = "codx_stats_button",
		make = function ( anchor, menu, add_button )
			return add_button( menu, "@CODX_STATS", "codx_stats_menu" )
		end
	},
	main_choose_cancel_button = {
		id = "main_choose_exit_button",
		make = codx_menus.exit_item
	}
}
