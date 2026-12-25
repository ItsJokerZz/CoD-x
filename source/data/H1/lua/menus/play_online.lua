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
						local popup = codx_menus.popup_name( "main_choose_exe_popup_menu" )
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
				codx_report( "lobby refresh", problem )
			end
			local mods = add_button( menu, "@CODX_MODS", "codx_mods_menu" )
			local ordered, order_problem = pcall( order_play_online, mods )
			if not ordered then
				codx_report( "play online order", order_problem )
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
		codx_report( "play online", "menu_xboxlive not found" )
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
		return codx_menus.hidden_button()
	end
	LUI.MenuTemplate.CanShowStore = function ()
		return false
	end
	local add_button = LUI.MenuTemplate.AddButton
	LUI.MenuTemplate.AddButton = function ( menu, label, action, ... )
		if removed_button( label, action ) then
			return codx_menus.hidden_button()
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
		codx_report( "play online", "mp_main_menu not found" )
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
					codx_report( "play online", problem )
				end
			end )
		end
		return menu
	end
	return true
end

hook_play_online()
