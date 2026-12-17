do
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
		"LUI.MenuTemplate",
		"LUI.LUIButtonRepeater",
		"LUI.LUIHorizontalList",
		"LUI.H1MenuTab",
		"LUI.H1VListButtonDescText",
		"LUI.HudManager",
		"LUI.common_menus.VirtualKeyboard",
		"LUI.mp_hud.hudUtils",
		"LUI.mp_menus.MPPopups"
	}
}

function kbm.text( name )
	local types = DvarTypeTable
	local ok, kind = pcall( Engine.GetDvarType, name )
	if not ok or kind == nil or type( types ) ~= "table" then
		return nil
	end
	local value = nil
	if kind == types.DvarString or kind == types.DvarEnum then
		ok, value = pcall( Engine.GetDvarString, name )
	elseif kind == types.DvarBool then
		ok, value = pcall( Engine.GetDvarBool, name )
		value = ok and ( value and "1" or "0" ) or nil
	elseif kind == types.DvarInt then
		ok, value = pcall( Engine.GetDvarInt, name )
	elseif kind == types.DvarFloat then
		ok, value = pcall( Engine.GetDvarFloat, name )
	end
	if not ok or value == nil then
		return nil
	end
	return tostring( value )
end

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
	local binds = kbm.text( "codx_kbm_binds" )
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
	if kbm.text( "codx_kbm_mouse" ) == "1" then
		return true
	end
	if kbm.uses_mouse then
		local ok, uses = pcall( kbm.uses_mouse, ... )
		return ok and uses == true
	end
	return false
end

kbm.using_controller = Engine.UsingController
Engine.UsingController = function ( ... )
	if kbm.active() then
		return false
	end
	if kbm.using_controller then
		return kbm.using_controller( ... )
	end
	return true
end

kbm.exec = Engine.Exec

function kbm.restore_controls( text )
	if type( text ) == "string" and string.find( text, "default_smp_controls.cfg", 1, true ) then
		pcall( kbm.exec, "set codx_kbm_binds \"\"" )
		return true
	end
	return false
end

Engine.Exec = function ( text, ... )
	kbm.restore_controls( text )
	return kbm.exec( text, ... )
end

function kbm.active()
	return kbm.text( "codx_kbm_active" ) == "1"
end

Engine.IsGamepadEnabled = function ( ... )
	if kbm.active() then
		return false
	end
	if kbm.gamepad_enabled then
		return kbm.gamepad_enabled( ... )
	end
	return true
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
	local state = kbm.text( "codx_vk_result" ) or ""
	local serial, limit, kind, verify = string.match( state, "^(%d+) wait (%-?%d+) (%-?%d+) (%d)" )
	if not serial then
		return
	end
	local root = Engine.GetLuiRoot()
	kbm.vk_serial = serial
	pcall( Engine.SetDvarString, "codx_vk_result", serial .. " open" )
	local ok = pcall( LUI.FlowManager.RequestPopupMenu, root, "virtual_keyboard", true, controller, false, {
		title = title,
		maxLength = tonumber( limit ),
		defaultText = kbm.text( "codx_vk_text" ) or "",
		verifyString = verify == "1",
		keyboardType = tonumber( kind ),
		use_auto_align = false
	} )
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

kbm.open_screen_keyboard = Engine.OpenScreenKeyboard
Engine.OpenScreenKeyboard = function ( controller, title, ... )
	local result = kbm.open_screen_keyboard( controller, title, ... )
	pcall( kbm.open_keyboard, controller, title )
	return result
end

function kbm.helper_lists( container )
	local lists = {}
	local ok, list = pcall( container.getChildById, container, "left_button_helper_list_id" )
	if ok and list then
		lists[#lists + 1] = list
	end
	ok, list = pcall( container.getChildById, container, "right_button_helper_list_id" )
	if ok and list then
		lists[#lists + 1] = list
	end
	ok, list = pcall( function ()
		local top = container:getParent():getParent():getChildById( "top_button_helper_text_main_id" )
		return top:getChildById( "top_container" ):getChildById( "top_right_button_helper_list_id" )
	end )
	if ok and list then
		lists[#lists + 1] = list
	end
	return lists
end

function kbm.rebuild_item( old )
	local a = old.codx_args
	local item = kbm.item_builder( a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11], a[12] )
	if item == nil then
		return nil
	end
	item.id = old.id
	item.triggers_event = old.triggers_event
	item.codx_args = a
	item.codx_mode = kbm.active()
	pcall( kbm.watch_item, item )
	if Engine.IsConsoleGame() and not kbm.active() then
		item:makeNotFocusable()
	end
	local bind = old.bindButton
	if bind and bind.func and type( old.id ) == "string" then
		local ref = string.gsub( old.id, "_id$", "" )
		item.bindButton = LUI.UIBindButton.new()
		item.bindButton:registerEventHandler( ref, bind.func )
		item.bindButton.func = bind.func
		item:addElement( item.bindButton )
	end
	return item
end

function kbm.rebuild_list( list )
	local mode = kbm.active()
	local items = {}
	local stale = false
	local child = list:getFirstChild()
	while child do
		items[#items + 1] = child
		if child.codx_args and child.codx_mode ~= mode then
			stale = true
		end
		child = child:getNextSibling()
	end
	if not stale then
		return
	end
	local fresh = {}
	for index = 1, #items, 1 do
		local old = items[index]
		local item = old
		if old.codx_args and old.codx_mode ~= mode then
			local ok, built = pcall( kbm.rebuild_item, old )
			if ok and built then
				item = built
			end
		end
		fresh[index] = item
	end
	for index = 1, #items, 1 do
		if fresh[index] ~= items[index] then
			items[index]:close()
		else
			list:removeElement( items[index] )
		end
	end
	for index = 1, #fresh, 1 do
		list:addElement( fresh[index] )
	end
end

function kbm.item_refresh( item, event )
	if item.codx_mode == kbm.active() then
		return
	end
	local list = item:getParent()
	if list then
		pcall( kbm.rebuild_list, list )
	end
end

function kbm.watch_item( item )
	if type( item.registerEventHandler ) ~= "function" then
		return
	end
	item:registerEventHandler( "refresh_button_helper", kbm.item_refresh )
	item:registerEventHandler( "codx_item_check", kbm.item_refresh )
	item:addElement( LUI.UITimer.new( 250, "codx_item_check", nil, false, item ) )
end

function kbm.helper_redo( container )
	local lists = kbm.helper_lists( container )
	for index = 1, #lists, 1 do
		pcall( kbm.rebuild_list, lists[index] )
	end
end

function kbm.helper_record( container, data, func, extra )
	if container == nil or type( data ) ~= "table" then
		return
	end
	local key = data.button_ref or data.id
	if key == nil then
		return
	end
	local list = container.codx_helper_calls
	if list == nil then
		list = {}
		container.codx_helper_calls = list
		container.codx_helper_mode = kbm.active()
	end
	for index = #list, 1, -1 do
		if list[index].key == key then
			table.remove( list, index )
		end
	end
	if data.helper_text ~= "" then
		list[#list + 1] = {
			key = key,
			data = data,
			func = func,
			extra = extra
		}
	end
end

function kbm.helper_side_list( container, side )
	if side == "left" then
		return container:getChildById( "left_button_helper_list_id" )
	end
	if side == "top_right" then
		local parent = container:getParent()
		parent = parent and parent:getParent()
		local main = parent and parent:getChildById( "top_button_helper_text_main_id" )
		local top = main and main:getChildById( "top_container" )
		return top and top:getChildById( "top_right_button_helper_list_id" )
	end
	return container:getChildById( "right_button_helper_list_id" )
end

function kbm.helper_child( container, data )
	local key = data.button_ref or data.id
	if key == nil then
		return nil
	end
	local ok, list = pcall( kbm.helper_side_list, container, data.side )
	if not ok or list == nil then
		return nil
	end
	local found, child = pcall( list.getChildById, list, key .. "_id" )
	if found then
		return child
	end
	return nil
end

function kbm.helper_reapply( container )
	local mode = kbm.active()
	if container.codx_helper_mode == mode then
		return
	end
	container.codx_helper_mode = mode
	local list = container.codx_helper_calls
	if list == nil then
		return
	end
	for index = 1, #list, 1 do
		local call = list[index]
		local child = kbm.helper_child( container, call.data )
		if child then
			child.currentText = nil
		end
		pcall( kbm.add_helper, container, call.data, call.func, call.extra )
	end
end

kbm.prompt_containers = kbm.prompt_containers or {}

function kbm.prompt_tick()
	local kept = {}
	local list = kbm.prompt_containers
	local first = math.max( 1, #list - 63 )
	for index = first, #list, 1 do
		local container = list[index]
		kept[#kept + 1] = container
		pcall( kbm.helper_reapply, container )
	end
	kbm.prompt_containers = kept
end

function kbm.cursor_image()
	if LUI.UIMouseCursor ~= nil then
		LUI.UIMouseCursor.mouseTimeout = 86400000
	end
	local root = Engine.GetLuiRoot()
	if root == nil then
		return
	end
	local cursor = root:getChildById( "mouse_cursor" )
	if cursor == nil then
		if not Engine.UsesMouseCursor() or LUI.UIMouseCursor == nil then
			return
		end
		cursor = LUI.UIMouseCursor.new( {
			material = RegisterMaterial( "ui_cursor" )
		} )
		root:addElement( cursor )
	end
	if kbm.active() then
		kbm.cursor_hidden = nil
	elseif kbm.cursor_hidden ~= cursor then
		cursor:animateToState( "hidden" )
		kbm.cursor_hidden = cursor
	end
	if cursor == kbm.cursor_set then
		return
	end
	cursor:setImage( RegisterMaterial( "ui_cursor" ) )
	kbm.cursor_set = cursor
end

function kbm.wrap_helpers()
	local helper = kbm.find_module( "LUI.ButtonHelperText" )
	if kbm.helpers_wrapped or type( helper ) ~= "table" or type( helper.AddHelperTextObject ) ~= "function" or type( helper.helper_text_item ) ~= "function" then
		return
	end
	kbm.helpers_wrapped = true
	kbm.add_helper = helper.AddHelperTextObject
	kbm.clear_helper = helper.ClearHelperTextObject
	kbm.item_builder = helper.helper_text_item
	rawset( helper, "helper_text_item", function ( a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12 )
		local item = kbm.item_builder( a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12 )
		if item ~= nil then
			item.codx_args = {
				a1,
				a2,
				a3,
				a4,
				a5,
				a6,
				a7,
				a8,
				a9,
				a10,
				a11,
				a12
			}
			item.codx_mode = kbm.active()
			pcall( kbm.watch_item, item )
		end
		return item
	end )
	rawset( helper, "AddHelperTextObject", function ( container, data, func, extra )
		if container ~= nil and not container.codx_prompt_watched then
			container.codx_prompt_watched = true
			kbm.prompt_containers[#kbm.prompt_containers + 1] = container
		end
		pcall( kbm.helper_record, container, data, func, extra )
		return kbm.add_helper( container, data, func, extra )
	end )
end

function kbm.refresh()
	pcall( kbm.wrap_helpers )
	pcall( kbm.use_pc_modules )
end

function kbm.wrap_build()
	local builder = LUI.MenuBuilder
	if kbm.build_wrapped or type( builder ) ~= "table" or type( builder.buildItems ) ~= "function" then
		return
	end
	kbm.build_wrapped = true
	local original = builder.buildItems
	builder.buildItems = function ( ... )
		kbm.refresh()
		return original( ... )
	end
end

pcall( kbm.wrap_build )
kbm.refresh()

do
	local root = Engine.GetLuiRoot()
	if root then
		local host = LUI.UIElement.new()
		host.id = "codx_kbm_prompt_host"
		host:registerEventHandler( "codx_kbm_prompt_tick", function ()
			pcall( kbm.refresh )
			pcall( kbm.prompt_tick )
			pcall( kbm.cursor_image )
		end )
		host:addElement( LUI.UITimer.new( 250, "codx_kbm_prompt_tick", nil, false, host ) )
		root:addElement( host )
	end
end
end
