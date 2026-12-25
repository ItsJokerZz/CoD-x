local function marketing()
	return package and package.loaded and package.loaded["LUI.common_menus.MarketingComms"]
end

local function hook_store()
	if not LUI or type( LUI.MenuTemplate ) ~= "table" then
		return false
	end
	LUI.MenuTemplate.AddStoreButton = function ()
		return codx_menus.hidden_button()
	end
	return true
end

local function rule_on( rule )
	if type( rule ) == "function" then
		return rule()
	end
	return rule and true or false
end

local function button_hidden( name, label )
	local shown = shown_buttons[name]
	if shown and not rule_on( shown[label] ) then
		return true
	end
	local hidden = hidden_buttons[name]
	return hidden and rule_on( hidden[label] ) or false
end

local function add_template_buttons( menu, label, button, add_button )
	local extra = added_buttons[label]
	local anchor = button
	while extra do
		anchor = extra.make( anchor, menu, add_button )
		extra = added_buttons[extra.id]
	end
end

local function hide_menu_buttons( name, original )
	return function ( ... )
		local template = LUI.MenuTemplate
		local add_button = template.AddButton
		template.AddButton = function ( menu, label, ... )
			if button_hidden( name, label ) then
				return codx_menus.hidden_button()
			end
			local replaced = replaced_buttons[name] and replaced_buttons[name][label]
			if replaced then
				local button = add_button( menu, replaced.label, replaced.action )
				add_template_buttons( menu, label, button, add_button )
				return button
			end
			local button = add_button( menu, label, ... )
			add_template_buttons( menu, label, button, add_button )
			return button
		end
		local ok, menu = pcall( original, ... )
		template.AddButton = add_button
		if not ok then
			error( menu, 0 )
		end
		return menu
	end
end

local function hook_build_items()
	if not LUI or not LUI.MenuBuilder or type( LUI.MenuBuilder.m_types_build ) ~= "table" or type( LUI.MenuTemplate ) ~= "table" then
		return false
	end
	local types = LUI.MenuBuilder.m_types_build
	local menus = {}
	for name, _ in pairs( shown_buttons ) do
		menus[name] = true
	end
	for name, _ in pairs( hidden_buttons ) do
		menus[name] = true
	end
	for name, _ in pairs( replaced_buttons ) do
		menus[name] = true
	end
	local wanted = 0
	local wrapped = 0
	for name, _ in pairs( menus ) do
		wanted = wanted + 1
		local original = types[name]
		if type( original ) == "function" then
			types[name] = hide_menu_buttons( name, original )
			wrapped = wrapped + 1
		end
	end
	return wrapped == wanted
end

local function add_buttons( list )
	local present = {}
	for index = 1, #list, 1 do
		if type( list[index] ) == "table" and list[index].id then
			present[list[index].id] = true
		end
	end
	local result = {}
	for index = 1, #list, 1 do
		local item = list[index]
		result[#result + 1] = item
		local extra = type( item ) == "table" and item.id and added_buttons[item.id]
		while extra and not present[extra.id] do
			local made = extra.make( item )
			present[extra.id] = true
			if made == nil then
				break
			end
			result[#result + 1] = made
			item = made
			extra = added_buttons[extra.id]
		end
	end
	return result
end

local function hook_popup_feeders()
	local popups = package and package.loaded and package.loaded["LUI.mp_menus.MPPopups"]
	if type( popups ) ~= "table" or type( popups.MainChooseExeChildrenFeeder ) ~= "function" then
		return false
	end
	local original = popups.MainChooseExeChildrenFeeder
	popups.MainChooseExeChildrenFeeder = function ( ... )
		return codx_menus.exit_only( add_buttons( original( ... ) ) )
	end
	return true
end

local function hook_motd()
	if not LUI or type( LUI.MOTD ) ~= "table" then
		return false
	end
	LUI.MOTD.TryForceOpenMOTD = function ()
		if Engine.IsZombiesMode() then
			Engine.ExecNow( "saveLatestDlcRelease" )
		end
		if Engine.IsMultiplayer() and Lobby.IsInPrivateParty() and not Lobby.IsPrivatePartyHost() then
			return false
		end
		local controller = Engine.GetFirstActiveController()
		if not Engine.IsProfileSignedIn( controller ) then
			return false
		end
		local comms = marketing()
		if comms and comms.HasSeenWelcomeScreen and comms.SetHasSeenWelcomeScreen and not comms.HasSeenWelcomeScreen( controller ) then
			comms.SetHasSeenWelcomeScreen( controller )
		end
		if not codx_menus.motd_due() then
			return false
		end
		if comms and comms.SetHasSeenMOTDToday then
			comms.SetHasSeenMOTDToday( controller )
		end
		codx_menus.open_motd( controller, "MPUI_MOTD", "codx_logo" )
		return true
	end
	return true
end

local function store_map( index )
	return index ~= nil and Lobby.GetMapLoadNameByIndex( index ) == "more_maps"
end

local function first_map()
	local skipped = {
		mp_virtual_lobb = true,
		mp_vlobby_refra = true,
		mp_vlobby_laser = true,
		mp_vlobby_room = true,
		more_maps = true
	}
	for index = 0, Lobby.GetMapFeederCount() - 1, 1 do
		if not skipped[Lobby.GetMapLoadNameByIndex( index )] then
			return index
		end
	end
	return nil
end

local function hook_map_select()
	local menu = package and package.loaded and package.loaded["LUI.mp_menus.MPMapSetupMenu"]
	if type( menu ) ~= "table" or type( menu.MapFeeder ) ~= "function" or type( menu.UpdateMap ) ~= "function" then
		return false
	end
	local feeder = menu.MapFeeder
	menu.MapFeeder = function ( ... )
		local list = feeder( ... )
		local result = {}
		for index = 1, #list, 1 do
			local item = list[index]
			if not ( type( item ) == "table" and item.properties and store_map( item.properties.button_map_index ) ) then
				result[#result + 1] = item
			end
		end
		return result
	end
	local update = menu.UpdateMap
	menu.UpdateMap = function ( element, event )
		if type( event ) == "table" and store_map( event.idx ) then
			local first = first_map()
			if first == nil then
				return
			end
			local moved = {}
			for key, value in pairs( event ) do
				moved[key] = value
			end
			moved.idx = first
			event = moved
		end
		return update( element, event )
	end
	return true
end

hook_store()

hook_motd()

hook_popup_feeders()

hook_map_select()

codx_menus.wrap_map_select()

codx_menus.wrap_pause( function ( label )
	return label == "@LUA_MENU_MUTE_PLAYERS"
end )

hook_build_items()

codx_menus.wrap_popups()
