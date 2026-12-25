local codx_kbm = {
	get_binding = Engine.GetBinding,
	bind_key = Engine.BindKey,
	uses_mouse = Engine.UsesMouseCursor,
	gamepad_enabled = Engine.IsGamepadEnabled,
	exec = Engine.Exec,
	gamepad_on = true,
	gamepad_off = false,
	pc_modules = {},
	pc_done = {}
}

function codx_kbm.active()
	return codx_dvar( "codx_kbm_active" ) == "1"
end

function codx_kbm.localized( key, fallback )
	local ok, text = pcall( Engine.Localize, key )
	if ok and type( text ) == "string" and text ~= "" and not string.find( text, "KEY_", 1, true ) then
		return text
	end
	return fallback
end

function codx_kbm.key_label( name )
	return codx_kbm.localized( "KEY_" .. name, name )
end

function codx_kbm.binds_text()
	local text = codx_dvar( "codx_kbm_binds" )
	local number = 2
	while text do
		local part = codx_dvar( "codx_kbm_binds" .. number )
		if not part or part == "" then
			break
		end
		text = text .. part
		number = number + 1
	end
	return text
end

function codx_kbm.keys_for( command )
	local binds = codx_kbm.binds_text()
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
			keys[#keys + 1] = codx_kbm.key_label( string.sub( entry, 1, space - 1 ) )
		end
		at = stop + 1
	end
	return keys
end

Engine.GetBinding = function ( command, ... )
	if type( command ) ~= "string" then
		if codx_kbm.get_binding then
			return codx_kbm.get_binding( command, ... )
		end
		return ""
	end
	local keys = codx_kbm.keys_for( command )
	if not keys then
		if codx_kbm.get_binding then
			return codx_kbm.get_binding( command, ... )
		end
		return ""
	end
	if #keys == 0 then
		return codx_kbm.localized( "KEY_UNBOUND", "Unbound" )
	end
	if #keys == 1 then
		return keys[1]
	end
	return keys[1] .. " " .. codx_kbm.localized( "KEY_OR", "or" ) .. " " .. keys[2]
end

Engine.BindKey = function ( command, ... )
	if type( command ) ~= "string" or command == "" then
		if codx_kbm.bind_key then
			return codx_kbm.bind_key( command, ... )
		end
		return
	end
	pcall( Engine.Exec, "set codx_kbm_capture \"" .. command .. "\"" )
end

Engine.UsesMouseCursor = function ( ... )
	if codx_dvar( "codx_kbm_mouse" ) == "1" then
		return true
	end
	if codx_kbm.uses_mouse then
		local ok, uses = pcall( codx_kbm.uses_mouse, ... )
		return ok and uses == true
	end
	return false
end

function codx_kbm.hide_own_cursor()
	if type( LUI.UIMouseCursor ) ~= "table" or type( LUI.UIElement ) ~= "table" then
		return
	end
	local cursor_new = LUI.UIMouseCursor.new
	LUI.UIMouseCursor.new = function ( ... )
		local ok, element = pcall( LUI.UIElement.new )
		if ok and element then
			element.id = "mouse_cursor"
			return element
		end
		return cursor_new( ... )
	end
end

function codx_kbm.restore_controls( text )
	if type( text ) == "string" and string.find( text, "default_smp_controls.cfg", 1, true ) then
		pcall( codx_kbm.exec, "set codx_kbm_binds \"\"" )
	end
end

Engine.Exec = function ( text, ... )
	codx_kbm.restore_controls( text )
	return codx_kbm.exec( text, ... )
end

Engine.IsGamepadEnabled = function ( ... )
	if codx_kbm.active() then
		return codx_kbm.gamepad_off
	end
	if codx_kbm.gamepad_enabled then
		return codx_kbm.gamepad_enabled( ... )
	end
	return codx_kbm.gamepad_on
end
