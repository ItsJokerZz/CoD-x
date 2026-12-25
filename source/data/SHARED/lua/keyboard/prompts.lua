function codx_kbm.rebuild_item( old )
	local a = old.codx_args
	local item = codx_kbm.item_builder( a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11], a[12] )
	if item == nil then
		return nil
	end
	item.id = old.id
	item.triggers_event = old.triggers_event
	item.codx_args = a
	item.codx_mode = codx_kbm.active()
	pcall( codx_kbm.watch_item, item )
	if Engine.IsConsoleGame() and not codx_kbm.active() then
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

function codx_kbm.rebuild_list( list )
	local mode = codx_kbm.active()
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
			local ok, built = pcall( codx_kbm.rebuild_item, old )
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

function codx_kbm.item_refresh( item )
	if item.codx_mode == codx_kbm.active() then
		return
	end
	local list = item:getParent()
	if list then
		pcall( codx_kbm.rebuild_list, list )
	end
end

function codx_kbm.watch_item( item )
	if type( item.registerEventHandler ) ~= "function" then
		return
	end
	item:registerEventHandler( "refresh_button_helper", codx_kbm.item_refresh )
	item:registerEventHandler( "codx_item_check", codx_kbm.item_refresh )
	item:addElement( LUI.UITimer.new( 250, "codx_item_check", nil, false, item ) )
end

function codx_kbm.helper_record( container, data, func, extra )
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
		container.codx_helper_mode = codx_kbm.active()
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

function codx_kbm.helper_reapply( container )
	local mode = codx_kbm.active()
	if container.codx_helper_mode == mode then
		return
	end
	container.codx_helper_mode = mode
	local list = container.codx_helper_calls
	if list == nil then
		return
	end
	codx_kbm.forget_helpers( container, list )
	for index = 1, #list, 1 do
		local call = list[index]
		pcall( codx_kbm.add_helper, container, call.data, call.func, call.extra )
	end
end

function codx_kbm.wrap_helpers()
	local helper = codx_kbm.find_module( "LUI.ButtonHelperText" )
	if codx_kbm.helpers_wrapped or type( helper ) ~= "table" or type( helper.AddHelperTextObject ) ~= "function" or type( helper.helper_text_item ) ~= "function" then
		return
	end
	codx_kbm.helpers_wrapped = true
	codx_kbm.add_helper = helper.AddHelperTextObject
	codx_kbm.clear_helper = helper.ClearHelperTextObject
	codx_kbm.item_builder = helper.helper_text_item
	rawset( helper, "helper_text_item", function ( a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12 )
		local item = codx_kbm.item_builder( a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12 )
		if item ~= nil then
			item.codx_args = { a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12 }
			item.codx_mode = codx_kbm.active()
			pcall( codx_kbm.watch_item, item )
		end
		return item
	end )
	rawset( helper, "AddHelperTextObject", function ( container, data, func, extra )
		if container ~= nil then
			codx_kbm.watch_prompts( container )
		end
		pcall( codx_kbm.helper_record, container, data, func, extra )
		return codx_kbm.add_helper( container, data, func, extra )
	end )
end

function codx_kbm.refresh()
	pcall( codx_kbm.wrap_helpers )
	pcall( codx_kbm.use_pc_modules )
end

function codx_kbm.wrap_build()
	local builder = LUI.MenuBuilder
	if codx_kbm.build_wrapped or type( builder ) ~= "table" or type( builder.buildItems ) ~= "function" then
		return
	end
	codx_kbm.build_wrapped = true
	local original = builder.buildItems
	builder.buildItems = function ( ... )
		codx_kbm.refresh()
		return original( ... )
	end
end
