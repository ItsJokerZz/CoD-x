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
		action = open_server_browser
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

local mods_dims = {
	menu_top = 117,
	menu_left = 0,
	menu_right = 445
}

local function mods_dvar( name )
	local ok, kind = pcall( Engine.GetDvarType, name )
	local types = DvarTypeTable
	if not ok or kind == nil or type( types ) ~= "table" or kind ~= types.DvarString then
		return ""
	end
	local read, value = pcall( Engine.GetDvarString, name )
	return read and type( value ) == "string" and value or ""
end

local function mods_folder( record )
	local bar = string.find( record, "|", 1, true )
	if bar then
		return string.sub( record, 1, bar - 1 )
	end
	return record
end

local function mods_request( text )
	pcall( Engine.SetDvarString, "codx_mod_request", text )
end

local mods_pending = nil
local mods_focus = nil
local mods_root = nil
local mods_count = 0
local open_mods_menu

local function mods_current()
	if mods_pending ~= nil then
		return mods_pending
	end
	return mods_dvar( "codx_mod_loaded" )
end

local function mods_reopen( element, event )
	local controller = event and event.controller or Engine.GetFirstActiveController()
	LUI.FlowManager.RequestLeaveMenu( element )
	open_mods_menu( nil, { controller = controller } )
end

local mods_helpers

local function mods_request_later( text, pending )
	mods_pending = pending
	mods_request( text )
	if mods_root then
		local timer = LUI.UITimer.new( 300, "codx_mods_reopen", nil, true )
		timer.id = "codx_mods_reopen_timer"
		mods_root:addElement( timer )
	end
end

local function mods_feeder( element )
	local buttons = {}
	mods_count = 0
	mods_focus = nil
	local settings = rawget( _G, "GenericButtonSettings" )
	local variants = type( settings ) == "table" and settings.Variants or nil
	local count = tonumber( mods_dvar( "codx_mods_count" ) ) or 0
	for index = 0, count - 1, 1 do
		local folder = mods_folder( mods_dvar( "codx_mod_" .. index ) )
		if folder ~= "" then
			mods_count = mods_count + 1
			if mods_focus == nil then
				mods_focus = folder
			end
			buttons[#buttons + 1] = {
				type = "UIGenericButton",
				id = "codx_mod_button_" .. index,
				properties = {
					variant = type( variants ) == "table" and variants.Common or nil,
					button_text = folder,
					button_over_func = function ()
						if mods_focus ~= folder then
							mods_focus = folder
							if mods_root then
								mods_helpers( mods_root )
							end
						end
					end,
					button_action_func = function ( button, event )
						if not ( mods_root and mods_root.codx_ready ) then
							return
						end
						if folder == mods_current() then
							mods_pending = ""
							mods_request( "unload" )
						else
							mods_pending = folder
							mods_request( "load " .. folder )
						end
						mods_reopen( button, event )
					end
				}
			}
		end
	end
	return buttons
end

mods_helpers = function ( element )
	mods_root = element
	element:dispatchEventToRoot( {
		name = "add_button_helper_text",
		button_ref = "button_secondary",
		helper_text = Engine.Localize( "@LUA_MENU_BACK" ),
		side = "left",
		clickable = true,
		immediate = true
	} )
	if mods_count > 0 and mods_focus ~= nil then
		element:dispatchEventToRoot( {
			name = "add_button_helper_text",
			button_ref = "button_action",
			helper_text = codx_text( mods_focus == mods_current() and "CODX_MOD_DISABLE" or "CODX_MOD_ENABLE" ),
			side = "left",
			clickable = true,
			immediate = true
		} )
		element:dispatchEventToRoot( {
			name = "add_button_helper_text",
			button_ref = "button_alt2",
			helper_text = codx_text( "CODX_MOD_DELETE" ),
			side = "left",
			clickable = true,
			immediate = true
		} )
	end
	element:dispatchEventToRoot( {
		name = "add_button_helper_text",
		button_ref = "button_alt1",
		helper_text = codx_text( "CODX_MOD_REFRESH" ),
		side = "left",
		clickable = true,
		immediate = true
	} )
end

local function mods_list_state()
	local dims = rawget( _G, "GenericMenuDims" )
	if type( dims ) ~= "table" or type( dims.menu_top ) ~= "number" then
		dims = mods_dims
	end
	local height = 40
	local settings = rawget( _G, "GenericButtonSettings" )
	if type( settings ) == "table" and type( settings.Styles ) == "table" and type( settings.Styles.GradientButton ) == "table" and type( settings.Styles.GradientButton.height ) == "number" then
		height = settings.Styles.GradientButton.height
	end
	return {
		leftAnchor = true,
		rightAnchor = false,
		topAnchor = true,
		bottomAnchor = false,
		left = dims.menu_left,
		right = dims.menu_right,
		top = dims.menu_top,
		bottom = dims.menu_top + height * 11 + 2 + 60
	}
end

local mods_delete = nil

LUI.MenuBuilder.registerDef( "codx_mod_delete_popmenu", function ()
	return {
		type = "generic_yesno_popup",
		id = "codx_mod_delete_popmenu_id",
		properties = {
			popup_title = codx_text( "CODX_MOD_DELETE" ),
			message_text = codx_text( "CODX_MOD_DELETE_PROMPT" ),
			yes_action = function ( element, event )
				local target = mods_delete
				mods_delete = nil
				if target ~= nil then
					mods_request_later( "delete " .. target, target == mods_current() and "" or nil )
				end
			end,
			no_action = function ( element, event )
				mods_delete = nil
			end
		}
	}
end )

LUI.MenuBuilder.registerDef( "codx_mods_menu", function ()
	return {
		type = "UIElement",
		id = "codx_mods_menu_root",
		properties = {
			rotationAllowed = false
		},
		states = {
			default = {
				topAnchor = true,
				bottomAnchor = true,
				leftAnchor = true,
				rightAnchor = true,
				top = 0,
				bottom = 0,
				left = 0,
				right = 0
			}
		},
		handlers = {
			menu_create = function ( element, event )
				element.codx_ready = false
				mods_helpers( element )
				local ready_timer = LUI.UITimer.new( 250, "codx_mods_ready", nil, true )
				ready_timer.id = "codx_mods_ready_timer"
				element:addElement( ready_timer )
			end,
			codx_mods_ready = function ( element, event )
				element.codx_ready = true
			end,
			codx_mods_reopen = function ( element, event )
				mods_reopen( element, nil )
			end
		},
		children = {
			{
				type = "generic_menu_title",
				id = "codx_mods_title_id",
				properties = {
					menu_title = codx_text( "CODX_MODS_CAPS" )
				}
			},
			{
				type = LUI.UIScrollingVerticalList and "UIScrollingVerticalList" or "UIVerticalList",
				id = "codx_mods_list_id",
				childrenFeeder = mods_feeder,
				properties = {
					use_arrows = true,
					use_scrollbar = false,
					bar_width = 20
				},
				states = {
					default = mods_list_state()
				}
			},
			{
				type = "UIBindButton",
				id = "codx_mods_bind_id",
				handlers = {
					button_secondary = MBh.LeaveMenu(),
					button_alt1 = function ( element, event )
						mods_request_later( "refresh", nil )
					end,
					button_alt2 = function ( element, event )
						if mods_focus == nil then
							return
						end
						mods_delete = mods_focus
						pcall( LUI.FlowManager.RequestPopupMenu, element, "codx_mod_delete_popmenu", true, event and event.controller or Engine.GetFirstActiveController(), false )
					end
				}
			},
			{
				type = "button_helper_text_main",
				id = "codx_mods_helper_id"
			}
		}
	}
end )

open_mods_menu = function ( element, event )
	if element then
		mods_pending = nil
	end
	LUI.FlowManager.RequestAddMenu( element, "codx_mods_menu", true, event and event.controller or Engine.GetFirstActiveController() )
end

local function copy_table( source )
	local copy = {}
	for key, value in pairs( source ) do
		copy[key] = value
	end
	return copy
end

local added_buttons = {
	option_ui_sm_enable = {
		id = "option_cg_drawFPS",
		make = pc_fps_option
	},
	option_ui_r_vsync = {
		id = "option_ui_com_maxfps",
		make = pc_maxfps_option
	},
	option_ui_cg_fov = {
		id = "option_ui_codx_weaponfov",
		make = pc_weaponfov_option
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
	},
	btn_MPMain_6 = {
		id = "btn_MPMain_codx_mods",
		make = function ( anchor )
			local item = copy_table( anchor )
			item.id = "btn_MPMain_codx_mods"
			item.properties = copy_table( anchor.properties or {} )
			item.properties.text = codx_text( "CODX_MODS_CAPS" )
			item.properties.button_text = item.properties.text
			item.properties.desc_text = codx_text( "CODX_MODS_DESC" )
			item.properties.button_action_func = open_mods_menu
			return item
		end
	}
}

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
			local item = copy_table( anchor )
			item.id = "codx_stats_button_id"
			item.disabled = nil
			item.handlers = nil
			item.properties = copy_table( anchor.properties or {} )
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
			local item = copy_table( anchor )
			item.id = "codx_alien_stats_button_id"
			item.disabled = nil
			item.disabledFunc = nil
			item.handlers = nil
			item.properties = copy_table( anchor.properties or {} )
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

local pause_quit_after = "btn_MPPause_5"
local pause_mute_id = "btn_MPPause_3"

local function pause_gap_def( list )
	local rows = 0
	local ok = pcall( function ()
		local child = list:getFirstChild()
		while child do
			if type( child.id ) == "string" and string.find( child.id, "btn_MPPause_", 1, true ) == 1 then
				rows = rows + 1
			end
			child = child:getNextSibling()
		end
	end )
	if not ok or rows < 1 then
		rows = 3
	end
	pcall( function ()
		local dims = rawget( _G, "GenericMenuDims" )
		list:registerAnimationState( "codx_tall", {
			topAnchor = true,
			leftAnchor = true,
			bottomAnchor = false,
			rightAnchor = false,
			top = dims.menu_top,
			left = dims.menu_left,
			bottom = dims.menu_bottom + 40,
			right = dims.menu_right
		} )
		list:animateToState( "codx_tall" )
	end )
	local height = 467 - rows * 40.67
	if height < 0 then
		height = 0
	end
	return {
		type = "UIElement",
		id = "btn_MPPause_codx_gap",
		states = {
			default = {
				topAnchor = true,
				leftAnchor = true,
				rightAnchor = true,
				bottomAnchor = false,
				top = 0,
				height = height
			}
		}
	}
end

local function pause_quit_def( anchor )
	local properties = type( anchor.properties ) == "table" and anchor.properties or {}
	return {
		type = anchor.type or "UIGenericButton",
		id = "btn_MPPause_codx_quit",
		properties = {
			childNum = ( tonumber( properties.childNum ) or 5 ) + 1,
			text = codx_text( "CODX_QUIT_HOME_CAPS" ),
			button_text = codx_text( "CODX_QUIT_HOME_CAPS" ),
			button_action_func = MBh.PopupMenu( "codx_quit_popmenu", false, false )
		}
	}
end
