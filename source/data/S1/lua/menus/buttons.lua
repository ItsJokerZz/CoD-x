local function game_key( keys )
	for index = 1, #keys, 1 do
		local text = Engine.Localize( "@" .. keys[index] )
		if type( text ) == "string" and text ~= "" and text ~= keys[index] and text ~= "@" .. keys[index] then
			return "@" .. keys[index]
		end
	end
	return nil
end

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
			action = open_server_browser
		}
	}
}

local MODE_CORE = 1
local MODE_ZOMBIES = 5

LUI.MenuBuilder.registerDef( "codx_quit_popmenu", function ()
	return {
		type = "generic_yesno_popup",
		id = "codx_quit_popmenu_id",
		properties = {
			popup_title = codx_text( "MENU_NOTICE" ),
			message_text = codx_text( "MENU_QUIT_WARNING" ),
			yes_action = function ( element, event )
				Engine.Exec( "set codx_exit 1" )
			end
		}
	}
end )

local function copy_table( source )
	local copy = {}
	for key, value in pairs( source ) do
		copy[key] = value
	end
	return copy
end

local mode_keys = {
	[MODE_CORE] = {
		"LUA_MENU_MULTIPLAYER",
		"MENU_MULTIPLAYER",
		"PLATFORM_MULTIPLAYER",
		"LUA_MENU_MULTIPLAYER_CAPS",
		"MENU_MULTIPLAYER_CAPS"
	},
	[MODE_ZOMBIES] = {
		"CODX_EXO_ZOMBIES"
	}
}

local function mode_target()
	return Engine.IsZombiesMode() and MODE_CORE or MODE_ZOMBIES
end

local function mode_switch_label()
	local key = game_key( mode_keys[mode_target()] )
	Engine.Exec( "set codx_mode_label \"" .. tostring( key ) .. "\"" )
	return key or "@" .. mode_keys[mode_target()][1]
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

do
	local mods_pending = nil

	local function mods_dvar( name )
		local ok, value = pcall( Engine.GetDvarString, name )
		return ok and type( value ) == "string" and value or ""
	end

	local function mods_folder( record )
		local bar = string.find( record, "|", 1, true )
		if bar then
			return string.sub( record, 1, bar - 1 )
		end
		return record
	end

	local function mods_current()
		if mods_pending ~= nil then
			return mods_pending
		end
		return mods_dvar( "codx_mod_loaded" )
	end

	local mods_focus = nil
	local mods_controller = nil

	local function mods_reopen( element )
		LUI.FlowManager.RequestLeaveMenu( element )
		LUI.FlowManager.RequestAddMenu( nil, "codx_mods_menu", true, mods_controller or Engine.GetFirstActiveController(), false )
	end

	local function mods_request( element, event, text, pending )
		mods_pending = pending
		mods_controller = event and event.controller or mods_controller
		pcall( Engine.SetDvarString, "codx_mod_request", text )
		mods_reopen( element )
	end

	local function mods_request_later( menu, event, text, pending )
		mods_pending = pending
		mods_controller = event and event.controller or mods_controller
		pcall( Engine.SetDvarString, "codx_mod_request", text )
		local timer = LUI.UITimer.new( 300, "codx_mods_reopen", nil, true )
		timer.id = "codx_mods_reopen_timer"
		menu:addElement( timer )
	end

	local mods_delete = nil

	LUI.MenuBuilder.registerDef( "codx_mod_delete_popmenu", function ()
		return {
			type = "generic_yesno_popup",
			id = "codx_mod_delete_popmenu_id",
			properties = {
				popup_title = Engine.Localize( "@CODX_MOD_DELETE" ),
				message_text = Engine.Localize( "@CODX_MOD_DELETE_PROMPT" ),
				yes_action = function ( element, event )
					local pending = mods_delete
					mods_delete = nil
					if pending == nil then
						return
					end
					mods_focus = nil
					mods_request_later( pending.menu, event, "delete " .. pending.target, pending.target == mods_current() and "" or nil )
				end,
				no_action = function ( element, event )
					mods_delete = nil
				end
			}
		}
	end )

	local function mods_labels( menu, count )
		if count > 0 and mods_focus ~= nil then
			local loaded = mods_current()
			menu:AddHelp( {
				name = "add_button_helper_text",
				button_ref = "button_action",
				helper_text = Engine.Localize( mods_focus == loaded and "@CODX_MOD_DISABLE" or "@CODX_MOD_ENABLE" ),
				side = "left",
				clickable = false
			} )
			menu:AddHelp( {
				name = "add_button_helper_text",
				button_ref = "button_alt2",
				helper_text = Engine.Localize( "@CODX_MOD_DELETE" ),
				side = "left",
				clickable = true
			}, function ( element, event )
				if mods_focus == nil then
					return
				end
				mods_delete = { menu = menu, target = mods_focus }
				pcall( LUI.FlowManager.RequestPopupMenu, menu, "codx_mod_delete_popmenu", true, event and event.controller or Engine.GetFirstActiveController(), false )
			end )
		end
		menu:AddHelp( {
			name = "add_button_helper_text",
			button_ref = "button_alt1",
			helper_text = Engine.Localize( "@CODX_MOD_REFRESH" ),
			side = "left",
			clickable = true
		}, function ( element, event )
			mods_request_later( menu, event, "refresh", nil )
		end )
	end

	local function mods_menu( root, properties )
		local menu = LUI.MenuTemplate.new( root, {
			menu_title = "@CODX_MODS_CAPS",
			menu_width = math.floor( CoD.DesignGridHelper( 5, 1 ) * 400 / 340 )
		} )
		mods_focus = nil
		menu.codx_ready = false
		menu:registerEventHandler( "codx_mods_reopen", function ( element, event )
			mods_reopen( menu )
		end )
		menu:registerEventHandler( "codx_mods_ready", function ( element, event )
			menu.codx_ready = true
		end )
		local ready_timer = LUI.UITimer.new( 250, "codx_mods_ready", nil, true )
		ready_timer.id = "codx_mods_ready_timer"
		menu:addElement( ready_timer )
		local count = 0
		local total = tonumber( mods_dvar( "codx_mods_count" ) ) or 0
		for index = 0, total - 1, 1 do
			local folder = mods_folder( mods_dvar( "codx_mod_" .. index ) )
			if folder ~= "" then
				count = count + 1
				if mods_focus == nil then
					mods_focus = folder
				end
				local button = menu:AddButton( folder, function ( element, event )
					if not menu.codx_ready then
						return
					end
					if folder == mods_current() then
						mods_request( element, event, "unload", "" )
					else
						mods_request( element, event, "load " .. folder, folder )
					end
				end )
				if type( button ) == "table" and type( button.properties ) == "table" then
					button.properties.button_over_func = function ()
						if mods_focus ~= folder then
							mods_focus = folder
							mods_labels( menu, count )
						end
					end
				end
			end
		end
		menu:AddBackButton()
		mods_labels( menu, count )
		return menu
	end

	LUI.MenuBuilder.registerType( "codx_mods_menu", mods_menu )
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
		make = function ( anchor )
			local item = copy_table( anchor )
			item.id = "main_choose_exit_button"
			item.properties = copy_table( anchor.properties or {} )
			item.properties.text = codx_text( "LUA_MENU_EXIT_GAME" )
			item.properties.button_text = item.properties.text
			item.properties.button_action_func = MBh.PopupMenu( "codx_quit_popmenu", false, false )
			return item
		end
	}
}

local codx_motd_image = "motd_welcome"

local function hidden_button()
	return setmetatable( {}, {
		__index = function ()
			return function ()
			end
		end
	} )
end

local function codx_motd()
	return {
		title = Engine.Localize( "@MPUI_MOTD" ),
		content_long = Engine.GetDvarString( "motd" ),
		popup_image = codx_motd_image,
		noHtml = true,
		debug_id = "motd_motd"
	}
end
