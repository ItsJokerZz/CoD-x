do
	local codx_emblem_slot = 10
	local codx_emblem_first = false
	local codx_emblem_active_hooked = false

	local codx_emblem_buttons = {
		btn_edit = false,
		btn_paste = false,
		btn_copy = false,
		btn_delete = false,
		btn_clan = false,
		btn_apply = true
	}

	local function drop_child( menu, id )
		local child = menu:getFirstChild()
		while child do
			local next_child = child:getNextSibling()
			if child.id == id then
				child:close()
			end
			child = next_child
		end
	end

	local function hook_emblems()
		if not LUI or not LUI.MenuBuilder or type( LUI.MenuBuilder.m_types_build ) ~= "table" then
			return false
		end
		local types = LUI.MenuBuilder.m_types_build
		local original = types.EmblemsMenu
		if type( original ) ~= "function" then
			return false
		end
		types.EmblemsMenu = function ( ... )
			local emblems = package and package.loaded and package.loaded["LUI.mp_menus.Emblems"]
			if type( emblems ) == "table" and type( emblems.EmblemMenuConstants ) == "table" then
				emblems.EmblemMenuConstants.MaxEmblems = codx_emblem_slot + 1
				if not codx_emblem_first and type( emblems.GetEmblemData ) == "function" then
					local stock_data = emblems.GetEmblemData
					emblems.GetEmblemData = function ( ... )
						local data = stock_data( ... )
						if type( data ) == "table" and #data > 1 and data[#data].emblemIndex == codx_emblem_slot then
							table.insert( data, 1, table.remove( data ) )
						end
						return data
					end
					codx_emblem_first = true
				end
				if not codx_emblem_active_hooked and type( emblems.GetActiveEmblemIndex ) == "function" then
					local stock_active = emblems.GetActiveEmblemIndex
					emblems.GetActiveEmblemIndex = function ( ... )
						local active = tonumber( Engine.GetDvarString( "codx_emblem_active" ) )
						if active then
							return active
						end
						return stock_active( ... )
					end
					codx_emblem_active_hooked = true
				end
			end
			local menu = original( ... )
			if menu then
				pcall( drop_child, menu, "ctaHelpLabel" )
			end
			return menu
		end
		return true
	end

	local function emblem_index( element )
		local at = element
		while at do
			if at.emblemIndex ~= nil then
				return at.emblemIndex
			end
			at = at:getParent()
		end
		return nil
	end

	local function refresh_emblem_list( element )
		local scoped = LUI.FlowManager.GetMenuScopedDataFromElement( element )
		local target = scoped and scoped.emblemList
		if not target then
			target = element
			while target and target.emblemIndex == nil do
				target = target:getParent()
			end
		end
		if target then
			target:processEvent( {
				name = "update_emblem_option_list"
			} )
			target:processEvent( {
				name = "update_active_text"
			} )
		end
	end

	local function apply_codx_emblem( button, event )
		Engine.ExecNow( "set codx_emblem_active " .. codx_emblem_slot )
		Engine.ExecNow( "set codx_emblem_apply " .. codx_emblem_slot )
		pcall( refresh_emblem_list, button )
	end

	local function hook_emblem_options()
		if not LUI or not LUI.MenuBuilder or type( LUI.MenuBuilder.BuildAddChild ) ~= "function" then
			return false
		end
		local original = LUI.MenuBuilder.BuildAddChild
		LUI.MenuBuilder.BuildAddChild = function ( parent, def, ... )
			if type( def ) == "table" and def.type == "UIGenericButton" and type( def.id ) == "string" and codx_emblem_buttons[def.id] ~= nil and parent and emblem_index( parent ) == codx_emblem_slot then
				if not codx_emblem_buttons[def.id] then
					return LUI.UIElement.new()
				end
				if type( def.properties ) == "table" then
					def.properties.button_action_func = apply_codx_emblem
				end
			end
			local child = original( parent, def, ... )
			if type( def ) == "table" and def.id == "btn_copy" and parent then
				local index = emblem_index( parent )
				local emblems = package and package.loaded and package.loaded["LUI.mp_menus.Emblems"]
				if index ~= nil and index ~= codx_emblem_slot and type( emblems ) == "table" and type( emblems.OnDeleteEmblem ) == "function" and type( emblems.GetActiveEmblemIndex ) == "function" and emblems.GetActiveEmblemIndex( 0 ) == index then
					local properties = type( def.properties ) == "table" and def.properties or {}
					local delete = original( parent, {
						type = "UIGenericButton",
						id = "btn_delete",
						properties = {
							style = properties.style,
							button_text = Engine.Localize( "MENU_DELETE" ),
							text_align_without_content = properties.text_align_without_content,
							button_action_func = function ( button, event )
								event.emblemIndex = index
								emblems.OnDeleteEmblem( button, event )
							end
						}
					} )
					if delete and delete.makeFocusable then
						delete:makeFocusable()
					end
				end
			end
			return child
		end
		return true
	end

	local dropped_strings = {
		LUA_MP_FRONTEND_OFFENSIVE_EMBLEM_WARN = true,
		LUA_MP_FRONTEND_OFFENSIVE_EMBLEM_WARN_SHORT = true
	}

	local function hook_localize()
		if not Engine or type( Engine.Localize ) ~= "function" then
			return false
		end
		local localize = Engine.Localize
		Engine.Localize = function ( key, ... )
			if type( key ) == "string" and dropped_strings[key:gsub( "^@", "" )] then
				return ""
			end
			if key == "LUA_MP_FRONTEND_EMBLEM_WITH_ID" and select( 1, ... ) == codx_emblem_slot + 1 then
				return "CoD-x"
			end
			return localize( key, ... )
		end
		return true
	end

	hook_emblems()
	if hook_localize() then
		hook_emblem_options()
	end
end
