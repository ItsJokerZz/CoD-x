function codx_kbm.open_keyboard( controller, title )
	local state = codx_dvar( "codx_vk_result" ) or ""
	local serial, limit, kind, verify = string.match( state, "^(%d+) wait (%-?%d+) (%-?%d+) (%d)" )
	if not serial then
		return
	end
	local root = Engine.GetLuiRoot()
	codx_kbm.vk_serial = serial
	pcall( Engine.SetDvarString, "codx_vk_result", serial .. " open" )
	local ok = pcall( LUI.FlowManager.RequestPopupMenu, root, "virtual_keyboard", true, controller, false, {
		title = title,
		maxLength = tonumber( limit ),
		defaultText = codx_dvar( "codx_vk_text" ) or "",
		verifyString = verify == "1",
		keyboardType = tonumber( kind ),
		use_auto_align = false
	} )
	if not ok then
		codx_kbm.vk_serial = nil
		pcall( Engine.SetDvarString, "codx_vk_result", serial .. " wait" )
		return
	end
	if LUI.UIRoot and type( LUI.UIRoot.BlockButtonInput ) == "function" then
		pcall( LUI.UIRoot.BlockButtonInput, root, false, "OpenKeyboard" )
	end
end

Engine.TriggerVirtualKeyboardCallback = function ( controller, cancelled, text, ... )
	local serial = codx_kbm.vk_serial
	if not serial then
		return
	end
	codx_kbm.vk_serial = nil
	if cancelled or type( text ) ~= "string" then
		pcall( Engine.SetDvarString, "codx_vk_result", serial .. " cancel" )
		return
	end
	pcall( Engine.SetDvarString, "codx_vk_text", text )
	pcall( Engine.SetDvarString, "codx_vk_result", serial .. " ok" )
end

codx_kbm.open_screen_keyboard = Engine.OpenScreenKeyboard

Engine.OpenScreenKeyboard = function ( controller, title, ... )
	local result = codx_kbm.open_screen_keyboard( controller, title, ... )
	pcall( codx_kbm.open_keyboard, controller, title )
	return result
end
