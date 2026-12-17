local function play_online_rank( child, mods )
	if child == mods then
		return 7
	end
	local id = type( child.id ) == "string" and child.id or ""
	if string.find( id, "find_game", 1, true ) then
		return 1
	elseif string.find( id, "private_match", 1, true ) then
		return 2
	elseif string.find( id, "_cac", 1, true ) then
		return 3
	elseif string.find( id, "_barracks", 1, true ) then
		return 5
	elseif string.find( id, "_depot", 1, true ) then
		return 6
	elseif string.find( id, "_button_", 1, true ) then
		return 4
	end
	return nil
end

local function order_play_online( mods )
	local list = mods:getParent()
	if not list then
		return
	end
	local before = {}
	local ranked = {}
	local after = {}
	local child = list:getFirstChild()
	while child do
		local rank = play_online_rank( child, mods )
		if rank then
			ranked[#ranked + 1] = { rank = rank, index = #ranked + 1, element = child }
		elseif #ranked == 0 then
			before[#before + 1] = child
		else
			after[#after + 1] = child
		end
		child = child:getNextSibling()
	end
	table.sort( ranked, function ( a, b )
		if a.rank ~= b.rank then
			return a.rank < b.rank
		end
		return a.index < b.index
	end )
	for index = 1, #ranked, 1 do
		list:removeElement( ranked[index].element )
	end
	for index = 1, #after, 1 do
		list:removeElement( after[index] )
	end
	for index = 1, #ranked, 1 do
		list:addElement( ranked[index].element )
	end
	for index = 1, #after, 1 do
		list:addElement( after[index] )
	end
	if #ranked < 7 then
		local ids = ""
		for index = 1, #ranked, 1 do
			ids = ids .. " " .. tostring( ranked[index].element.id )
		end
		Engine.Exec( "set codx_lua_error \"play online order: found" .. ids .. "\"" )
	end
end

local function replace_menu_buttons( name, original )
	return function ( ... )
		if name == "menu_xboxlive" then
			local classes = { LUI.MPLobbyOnline, package and package.loaded and package.loaded["LUI.mp_menus.MPLobbyOnline"] }
			for index = 1, 2, 1 do
				local class = classes[index]
				if type( class ) == "table" and type( class.HandleBack ) == "function" and not class.codxBack then
					local handle_back = class.HandleBack
					class.codxBack = true
					class.HandleBack = function ( menu, ... )
						if Lobby.IsInPrivateParty() and not Lobby.IsAloneInPrivateParty() then
							return handle_back( menu, ... )
						end
						local popup = Engine.GetDvarString( "codx_launch_mp" ) == "1" and "codx_quit_popmenu" or "main_choose_exe_popup_menu"
						LUI.FlowManager.RequestPopupMenu( menu, popup, true, Engine.GetFirstActiveController() )
					end
				end
			end
		end
		local template = LUI.MenuTemplate
		local add_button = template.AddButton
		template.AddButton = function ( menu, label, ... )
			local replaced = replaced_buttons[name] and replaced_buttons[name][label]
			if replaced then
				return add_button( menu, replaced.label, replaced.action )
			end
			return add_button( menu, label, ... )
		end
		if name == "menu_xboxlive" and Engine.GetDvarString( "codx_pc_server" ) ~= "1" then
			pcall( Engine.SetDvarBool, "xblive_privatematch", false )
		end
		local ok, menu = pcall( original, ... )
		template.AddButton = add_button
		if not ok then
			error( menu, 0 )
		end
		if name == "menu_xboxlive" and menu then
			local watched, problem = pcall( function ()
				local seen = Engine.GetDvarString( "codx_lobby_refresh" )
				local ticks = 0
				menu:addElement( LUI.UITimer.new( 250, "codx_lobby_poll" ) )
				menu:registerEventHandler( "codx_lobby_poll", function ( element, event )
					local now = Engine.GetDvarString( "codx_lobby_refresh" )
					ticks = ticks + 1
					if ticks == 2 or ticks == 8 then
						Engine.Exec( "xupdatepartystate" )
					end
					if now == seen and (ticks > 20 or ticks % 4 ~= 1) then
						return
					end
					seen = now
					local root = Engine.GetLuiRoot()
					if root then
						root:dispatchEventToRoot( {
							name = "update_member_list",
							immediate = true
						} )
						root:dispatchEventToRoot( {
							name = "member_list_update",
							immediate = true
						} )
						root:dispatchEventToRoot( {
							name = "lobby_detail_update",
							immediate = true
						} )
					end
				end )
			end )
			if not watched then
				Engine.Exec( "set codx_lua_error \"lobby refresh: " .. string.gsub( tostring( problem ), "\"", "" ) .. "\"" )
			end
			local mods = add_button( menu, "@CODX_MODS", "codx_mods_menu" )
			local ordered, problem = pcall( order_play_online, mods )
			if not ordered then
				Engine.Exec( "set codx_lua_error \"play online order: " .. string.gsub( tostring( problem ), "\"", "" ) .. "\"" )
			end
		end
		return menu
	end
end

local function hook_build_items()
	if not LUI or not LUI.MenuBuilder or type( LUI.MenuBuilder.m_types_build ) ~= "table" or type( LUI.MenuTemplate ) ~= "table" then
		return false
	end
	local types = LUI.MenuBuilder.m_types_build
	local wanted = 0
	local wrapped = 0
	for name, _ in pairs( replaced_buttons ) do
		wanted = wanted + 1
		local original = types[name]
		if type( original ) == "function" then
			types[name] = replace_menu_buttons( name, original )
			wrapped = wrapped + 1
		end
	end
	if wrapped ~= wanted then
		Engine.Exec( "set codx_lua_error \"button hooks: menu_xboxlive not found\"" )
	end
	return wrapped == wanted
end

hook_build_items()

do
	local function private_list( class )
		if type( class ) ~= "table" or type( class.new ) ~= "function" or class.codx_private then
			return
		end
		local create = class.new
		class.codx_private = true
		class.new = function ( options, ... )
			if type( options ) == "table" and Engine.GetDvarString( "codx_pc_server" ) ~= "1" then
				options.isPrivateLobby = true
				options.isPublicLobby = false
			end
			return create( options, ... )
		end
	end

	local function private_lists()
		private_list( LUI.MemberScreen )
		private_list( LUI.UIMemberList )
	end

	private_lists()

	local function place_avatar()
		local controller = Engine.GetFirstActiveController() or 0
		local xuid = Engine.GetXUIDByController( controller )
		if xuid ~= nil and Cac and Cac.NotifyVirtualLobby then
			Cac.NotifyVirtualLobby( "member_select", xuid )
		end
	end
	local function watch_avatar( menu )
		if menu == nil then
			return
		end
		local fired = 0
		menu:registerEventHandler( "codx_place_avatar", function ( element, event )
			fired = fired + 1
			if fired <= 4 then
				pcall( place_avatar )
			end
		end )
		menu:addElement( LUI.UITimer.new( 2000, "codx_place_avatar", nil, false, menu ) )
	end
	local function private_lobby( build )
		return function ( ... )
			pcall( Engine.SetDvarBool, "xblive_privatematch", true )
			private_lists()
			local menu = build( ... )
			pcall( watch_avatar, menu )
			return menu
		end
	end
	local builder = LUI.MenuBuilder
	local types = builder and builder.m_types_build
	if type( types ) == "table" and type( types.menu_xboxlive_privatelobby ) == "function" then
		types.menu_xboxlive_privatelobby = private_lobby( types.menu_xboxlive_privatelobby )
	end
	if builder and type( builder.registerType ) == "function" then
		local register = builder.registerType
		builder.registerType = function ( name, build, ... )
			if name == "menu_xboxlive_privatelobby" and type( build ) == "function" then
				build = private_lobby( build )
			end
			local result = register( name, build, ... )
			private_lists()
			return result
		end
	end
end

local function hidden_button()
	return setmetatable( {}, {
		__index = function ()
			return function ()
			end
		end
	} )
end

local function removed_button( label, action )
	if type( action ) == "string" and string.find( action, "Leaderboard", 1, true ) then
		return true
	end
	if type( label ) ~= "string" then
		return false
	end
	local key = string.upper( label )
	return string.find( key, "LEADERBOARD", 1, true ) or string.find( key, "COD_POINTS", 1, true ) or string.find( key, "CODPOINTS", 1, true ) or string.find( key, "PURCHASE", 1, true )
end

local play_online = nil

local function hook_removed_buttons()
	if not LUI or type( LUI.MenuTemplate ) ~= "table" then
		return false
	end
	LUI.MenuTemplate.AddStoreButton = function ()
		return hidden_button()
	end
	LUI.MenuTemplate.CanShowStore = function ()
		return false
	end
	local add_button = LUI.MenuTemplate.AddButton
	LUI.MenuTemplate.AddButton = function ( menu, label, action, ... )
		if removed_button( label, action ) then
			return hidden_button()
		end
		local button = add_button( menu, label, action, ... )
		if label == "@PLATFORM_PLAY_ONLINE" or label == "@LUA_MENU_PLAY_ONLINE" or label == "@MENU_PLAY_ONLINE" then
			play_online = { button = button, action = action }
		end
		return button
	end
	return true
end

hook_removed_buttons()

local function hook_cod_points()
	if type( CoD ) ~= "table" then
		return false
	end
	CoD.IsCPEnabled = function ()
		return false
	end
	return true
end

hook_cod_points()

local function open_play_online()
	local target = play_online
	if not target or not target.button then
		return
	end
	local controller = Engine.GetFirstActiveController()
	local event = {
		name = "button_action",
		controller = controller
	}
	if type( target.action ) == "function" then
		target.action( target.button, event )
	elseif type( target.action ) == "string" then
		LUI.FlowManager.RequestAddMenu( target.button, target.action, true, controller )
	end
end

local function hook_play_online()
	if LUI.MPLobbyOnline then
		LUI.MPLobbyOnline.HandleBack = function ()
		end
	end
	local types = LUI.MenuBuilder and LUI.MenuBuilder.m_types_build
	if type( types ) ~= "table" or type( types.mp_main_menu ) ~= "function" then
		Engine.Exec( "set codx_lua_error \"play online: mp_main_menu not found\"" )
		return false
	end
	local original = types.mp_main_menu
	types.mp_main_menu = function ( ... )
		play_online = nil
		local menu = original( ... )
		if menu and LUI.UITimer then
			menu:addElement( LUI.UITimer.new( 250, "codx_open_play_online", nil, true ) )
			local opened = false
			menu:registerEventHandler( "codx_open_play_online", function ( element, event )
				if opened then
					return
				end
				opened = true
				local ok, problem = pcall( open_play_online )
				if not ok then
					Engine.Exec( "set codx_lua_error \"play online: " .. string.gsub( tostring( problem ), "[\";]", " " ) .. "\"" )
				end
			end )
		end
		return menu
	end
	return true
end

hook_play_online()

do
	local function codx_motd()
		return {
			title = codx_text( "CODX_MOTD_TITLE" ),
			content_long = Engine.GetDvarString( "motd" ),
			popup_image = "h1_motd_620x580_mp_graves",
			noHtml = true,
			debug_id = "motd_motd"
		}
	end
	local function seen_today( controller )
		return Engine.GetDvarString( "codx_motd_due" ) ~= "1"
	end
	local function mark_seen( controller )
		Engine.Exec( "set codx_motd_due 0" )
		Engine.Exec( "set codx_motd_seen 1" )
	end
	if LUI and type( LUI.MOTD ) == "table" then
		LUI.MOTD.TryForceOpenMOTD = function ()
			if Lobby.IsInPrivateParty() and not Lobby.IsPrivatePartyHost() then
				return false
			end
			local controller = Engine.GetFirstActiveController()
			if not Engine.IsProfileSignedIn( controller ) then
				return false
			end
			if seen_today( controller ) then
				return false
			end
			mark_seen( controller )
			LUI.FlowManager.RequestPopupMenu( nil, "motd_main", true, controller, false, {
				popupDataQueue = {
					codx_motd()
				}
			} )
			return true
		end
	else
		Engine.Exec( "set codx_lua_error \"motd: LUI.MOTD not found\"" )
	end
end

do
	local discord_link = "https://discord.gg/RjG4Whf"
	local featured = {
		{
			action_title = "Discord",
			title = "Discord",
			image = "h1_motd_360x200_mp_crash",
			popup_image = "h1_motd_620x580_mp_crash",
			text = function ()
				return codx_text( "CODX_FEATURED_DISCORD", discord_link )
			end
		},
		{
			action_title = "Custom Depot ^7System",
			title = "Custom Depot ^7System",
			image = "h1_motd_dlc_360x200_ch_mtx6_kits",
			popup_image = "h1_motd_dlc_620x580_ch_mtx6_kits",
			popup_action = "depot",
			text = function ()
				return "^3" .. codx_text( "CODX_FEATURED_DEPOT_SUB" ) .. "^7\n\n" .. codx_text( "CODX_FEATURED_DEPOT" )
			end
		},
		{
			action_title = "Mod Support",
			title = "Mod Support",
			image = "h1_motd_360x200_mp_countdown",
			popup_image = "h1_motd_620x580_mp_countdown",
			text = function ()
				return codx_text( "CODX_FEATURED_MODS" )
			end
		}
	}
	local function featured_message( index )
		local entry = featured[index]
		if not entry then
			return nil
		end
		return {
			messageID = 9000 + index,
			action = "popup",
			action_title = entry.action_title,
			title = entry.title,
			image = entry.image,
			content_short = entry.short and entry.short() or "",
			content_long = entry.text(),
			popup_action = entry.popup_action or "",
			popup_image = entry.popup_image,
			noHtml = true
		}
	end
	local zero_based = false
	if Engine and type( Engine.MarketingGetMessage ) == "function" and LUI and LUI.MarketingLocation then
		local original = Engine.MarketingGetMessage
		Engine.MarketingGetMessage = function ( controller, location, index, ... )
			local message = original( controller, location, index, ... )
			if message ~= nil or location ~= LUI.MarketingLocation.Featured or type( index ) ~= "number" then
				return message
			end
			if index == 0 then
				zero_based = true
			end
			return featured_message( zero_based and index + 1 or index )
		end
	else
		Engine.Exec( "set codx_lua_error \"featured: Engine.MarketingGetMessage not found\"" )
	end
end

do
	local types = LUI.MenuBuilder.m_types_build
	local original = type( types ) == "table" and types.OperatorMenu
	if type( original ) == "function" then
		types.OperatorMenu = function ( ... )
			local template = LUI.MenuTemplate
			local add_button = template.AddButton
			local added = false
			template.AddButton = function ( menu, label, ... )
				local button = add_button( menu, label, ... )
				if label == "@MPUI_PRESTIGE" and not added then
					added = true
					add_button( menu, "@CODX_STATS_CAPS", "codx_stats_menu" )
				end
				return button
			end
			if Engine.GetDvarString( "codx_pc_server" ) ~= "1" then
				pcall( Engine.SetDvarBool, "xblive_privatematch", false )
			end
			local ok, menu = pcall( original, ... )
			template.AddButton = add_button
			if not ok then
				error( menu, 0 )
			end
			if not added and menu and type( menu.AddButton ) == "function" then
				menu:AddButton( "@CODX_STATS_CAPS", "codx_stats_menu" )
				Engine.Exec( "set codx_lua_error \"stats button: prestige button not seen, added at the end\"" )
			end
			return menu
		end
	else
		Engine.Exec( "set codx_lua_error \"stats button: OperatorMenu not found\"" )
	end
end

do
	local function chosen_name( name )
		if type( name ) ~= "string" or name == "" then
			return name
		end
		local psn = Engine.GetDvarString( "codx_psn_name" )
		if psn == "" or name ~= psn then
			return name
		end
		local chosen = Engine.GetDvarString( "name" )
		if chosen == "" then
			return name
		end
		return chosen
	end
	local function is_local( name )
		if type( name ) ~= "string" or name == "" then
			return false
		end
		return name == Engine.GetDvarString( "codx_psn_name" ) or name == Engine.GetDvarString( "name" )
	end
	local wrapped = 0
	local libraries = { rawget( _G, "Lobby" ), rawget( _G, "Engine" ), rawget( _G, "Party" ) }
	for index = 1, 3, 1 do
		local library = libraries[index]
		if type( library ) == "table" and type( library.GetMemberName ) == "function" then
			local original = library.GetMemberName
			library.GetMemberName = function ( ... )
				return chosen_name( original( ... ) )
			end
			if type( library.GetMemberClanTag ) == "function" then
				local original_tag = library.GetMemberClanTag
				library.GetMemberClanTag = function ( ... )
					local tag = original_tag( ... )
					local ok, name = pcall( original, ... )
					if ok and is_local( name ) and Engine.GetDvarString( "codx_clan_tag" ) ~= nil then
						return Engine.GetDvarString( "codx_clan_tag" )
					end
					return tag
				end
			end
			wrapped = wrapped + 1
		end
	end
	if wrapped == 0 then
		Engine.Exec( "set codx_lua_error \"name: GetMemberName not found\"" )
	end
end

do
	local function copy_table( source )
		local copy = {}
		for key, value in pairs( source ) do
			copy[key] = value
		end
		return copy
	end
	local function exit_item( anchor )
		local item = copy_table( anchor )
		item.id = "main_choose_exit_button"
		item.properties = copy_table( anchor.properties or {} )
		item.properties.text = codx_text( "LUA_MENU_EXIT_GAME" )
		item.properties.button_text = item.properties.text
		item.properties.button_action_func = MBh.PopupMenu( "codx_quit_popmenu", false, false )
		return item
	end
	local function with_exit( list )
		if type( list ) ~= "table" then
			return list
		end
		local anchor = nil
		local exit = nil
		for index = 1, #list, 1 do
			local item = list[index]
			if type( item ) == "table" then
				if item.id == "main_choose_exit_button" then
					exit = item
				elseif item.id == "main_choose_cancel_button" or anchor == nil then
					anchor = item
				end
			end
		end
		if exit == nil and anchor ~= nil then
			exit = exit_item( anchor )
			list[#list + 1] = exit
		end
		if exit ~= nil and Engine.GetDvarString( "codx_launch_mp" ) == "1" then
			return { exit }
		end
		return list
	end
	local choose_hooked = false
	local function hook_choose_exe()
		if choose_hooked then
			return
		end
		local popups = package and package.loaded and package.loaded["LUI.mp_menus.MPPopups"]
		if type( popups ) ~= "table" and LUI.mp_menus then
			popups = LUI.mp_menus.MPPopups
		end
		if type( popups ) ~= "table" or type( popups.MainChooseExeChildrenFeeder ) ~= "function" then
			return
		end
		local original = popups.MainChooseExeChildrenFeeder
		popups.MainChooseExeChildrenFeeder = function ( ... )
			return with_exit( original( ... ) )
		end
		choose_hooked = true
	end
	hook_choose_exe()
	local flow = LUI and LUI.FlowManager
	if flow and type( flow.RequestPopupMenu ) == "function" then
		local request = flow.RequestPopupMenu
		flow.RequestPopupMenu = function ( menu, name, ... )
			if name == "main_choose_exe_popup_menu" and Engine.GetDvarString( "codx_launch_mp" ) == "1" then
				name = "codx_quit_popmenu"
			end
			if name == "main_choose_exe_popup_menu" then
				hook_choose_exe()
				if not choose_hooked then
					Engine.Exec( "set codx_lua_error \"exit game: MainChooseExeChildrenFeeder not found\"" )
				end
			end
			if name == "motd_main" then
				if Engine.GetDvarString( "codx_motd_due" ) ~= "1" then
					return nil
				end
				Engine.Exec( "set codx_motd_due 0" )
				Engine.Exec( "set codx_motd_seen 1" )
			end
			return request( menu, name, ... )
		end
	else
		Engine.Exec( "set codx_lua_error \"motd: RequestPopupMenu not found\"" )
	end
end

do
	local function open_requested()
		local ok, name = pcall( Engine.GetDvarString, "codx_lui_open" )
		if not ok or name == nil or name == "" then
			return
		end
		Engine.Exec( "set codx_lui_open \"\"" )
		local opener = LUI.FlowManager.RequestAddMenu
		if string.find( name, "_popmenu$" ) then
			opener = LUI.FlowManager.RequestPopupMenu
		end
		local opened, failure = pcall( opener, nil, name, string.find( name, "_popmenu$" ) ~= nil, Engine.GetFirstActiveController(), false )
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

do
	local function text( name )
		local ok, value = pcall( Engine.GetDvarString, name )
		if ok and type( value ) == "string" then
			return value
		end
		return ""
	end

	local function award( controller, ref )
		local ok, value = pcall( Engine.GetPlayerData, controller, CoD.StatsGroup.Common, "awards", ref )
		return ok and tonumber( value ) or 0
	end

	local function medal_refs()
		local refs = {}
		if type( AwardsTable ) ~= "table" or type( AAR ) ~= "table" then
			return refs
		end
		local row = 0
		while true do
			local ok, ref = pcall( Engine.TableLookupByRow, AwardsTable.File, row, AwardsTable.Cols.Ref )
			if not ok or not ref or ref == "" then
				break
			end
			local medal_ok, medal = pcall( AAR.GetAwardIsMedal, ref )
			if medal_ok and medal then
				refs[#refs + 1] = ref
			end
			row = row + 1
		end
		return refs
	end

	local function parse_base( value )
		local base = {}
		for ref, count in string.gmatch( value, "([^=;]+)=(%d+)" ) do
			base[ref] = tonumber( count )
		end
		return base
	end

	local function match_key( controller, medals )
		local parts = {}
		local ok, map = pcall( AAR.GetMapRefName, controller )
		parts[1] = ok and tostring( map ) or ""
		local duration_ok, duration = pcall( AAR.GetGameDuration, controller )
		parts[2] = duration_ok and tostring( duration ) or ""
		for index = 1, #medals, 1 do
			parts[#parts + 1] = tostring( medals[index].id ) .. tostring( medals[index].count )
		end
		return table.concat( parts, "," )
	end

	local function keep_medals()
		local controller = Engine.GetFirstActiveController()
		if controller == nil or type( AAR ) ~= "table" or type( AAR.GetLastMatchMedals ) ~= "function" then
			return
		end
		local base_text = text( "codx_medals_base" )
		local ok, medals = pcall( AAR.GetLastMatchMedals, controller )
		if ok and type( medals ) == "table" and #medals > 0 and base_text ~= "" then
			local key = match_key( controller, medals )
			if key ~= text( "codx_medals_match" ) then
				local base = parse_base( base_text )
				local set = Engine.SetPlayerDataEx or Engine.SetPlayerData
				for index = 1, #medals, 1 do
					local ref = medals[index].id
					local wanted = ( base[ref] or 0 ) + ( tonumber( medals[index].count ) or 0 )
					if award( controller, ref ) < wanted then
						pcall( set, controller, CoD.StatsGroup.Common, "awards", ref, wanted )
					end
				end
				pcall( Engine.Exec, "set codx_medals_match \"" .. string.gsub( key, "\"", "" ) .. "\"" )
			end
		end
		local parts = {}
		local refs = medal_refs()
		for index = 1, #refs, 1 do
			local count = award( controller, refs[index] )
			if count > 0 then
				parts[#parts + 1] = refs[index] .. "=" .. math.floor( count )
			end
		end
		parts[#parts + 1] = "codx=" .. #refs
		pcall( Engine.Exec, "set codx_medals_base \"" .. table.concat( parts, ";" ) .. "\"" )
	end

	local function run()
		local ok, problem = pcall( keep_medals )
		if not ok then
			pcall( Engine.Exec, "set codx_lua_error \"medals: " .. string.gsub( tostring( problem ), "\"", "'" ) .. "\"" )
		end
	end

	local root = Engine.GetLuiRoot()
	if root then
		local host = LUI.UIElement.new()
		host.id = "codx_medals_host"
		host:registerEventHandler( "codx_medals_run", function ( element )
			run()
			element:close()
		end )
		host:addElement( LUI.UITimer.new( 2000, "codx_medals_run", nil, true, host ) )
		root:addElement( host )
	else
		run()
	end
end
