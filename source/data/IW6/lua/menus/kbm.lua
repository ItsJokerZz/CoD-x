local kbm = {
	get_binding = Engine.GetBinding,
	bind_key = Engine.BindKey,
	uses_mouse = Engine.UsesMouseCursor,
	gamepad_enabled = Engine.IsGamepadEnabled,
	pc_done = {},
	vk_serial = nil,
	pc_modules = {
		"LUI.ButtonHelperText",
		"LUI.CoD",
		"LUI.common_menus.CommonPopups",
		"LUI.MenuGenericButtons",
		"LUI.MenuGenerics",
		"LUI.common_menus.VirtualKeyboard",
		"LUI.mp_hud.KillstreakHud",
		"LUI.mp_hud.WeaponInfoHud",
		"LUI.mp_hud.MutePlayers",
		"LUI.mp_hud.AlienHudTechTree",
		"LUI.mp_menus.AliensPurchasables",
		"LUI.mp_menus.AliensIntel",
		"LUI.mp_menus.AliensLoadout",
		"LUI.mp_menus.CacCustomize",
		"LUI.mp_menus.CacInfoPanes",
		"LUI.mp_menus.CacMemberSelect",
		"LUI.mp_menus.LUISquadMemberWindow",
		"LUI.mp_menus.MPLeaderboard",
		"LUI.mp_menus.Operations"
	}
}

function kbm.localized( key, fallback )
	local ok, text = pcall( Engine.Localize, key )
	if ok and type( text ) == "string" and text ~= "" and not string.find( text, "KEY_", 1, true ) then
		return text
	end
	return fallback
end

function kbm.key_label( name )
	return kbm.localized( "KEY_" .. name, name )
end

function kbm.keys_for( command )
	local binds = pc_dvar_text( "codx_kbm_binds" )
	local keys = {}
	if not binds then
		return nil
	end
	local wanted = string.lower( command )
	local at = 1
	while at <= #binds and #keys < 2 do
		local stop = string.find( binds, ";", at, true ) or #binds + 1
		local entry = string.sub( binds, at, stop - 1 )
		local space = string.find( entry, " ", 1, true )
		if space and space > 1 and string.lower( string.sub( entry, space + 1 ) ) == wanted then
			keys[#keys + 1] = kbm.key_label( string.sub( entry, 1, space - 1 ) )
		end
		at = stop + 1
	end
	return keys
end

Engine.GetBinding = function ( command, ... )
	if type( command ) ~= "string" then
		if kbm.get_binding then
			return kbm.get_binding( command, ... )
		end
		return ""
	end
	local keys = kbm.keys_for( command )
	if not keys then
		if kbm.get_binding then
			return kbm.get_binding( command, ... )
		end
		return ""
	end
	if #keys == 0 then
		return kbm.localized( "KEY_UNBOUND", "Unbound" )
	end
	if #keys == 1 then
		return keys[1]
	end
	return keys[1] .. " " .. kbm.localized( "KEY_OR", "or" ) .. " " .. keys[2]
end

Engine.BindKey = function ( command, ... )
	if type( command ) ~= "string" or command == "" then
		if kbm.bind_key then
			return kbm.bind_key( command, ... )
		end
		return
	end
	pcall( Engine.Exec, "set codx_kbm_capture \"" .. command .. "\"" )
end

Engine.UsesMouseCursor = function ( ... )
	if pc_dvar_text( "codx_kbm_mouse" ) == "1" then
		return true
	end
	if kbm.uses_mouse then
		local ok, uses = pcall( kbm.uses_mouse, ... )
		return ok and uses == true
	end
	return false
end

if type( LUI.UIMouseCursor ) == "table" and type( LUI.UIElement ) == "table" then
	kbm.cursor_new = LUI.UIMouseCursor.new
	LUI.UIMouseCursor.new = function ( ... )
		local ok, element = pcall( LUI.UIElement.new )
		if ok and element then
			element.id = "mouse_cursor"
			return element
		end
		return kbm.cursor_new( ... )
	end
end

function kbm.restore_controls( text )
	if type( text ) == "string" and string.find( text, "default_smp_controls.cfg", 1, true ) then
		pcall( pc_engine_exec, "set codx_kbm_binds \"\"" )
		return true
	end
	return false
end

kbm.exec = Engine.Exec

Engine.Exec = function ( text, ... )
	if kbm.restore_controls( text ) then
		return
	end
	return kbm.exec( text, ... )
end

function kbm.active()
	return pc_dvar_text( "codx_kbm_active" ) == "1"
end

Engine.IsGamepadEnabled = function ( ... )
	if kbm.active() then
		return 0
	end
	if kbm.gamepad_enabled then
		return kbm.gamepad_enabled( ... )
	end
	return 1
end

kbm.pc_engine = setmetatable( {
	IsConsoleGame = function ()
		return not kbm.active()
	end
}, {
	__index = function ( proxy, key )
		return Engine[key]
	end
} )

function kbm.find_module( name )
	local loaded = package and package.loaded and package.loaded[name]
	if type( loaded ) == "table" then
		return loaded
	end
	local node = _G
	local at = 1
	while type( node ) == "table" and at <= #name do
		local stop = string.find( name, ".", at, true ) or #name + 1
		node = rawget( node, string.sub( name, at, stop - 1 ) )
		at = stop + 1
	end
	if type( node ) == "table" then
		return node
	end
	return nil
end

function kbm.use_pc_modules()
	for index = 1, #kbm.pc_modules, 1 do
		local name = kbm.pc_modules[index]
		if not kbm.pc_done[name] then
			local module_table = kbm.find_module( name )
			if module_table then
				rawset( module_table, "Engine", kbm.pc_engine )
				kbm.pc_done[name] = true
			end
		end
	end
end

function kbm.open_keyboard( controller, title )
	local state = pc_dvar_text( "codx_vk_result" ) or ""
	local serial, limit, kind, verify = string.match( state, "^(%d+) wait (%-?%d+) (%-?%d+) (%d)" )
	if not serial then
		return
	end
	local root = Engine.GetLuiRoot()
	kbm.vk_serial = serial
	pcall( Engine.SetDvarString, "codx_vk_result", serial .. " open" )
	local ok, failure = pcall( LUI.FlowManager.RequestPopupMenu, root, "virtual_keyboard", true, controller, false, {
		title = title,
		maxLength = tonumber( limit ),
		defaultText = pc_dvar_text( "codx_vk_text" ) or "",
		verifyString = verify == "1",
		keyboardType = tonumber( kind ),
		use_auto_align = false
	} )
	kbm.report( "virtual keyboard popup " .. ( ok and "requested" or tostring( failure ) ) )
	if not ok then
		kbm.vk_serial = nil
		pcall( Engine.SetDvarString, "codx_vk_result", serial .. " wait" )
		return
	end
	if LUI.UIRoot and type( LUI.UIRoot.BlockButtonInput ) == "function" then
		pcall( LUI.UIRoot.BlockButtonInput, root, false, "OpenKeyboard" )
	end
end

Engine.TriggerVirtualKeyboardCallback = function ( controller, cancelled, text, ... )
	local serial = kbm.vk_serial
	if not serial then
		return
	end
	kbm.vk_serial = nil
	if cancelled or type( text ) ~= "string" then
		pcall( Engine.SetDvarString, "codx_vk_result", serial .. " cancel" )
		return
	end
	pcall( Engine.SetDvarString, "codx_vk_text", text )
	pcall( Engine.SetDvarString, "codx_vk_result", serial .. " ok" )
end

kbm.report_count = 0

function kbm.report( text )
	kbm.report_count = kbm.report_count + 1
	pcall( Engine.SetDvarString, "codx_lua_kbm", tostring( kbm.report_count ) .. " " .. text )
end

kbm.open_screen_keyboard = Engine.OpenScreenKeyboard
Engine.OpenScreenKeyboard = function ( controller, title, ... )
	local result = kbm.open_screen_keyboard( controller, title, ... )
	pcall( kbm.open_keyboard, controller, title )
	return result
end

function kbm.wrap_input_field()
	local generics = kbm.find_module( "LUI.MenuGenerics" )
	if kbm.input_field_wrapped or type( generics ) ~= "table" or type( generics.InputFieldOpensVirtualKeyboard ) ~= "function" then
		return
	end
	kbm.input_field_wrapped = true
	local original = generics.InputFieldOpensVirtualKeyboard
	generics.InputFieldOpensVirtualKeyboard = function ( ... )
		local result = original( ... )
		kbm.report( "InputFieldOpensVirtualKeyboard " .. tostring( result ) )
		return result
	end
end

function kbm.refresh()
	pcall( kbm.wrap_input_field )
	pcall( kbm.use_pc_modules )
end

kbm.refresh()
