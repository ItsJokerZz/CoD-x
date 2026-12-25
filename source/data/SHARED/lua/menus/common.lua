local codx_menus = {}

function codx_menus.copy_table( source )
	local copy = {}
	for key, value in pairs( source ) do
		copy[key] = value
	end
	return copy
end

local function hook_map_select()
	local maps = package and package.loaded and package.loaded["LUI.mp_menus.MPMapSetupMenu"]
	if type( maps ) ~= "table" or type( maps.MapSetupCreate ) ~= "function" then
		return false
	end
	local create = maps.MapSetupCreate
	maps.MapSetupCreate = function ( element, ... )
		create( element, ... )
		codx_wrap_lists( element )
	end
	return true
end

function codx_menus.wrap_map_select()
	local hooked = hook_map_select()
	if hooked then
		return
	end
	local add_menu = LUI.FlowManager.RequestAddMenu
	LUI.FlowManager.RequestAddMenu = function ( element, name, ... )
		if not hooked and name == "mapsetup_menu_main" then
			hooked = hook_map_select()
			if not hooked then
				codx_report( "map select", "MapSetupCreate not found" )
			end
		end
		return add_menu( element, name, ... )
	end
end

function codx_menus.hidden_button()
	return setmetatable( {}, {
		__index = function ()
			return function ()
			end
		end
	} )
end

function codx_menus.add_timer( element, id, time, event, once )
	local timer = LUI.UITimer.new( time, event, nil, once )
	timer.id = id
	element:addElement( timer )
end

function codx_menus.exit_item( anchor )
	local item = codx_menus.copy_table( anchor )
	item.id = "main_choose_exit_button"
	item.properties = codx_menus.copy_table( anchor.properties or {} )
	item.properties.text = codx_text( "LUA_MENU_EXIT_GAME" )
	item.properties.button_text = item.properties.text
	item.properties.button_action_func = MBh.PopupMenu( "codx_quit_popmenu", false, false )
	return item
end

function codx_menus.only_multiplayer()
	return Engine.GetDvarString( "codx_launch_mp" ) == "1"
end

function codx_menus.exit_only( list )
	if type( list ) ~= "table" or not codx_menus.only_multiplayer() then
		return list
	end
	local kept = {}
	for index = 1, #list, 1 do
		local item = list[index]
		if type( item ) == "table" and item.id == "main_choose_exit_button" then
			kept[#kept + 1] = item
		end
	end
	if #kept == 0 then
		return list
	end
	return kept
end

function codx_menus.popup_name( name )
	if name == "main_choose_exe_popup_menu" and codx_menus.only_multiplayer() then
		return "codx_quit_popmenu"
	end
	return name
end

LUI.MenuBuilder.registerDef( "codx_quit_popmenu", function ()
	return {
		type = "generic_yesno_popup",
		id = "codx_quit_popmenu_id",
		properties = {
			popup_title = codx_text( "MENU_NOTICE" ),
			message_text = codx_text( "MENU_QUIT_WARNING" ),
			yes_action = function ()
				Engine.Exec( "set codx_exit 1" )
			end
		}
	}
end )
