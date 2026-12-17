local function marketing()
	return package and package.loaded and package.loaded["LUI.common_menus.MarketingComms"]
end

local function hook_store()
	if not LUI or type( LUI.MenuTemplate ) ~= "table" then
		return false
	end
	LUI.MenuTemplate.AddStoreButton = function ()
		return hidden_button()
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
				return hidden_button()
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
	local function exit_only( list )
		if Engine.GetDvarString( "codx_launch_mp" ) ~= "1" or type( list ) ~= "table" then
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
	local popups = package and package.loaded and package.loaded["LUI.mp_menus.MPPopups"]
	if type( popups ) ~= "table" or type( popups.MainChooseExeChildrenFeeder ) ~= "function" then
		return false
	end
	local original = popups.MainChooseExeChildrenFeeder
	popups.MainChooseExeChildrenFeeder = function ( ... )
		return exit_only( add_buttons( original( ... ) ) )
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
		if comms and comms.HasSeenMOTDToday and comms.HasSeenMOTDToday( controller ) then
			return false
		end
		if comms and comms.SetHasSeenMOTDToday then
			comms.SetHasSeenMOTDToday( controller )
		end
		LUI.FlowManager.RequestPopupMenu( nil, "motd_main", true, controller, false, {
			popupDataQueue = {
				codx_motd()
			}
		} )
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

hook_store()

hook_motd()

hook_popup_feeders()

hook_map_select()

do
	if Playlist and type( Playlist.GetPlaylistName ) == "function" then
		local original = Playlist.GetPlaylistName
		Playlist.GetPlaylistName = function ( ... )
			if Engine.GetDvarBool( "force_ranking" ) and GameTypesTable then
				local ok, name = pcall( function ()
					return Engine.Localize( Engine.TableLookup( GameTypesTable.File, GameTypesTable.Cols.Ref, GameX.GetGameMode(), GameTypesTable.Cols.Name ) )
				end )
				if ok and type( name ) == "string" and name ~= "" then
					return name
				end
			end
			return original( ... )
		end
	end
end

do
	if CoD and type( CoD.GetStatsGroupForGameMode ) == "function" and CoD.StatsGroup and CoD.StatsGroup.Ranked ~= nil then
		local original = CoD.GetStatsGroupForGameMode
		CoD.GetStatsGroupForGameMode = function ( ... )
			if Engine.GetDvarBool( "force_ranking" ) then
				return CoD.StatsGroup.Ranked
			end
			return original( ... )
		end
	end
end

do
	local last_icon = nil
	local fills = {
		objective = 0,
		rank = 0,
		division = 0,
		ping = 0,
		name = ""
	}

	local function fill_score_info( info )
		if type( info ) ~= "table" then
			return info
		end
		for key, value in pairs( fills ) do
			if info[key] == nil then
				info[key] = value
			end
		end
		if info.rankIcon == nil then
			info.rankIcon = last_icon or RegisterMaterial( "white" )
		else
			last_icon = info.rankIcon
		end
		return info
	end

	if GameX and type( GameX.GetPlayerScoreInfoAtRankForGameMode ) == "function" then
		local original = GameX.GetPlayerScoreInfoAtRankForGameMode
		GameX.GetPlayerScoreInfoAtRankForGameMode = function ( ... )
			return fill_score_info( original( ... ) )
		end
	end
end


do
	local function ping_numbers()
		for name, module in pairs( package.loaded ) do
			if type( name ) == "string" and string.lower( name ) == "lui.mp_hud.scoreboard" and type( module ) == "table" then
				local columns = rawget( module, "scoreColumns" )
				local ping = type( columns ) == "table" and columns.ping or nil
				if type( ping ) ~= "table" then
					return false
				end
				if ping.factory then
					ping.factory = nil
					ping.update = nil
					ping.getter = function ( info )
						return tostring( type( info ) == "table" and info.ping or 0 )
					end
				end
				return true
			end
		end
		return false
	end

	if not ping_numbers() and LUI.MenuBuilder and type( LUI.MenuBuilder.registerType ) == "function" then
		local register = LUI.MenuBuilder.registerType
		local done = false
		LUI.MenuBuilder.registerType = function ( ... )
			local result = register( ... )
			if not done then
				done = ping_numbers()
			end
			return result
		end
	end
end

do
	local function pause_quit( menu )
		if menu == nil or menu.list == nil or menu.codxQuit then
			return
		end
		menu.codxQuit = true
		local style = LUI.MenuTemplate.ButtonStyle
		local height = type( style ) == "table" and tonumber( style.height ) or 30
		local gap = height * 9.5
		if gap > 0 then
			menu:AddSpacing( gap )
		end
		menu:AddButton( "@CODX_QUIT_HOME_CAPS", MBh.PopupMenu( "codx_quit_popmenu", false, false ) )
		local top = tonumber( LUI.MenuTemplate.ListTop ) or 60
		local rows = tonumber( menu.list.buttonCount ) or 6
		local tall = CoD.CreateState( 0, top, CoD.DesignGridHelper( 5, 1 ), top + gap + ( rows + 1 ) * height, CoD.AnchorTypes.TopLeft )
		menu.list:registerAnimationState( "codx_tall", tall )
		menu.list:animateToState( "codx_tall" )
	end

	local template = LUI.MenuTemplate
	if type( template ) == "table" and type( template.AddButton ) == "function" then
		local add_button = template.AddButton
		template.AddButton = function ( menu, text, ... )
			if text == "@LUA_MENU_MUTE_PLAYERS" then
				return nil
			end
			local button = add_button( menu, text, ... )
			if text == "@LUA_MENU_END_GAME" or text == "@LUA_MENU_LEAVE_GAME" then
				local ok, failure = pcall( pause_quit, menu )
				if not ok then
					local report = "pause quit row: " .. string.gsub( tostring( failure ), "\"", "'" )
					pcall( Engine.Exec, "set codx_lua_error \"" .. string.sub( report, 1, 200 ) .. "\"" )
				end
			end
			return button
		end
	end
end

do
	local function open_requested()
		local ok, name = pcall( Engine.GetDvarString, "codx_lui_open" )
		if not ok or name == nil or name == "" then
			return
		end
		Engine.Exec( "set codx_lui_open \"\"" )
		local opened, failure = pcall( LUI.FlowManager.RequestAddMenu, nil, name, false, Engine.GetFirstActiveController(), false )
		if not opened then
			Engine.Exec( "set codx_lua_error \"lui_open " .. name .. ": " .. string.sub( ( string.gsub( tostring( failure ), "\"", "'" ) ), 1, 150 ) .. "\"" )
		end
	end

	local root = Engine.GetLuiRoot()
	if root and not root.codxLuiOpen then
		root.codxLuiOpen = true
		root:registerEventHandler( "codx_lui_open_poll", function ( element, event )
			pcall( open_requested )
		end )
		local timer = LUI.UITimer.new( 250, "codx_lui_open_poll" )
		timer.id = "codx_lui_open_timer"
		root:addElement( timer )
	end
end

hook_build_items()

do
	local killstreaks = {
		get_omnvar = Game and Game.GetOmnvar,
		register_omnvar = LUI.UIElement and LUI.UIElement.registerOmnvarHandler,
		handlers = {},
		timed = {},
		last = nil
	}

	function killstreaks.state()
		local text = Engine.GetDvarString( "codx_ks_selected" )
		if type( text ) ~= "string" then
			return nil
		end
		local selected = string.match( text, "^(%-?%d+) %d+$" )
		if not selected then
			return nil
		end
		return tonumber( selected ), text
	end

	function killstreaks.refresh( element )
		local selected, text = killstreaks.state()
		if not selected or text == killstreaks.last then
			return
		end
		killstreaks.last = text
		for index = #killstreaks.handlers, 1, -1 do
			local entry = killstreaks.handlers[index]
			local ok = pcall( entry.handler, entry.element, {
				name = "omnvar_update",
				omnvar = entry.name,
				value = selected
			} )
			if not ok then
				table.remove( killstreaks.handlers, index )
			end
		end
	end

	if type( killstreaks.get_omnvar ) == "function" then
		Game.GetOmnvar = function ( name, ... )
			if name == "ks_selectedIndex" then
				local selected = killstreaks.state()
				if selected then
					return selected
				end
			end
			return killstreaks.get_omnvar( name, ... )
		end
	end

	if type( killstreaks.register_omnvar ) == "function" then
		LUI.UIElement.registerOmnvarHandler = function ( element, name, handler, ... )
			if ( name == "ks_selectedIndex" or name == "ui_killstreak_scroll" ) and type( handler ) == "function" then
				if #killstreaks.handlers > 64 then
					table.remove( killstreaks.handlers, 1 )
				end
				killstreaks.handlers[#killstreaks.handlers + 1] = {
					element = element,
					name = name,
					handler = handler
				}
				if name == "ui_killstreak_scroll" and not killstreaks.timed[element] and LUI.UITimer then
					killstreaks.timed[element] = true
					killstreaks.last = nil
					element:addElement( LUI.UITimer.new( 100, "codx_ks_tick" ) )
					element:registerEventHandler( "codx_ks_tick", killstreaks.refresh )
				end
			end
			return killstreaks.register_omnvar( element, name, handler, ... )
		end
	end
end

do
	local flow = LUI and LUI.FlowManager
	if flow and type( flow.RequestPopupMenu ) == "function" then
		local request_popup = flow.RequestPopupMenu
		flow.RequestPopupMenu = function ( menu, name, ... )
			if name == "main_choose_exe_popup_menu" and Engine.GetDvarString( "codx_launch_mp" ) == "1" then
				name = "codx_quit_popmenu"
			end
			return request_popup( menu, name, ... )
		end
	end
end
