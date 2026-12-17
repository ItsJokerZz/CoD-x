local function relabel( item )
	local rework = reworked_buttons[item.id]
	if rework then
		rework( item )
	end
	local change = relabeled_buttons[item.id]
	if not change or type( item.properties ) ~= "table" then
		return
	end
	item.properties.button_text = change.text
	if change.desc then
		item.properties.desc_text = change.desc
	end
	if change.action then
		item.properties.button_action_func = change.action
	end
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
	for rule = 1, #appended_buttons, 1 do
		local append = appended_buttons[rule]
		if not present[append.id] and ( not append.only or append.only() ) then
			for index = #result, 1, -1 do
				local item = result[index]
				if type( item ) == "table" and item.id and append.when_any[item.id] then
					table.insert( result, index + 1, append.make( item ) )
					present[append.id] = true
					break
				end
			end
		end
	end
	return result
end

local function filter_buttons( list )
	if type( list ) ~= "table" then
		return list
	end
	local kept = {}
	for index = 1, #list, 1 do
		local item = list[index]
		local hidden = false
		if type( item ) == "table" and item.id then
			hidden = hidden_buttons[item.id]
			if type( hidden ) == "function" then
				hidden = hidden()
			end
			if not hidden then
				relabel( item )
			end
		end
		if not hidden then
			kept[#kept + 1] = item
		end
	end
	return add_buttons( kept )
end

local function filter_children( list )
	if type( list ) ~= "table" then
		return
	end
	for index = #list, 1, -1 do
		local item = list[index]
		if type( item ) == "table" and item.id then
			local hidden = hidden_buttons[item.id]
			if type( hidden ) == "function" then
				hidden = hidden()
			end
			if hidden then
				table.remove( list, index )
			end
		end
	end
end

local function hide_widgets()
	if not LUI or not LUI.MenuBuilder or type( LUI.MenuBuilder.m_definitions ) ~= "table" then
		return
	end
	for index = 1, #hidden_widgets, 1 do
		LUI.MenuBuilder.m_definitions[hidden_widgets[index]] = function ()
			return {
				type = "UIElement"
			}
		end
	end
end

local popup_hooked = false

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
	if popup_hooked then
		return true
	end
	local popups = package and package.loaded and package.loaded["LUI.mp_menus.MPPopups"]
	if type( popups ) ~= "table" and LUI.mp_menus then
		popups = LUI.mp_menus.MPPopups
	end
	if type( popups ) ~= "table" or type( popups.MainChooseExeChildrenFeeder ) ~= "function" then
		return false
	end
	local original = popups.MainChooseExeChildrenFeeder
	popups.MainChooseExeChildrenFeeder = function ( ... )
		return exit_only( filter_buttons( original( ... ) ) )
	end
	popup_hooked = true
	return true
end

local camo_hooked = false

local function cosmetic_kind( ... )
	local args = { ... }
	for index = 1, select( "#", ... ), 1 do
		if args[index] == "camo" or args[index] == "reticle" then
			return args[index]
		end
	end
	return nil
end

local cosmetic_dvars = {
	camo = "cg_unlockall_camos_mp",
	reticle = "cg_unlockall_reticles_mp"
}

local function wrap_complete( cac, name, dvar )
	local complete = cac[name]
	if type( complete ) ~= "function" then
		return
	end
	cac[name] = function ( ... )
		if Engine.GetDvarBool( dvar ) then
			return true
		end
		return complete( ... )
	end
end

local function hook_camos()
	if camo_hooked then
		return true
	end
	local cac = rawget( _G, "Cac" )
	if type( cac ) ~= "table" or type( cac.IsCamoOrReticleUnlocked ) ~= "function" then
		return false
	end
	local unlocked = cac.IsCamoOrReticleUnlocked
	cac.IsCamoOrReticleUnlocked = function ( ... )
		local kind = cosmetic_kind( ... )
		if kind and Engine.GetDvarBool( cosmetic_dvars[kind] ) then
			return true
		end
		return unlocked( ... )
	end
	wrap_complete( cac, "IsCamoChallengeComplete", cosmetic_dvars.camo )
	wrap_complete( cac, "IsReticleChallengeComplete", cosmetic_dvars.reticle )
	camo_hooked = true
	return true
end

local prestige_hooked = false

local function hook_prestige()
	if prestige_hooked then
		return true
	end
	local cac = rawget( _G, "Cac" )
	if type( cac ) ~= "table" or type( cac.GetPrestigeLevel ) ~= "function" then
		return false
	end
	local function saved_prestige()
		local ok, saved = pcall( Engine.GetDvarInt, "codx_stats_prestige_now" )
		return ok and tonumber( saved ) or nil
	end
	local counted = cac.GetPrestigeLevel
	cac.GetPrestigeLevel = function ( ... )
		local value = counted( ... )
		local saved = saved_prestige()
		if saved and type( value ) == "number" and saved > value then
			return saved
		end
		return value
	end
	local member = cac.GetSquadMemberPrestigeLevel
	if type( member ) == "function" then
		cac.GetSquadMemberPrestigeLevel = function ( ... )
			local value = member( ... )
			local saved = saved_prestige()
			if saved and saved > 10 and type( value ) == "number" and value > 0 then
				return saved
			end
			return value
		end
	end
	prestige_hooked = true
	return true
end

local motd_hooked = false

local function codx_open_motd()
	if Lobby.IsInPrivateParty() and not Lobby.IsPrivatePartyHost() then
		return false
	end
	local controller = Engine.GetFirstActiveController()
	if not Engine.IsProfileSignedIn( controller ) then
		return false
	end
	local utils = package.loaded["LUI.mp_menus.MOTDUtils"]
	if type( utils ) == "table" and type( utils.HasSeenWelcomeScreen ) == "function" and type( utils.SetHasSeenWelcomeScreen ) == "function" and not utils.HasSeenWelcomeScreen( controller ) then
		pcall( utils.SetHasSeenWelcomeScreen, controller )
	end
	if type( utils ) == "table" and type( utils.HasSeenMOTDToday ) == "function" and utils.HasSeenMOTDToday( controller ) then
		return false
	end
	if Engine.GetDvarString( "motd" ) == "" then
		return false
	end
	if type( utils ) == "table" and type( utils.SetHasSeenMOTDToday ) == "function" then
		pcall( utils.SetHasSeenMOTDToday, controller )
	end
	LUI.FlowManager.RequestPopupMenu( nil, "motd_main", false, controller, false, {
		layoutQueue = {
			"motd"
		}
	} )
	return true
end

local function hook_motd()
	if motd_hooked then
		return true
	end
	local utils = package.loaded["LUI.mp_menus.MOTDUtils"]
	if type( utils ) ~= "table" or type( utils.TryForceOpenMOTD ) ~= "function" then
		return false
	end
	utils.TryForceOpenMOTD = codx_open_motd
	if rawget( _G, "TryForceOpenMOTD" ) ~= nil then
		rawset( _G, "TryForceOpenMOTD", codx_open_motd )
	end
	motd_hooked = true
	return true
end

local function hook_build_items()
	if not LUI or not LUI.MenuBuilder or type( LUI.MenuBuilder.buildItems ) ~= "function" then
		return false
	end
	local original = LUI.MenuBuilder.buildItems
	LUI.MenuBuilder.buildItems = function ( def, ... )
		kbm.refresh()
		hook_popup_feeders()
		hook_camos()
		hook_prestige()
		hook_motd()
		if type( def ) == "table" then
			filter_children( def.children )
		end
		if type( def ) == "table" and type( def.childrenFeeder ) == "function" then
			local feeder = def.childrenFeeder
			def.childrenFeeder = function ( ... )
				return filter_buttons( feeder( ... ) )
			end
		end
		return original( def, ... )
	end
	return true
end

local function hook_build_add_child()
	if not LUI or not LUI.MenuBuilder or type( LUI.MenuBuilder.BuildAddChild ) ~= "function" then
		return false
	end
	local original = LUI.MenuBuilder.BuildAddChild
	LUI.MenuBuilder.BuildAddChild = function ( parent, def, ... )
		if type( def ) == "table" and def.id == pause_mute_id then
			return nil
		end
		if type( def ) == "table" and def.id == "btn_MPTeamChange_3" then
			local pc_server = Engine.GetDvarString( "codx_ks_selected" )
			if type( pc_server ) == "string" and pc_server ~= "" then
				return nil
			end
		end
		local child = original( parent, def, ... )
		if type( def ) == "table" and def.id == pause_quit_after and parent then
			pcall( original, parent, pause_gap_def( parent ) )
			local ok, failure = pcall( original, parent, pause_quit_def( def ) )
			if not ok then
				local reason = string.gsub( tostring( failure ), "\"", "'" )
				pcall( Engine.Exec, "set codx_lua_error \"pause quit row: " .. string.sub( reason, 1, 180 ) .. "\"" )
			end
		end
		return child
	end
	return true
end

local frontend_only_types = {
	"online_friends_widget"
}

local function frontend_only()
	if not LUI or not LUI.MenuBuilder or type( LUI.MenuBuilder.m_types ) ~= "table" then
		return false
	end
	local types = LUI.MenuBuilder.m_types
	local wrapped = 0
	for index = 1, #frontend_only_types, 1 do
		local name = frontend_only_types[index]
		local original = rawget( types, name )
		if type( original ) == "function" then
			rawset( types, name, function ( ... )
				if Engine.InFrontend() then
					return original( ... )
				end
				return LUI.UIElement.new()
			end )
			wrapped = wrapped + 1
		end
	end
	local helper = LUI.ButtonHelperText and LUI.ButtonHelperText.CommonEvents
	local element = LUI.UIElement
	if type( helper ) ~= "table" or type( helper.addFriendsButton ) ~= "table" or type( helper.removeFriendsButton ) ~= "table" or type( element ) ~= "table" or type( element.processEvent ) ~= "function" then
		return false
	end
	local add_friends = helper.addFriendsButton
	local remove_friends = helper.removeFriendsButton
	local process = element.processEvent
	element.processEvent = function ( self, event, ... )
		if event == add_friends and not Engine.InFrontend() then
			return process( self, remove_friends, ... )
		end
		return process( self, event, ... )
	end
	return wrapped == #frontend_only_types
end

hide_widgets()

frontend_only()

do
	local PING_HEADER_WIDTH = 32
	local PING_ROW_WIDTH = 40
	local SCORELIST_WIDTH = 325
	local SCORELIST_HEIGHT = 500
	local SCORELIST_RIGHT = -10

	local function ping_column( list )
		if type( list ) ~= "table" then
			return
		end
		local count = #list
		if count < 1 then
			return
		end
		for index = 1, count do
			local column = list[index]
			if type( column ) ~= "table" or type( column[2] ) ~= "string" or type( column[3] ) ~= "number" or type( column[4] ) ~= "number" then
				return
			end
			if column[2] == "ping" then
				return
			end
		end
		list[count + 1] = { Engine.Localize( "@CODX_PING" ), "ping", PING_HEADER_WIDTH, PING_ROW_WIDTH }
	end

	local function hook_scoreboard()
		local base_ipairs = rawget( _G, "ipairs" )
		local hooked = false
		for name, module in pairs( package.loaded ) do
			if type( name ) == "string" and type( module ) == "table" and string.find( string.lower( name ), "scorelisthud", 1, true ) then
				if not rawget( module, "codxPing" ) then
					rawset( module, "codxPing", true )
					rawset( module, "ipairs", function ( list )
						pcall( ping_column, list )
						return base_ipairs( list )
					end )
				end
				hooked = true
			end
		end
		return hooked
	end

	local function wide_state( width, alpha )
		return {
			topAnchor = true,
			leftAnchor = false,
			bottomAnchor = false,
			rightAnchor = true,
			top = 0,
			height = SCORELIST_HEIGHT,
			right = SCORELIST_RIGHT,
			width = width,
			alpha = alpha
		}
	end

	local function widen( hud )
		hud:registerAnimationState( "codx_active", wide_state( SCORELIST_WIDTH + PING_ROW_WIDTH, 1 ) )
		local animate = hud.animateToState
		hud.animateToState = function ( self, name, ... )
			if name == "active" then
				name = "codx_active"
			end
			return animate( self, name, ... )
		end
	end

	local function widen_scoreboard()
		local types = LUI.MenuBuilder and LUI.MenuBuilder.m_types
		local build = type( types ) == "table" and rawget( types, "scorelistHudDef" )
		if type( build ) ~= "function" or rawget( types, "codxPingWide" ) then
			return
		end
		rawset( types, "codxPingWide", true )
		rawset( types, "scorelistHudDef", function ( ... )
			local hud = build( ... )
			local ok, failure = pcall( widen, hud )
			if not ok then
				local report = "scoreboard not widened: " .. string.gsub( tostring( failure ), "\"", "'" )
				pcall( Engine.Exec, "set codx_lua_error \"" .. string.sub( report, 1, 200 ) .. "\"" )
			end
			return hud
		end )
	end

	pcall( widen_scoreboard )

	if not hook_scoreboard() and LUI.MenuBuilder and type( LUI.MenuBuilder.registerType ) == "function" then
		local register = LUI.MenuBuilder.registerType
		local done = false
		LUI.MenuBuilder.registerType = function ( ... )
			local result = register( ... )
			if not done then
				done = hook_scoreboard()
			end
			pcall( widen_scoreboard )
			return result
		end
	end
end

hook_build_add_child()

hook_popup_feeders()

hook_camos()

hook_prestige()

Engine.AnyoneHasAliensDLC = function ( ... )
	return true
end

Engine.AnyoneHasSeasonPass = function ( ... )
	return true
end

do
	local request_popup = LUI.FlowManager.RequestPopupMenu
	LUI.FlowManager.RequestPopupMenu = function ( self, menu, ... )
		if menu == "main_choose_exe_popup_menu" and Engine.GetDvarString( "codx_launch_mp" ) == "1" then
			menu = "codx_quit_popmenu"
		end
		if menu == "motd_main" then
			local options = select( 4, ... )
			if type( options ) == "table" and type( options.layoutQueue ) == "table" then
				local kept = {}
				for index = 1, #options.layoutQueue, 1 do
					if options.layoutQueue[index] == "motd" then
						kept[#kept + 1] = "motd"
					end
				end
				if #kept == 0 then
					return nil
				end
				options.layoutQueue = kept
			end
		end
		return request_popup( self, menu, ... )
	end
end

hook_motd()

hook_build_items()
