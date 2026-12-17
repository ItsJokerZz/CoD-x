local stats_toggles = {
	{
		dvar = "cg_unlockall_weapons",
		text = "@CODX_STATS_UNLOCK_WEAPONS",
		desc = "@CODX_STATS_UNLOCK_WEAPONS_RANK_DESC"
	},
	{
		dvar = "cg_unlockall_attachments",
		text = "@CODX_STATS_UNLOCK_ATTACHMENTS",
		desc = "@CODX_STATS_UNLOCK_ATTACHMENTS_RANK_DESC"
	},
	{
		dvar = "cg_unlockall_reticles",
		text = "@CODX_STATS_UNLOCK_RETICLES",
		desc = "@CODX_STATS_UNLOCK_RETICLES_RANK_DESC"
	},
	{
		dvar = "cg_unlockall_scorestreaks",
		text = "@CODX_STATS_UNLOCK_SCORESTREAKS",
		desc = "@CODX_STATS_UNLOCK_SCORESTREAKS_DESC"
	},
	{
		dvar = "cg_unlockall_perks",
		text = "@CODX_STATS_UNLOCK_PERKS",
		desc = "@CODX_STATS_UNLOCK_PERKS_RANK_DESC"
	},
	{
		dvar = "cg_unlockall_items",
		text = "@CODX_STATS_UNLOCK_ITEMS",
		desc = "@CODX_STATS_UNLOCK_ITEMS_RANK_DESC"
	},
	{
		dvar = "cg_unlockall_loot",
		text = "@CODX_STATS_UNLOCK_LOOT",
		desc = "@CODX_STATS_UNLOCK_LOOT_DESC"
	},
	{
		dvar = "cg_unlockall_challenges",
		text = "@CODX_STATS_UNLOCK_CHALLENGES",
		desc = "@CODX_STATS_UNLOCK_CHALLENGES_DESC"
	},
	{
		dvar = "cg_unlockall_camos",
		text = "@CODX_STATS_UNLOCK_CAMOS",
		desc = "@CODX_STATS_UNLOCK_CAMOS_RANK_DESC"
	},
	{
		dvar = "cg_unlockall_classes",
		text = "@CODX_STATS_UNLOCK_CLASS_SLOTS",
		desc = "@CODX_STATS_UNLOCK_CLASS_SLOTS_RANK_DESC"
	},
	{
		dvar = "cg_unlimited_supply_drops",
		text = "@CODX_STATS_UNLIMITED_SUPPLY_DROPS",
		desc = "@CODX_STATS_UNLIMITED_SUPPLY_DROPS_DESC"
	},
	{
		dvar = "cg_unlimited_advanced_drops",
		text = "@CODX_STATS_UNLIMITED_ADVANCED_SUPPLY_DROPS",
		desc = "@CODX_STATS_UNLIMITED_ADVANCED_SUPPLY_DROPS_DESC"
	}
}

local stats_group = function ()
	return CoD.StatsGroup.Ranked
end

local function dvar_text( name )
	local ok, value = pcall( Engine.GetDvarString, name )
	if ok and type( value ) == "string" then
		return value
	end
	return ""
end

local function player_xp( controller )
	return math.floor( tonumber( Engine.GetPlayerDataMPXP( controller, stats_group(), "experience" ) ) or 0 )
end

local function player_prestige( controller )
	return tonumber( Engine.GetPlayerDataEx( controller, stats_group(), "prestige" ) ) or 0
end

local function max_rank()
	return tonumber( Rank.GetMaxRank() ) or 0
end

local function max_prestige()
	local ok, value = pcall( Lobby.GetMaxPrestigeLevel )
	return math.max( 31, ok and tonumber( value ) or 0 )
end

local function stats_log( text )
	Engine.Exec( "set codx_stats_log \"" .. string.gsub( tostring( text ), "\"", "'" ) .. "\"" )
end

local function player_level( controller )
	local xp = player_xp( controller )
	local level = 1
	for rank = 0, max_rank(), 1 do
		local low = tonumber( Rank.GetRankMinXP( rank ) )
		if low and low <= xp then
			level = rank + 1
		end
	end
	return level
end

local function level_xp( level )
	local top = max_rank()
	if level - 1 >= top then
		return tonumber( Rank.GetRankMaxXP( top ) ) or 0
	end
	return tonumber( Rank.GetRankMinXP( level - 1 ) ) or 0
end

local function write_xp( controller, target )
	local stored = tonumber( Engine.GetPlayerDataEx( controller, stats_group(), "experience" ) ) or 0
	Engine.SetPlayerDataEx( controller, stats_group(), "experience", stored + target - player_xp( controller ) )
end

local function write_prestige( controller, value )
	Engine.SetPlayerDataEx( controller, stats_group(), "prestige", value )
end

local function stats_change( controller, apply )
	local prestige = player_prestige( controller )
	local xp = player_xp( controller )
	apply()
	Engine.Exec( "set codx_stats_earn \"" .. prestige .. " " .. xp .. " " .. player_xp( controller ) .. "\"" )
end

local stats_pickers = {
	{
		name = "prestige",
		text = "@CODX_STATS_PRESTIGE",
		desc = "@CODX_STATS_PRESTIGE_RANK_DESC",
		low = function ()
			return 0
		end,
		high = max_prestige,
		get = player_prestige,
		set = write_prestige
	},
	{
		name = "level",
		text = "@CODX_STATS_RANK_LEVEL",
		desc = "@CODX_STATS_RANK_LEVEL_RANK_DESC",
		low = function ()
			return 1
		end,
		high = function ()
			return max_rank() + 1
		end,
		get = player_level,
		set = function ( controller, value )
			write_xp( controller, level_xp( value ) )
		end
	}
}

local function picker_step( picker, controller, step )
	local ok, err = pcall( function ()
		local before = picker.get( controller )
		local value = before + step
		if value > picker.high() then
			value = picker.low()
		elseif value < picker.low() then
			value = picker.high()
		end
		stats_change( controller, function ()
			picker.set( controller, value )
		end )
	end )
	if not ok then
		stats_log( picker.name .. " change failed: " .. tostring( err ) )
	end
end

local function picker_text( picker, controller )
	local ok, value = pcall( picker.get, controller )
	return ok and tostring( value ) or "?"
end

local function stats_on( toggle )
	return Engine.GetDvarBool( toggle.dvar ) == true
end

local function stats_apply( toggle, on )
	if toggle.apply then
		pcall( toggle.apply, Engine.GetFirstActiveController(), on )
	end
end

local function stats_flip( toggle )
	local on = not stats_on( toggle )
	Engine.SetDvarBool( toggle.dvar, on )
	stats_apply( toggle, on )
end

local function stats_modified()
	if dvar_text( "codx_stats_earned" ) == "1" then
		return true
	end
	for index = 1, #stats_toggles, 1 do
		if stats_on( stats_toggles[index] ) then
			return true
		end
	end
	return false
end

local function stats_reset( element, event )
	local controller = event and event.controller or Engine.GetFirstActiveController()
	local prestige, xp, xp_set = string.match( dvar_text( "codx_stats_earned_values" ), "^(%-?%d+) (%-?%d+) (%-?%d+)$" )
	if prestige then
		local gained = math.max( 0, player_xp( controller ) - tonumber( xp_set ) )
		write_prestige( controller, tonumber( prestige ) )
		write_xp( controller, tonumber( xp ) + gained )
	end
	for index = 1, #stats_toggles, 1 do
		Engine.SetDvarBool( stats_toggles[index].dvar, false )
		stats_apply( stats_toggles[index], false )
	end
	Engine.Exec( "set codx_stats_reset_earned 1" )
	LUI.FlowManager.RequestLeaveMenu( element )
end

local function stats_guard( menu, action )
	return function ( element, event )
		if menu ~= nil and menu.codxSettled == true then
			action( element, event )
		end
	end
end

local function add_select( menu, text, desc, display, left, right )
	left = stats_guard( menu, left )
	right = stats_guard( menu, right )
	local properties = {
		variant = GenericButtonSettings.Variants.Select,
		button_text = Engine.Localize( text ),
		desc_text = Engine.Localize( desc ),
		button_display_func = display,
		button_left_func = left,
		button_right_func = right
	}
	if Engine.IsCurrentGen() and Engine.IsMultiplayer() then
		properties.height = 32
	end
	LUI.MenuBuilder.BuildAddChild( menu.list, {
		type = "UIGenericButton",
		id = menu.type .. "_button_" .. menu.list.buttonCount,
		properties = properties
	} )
	menu.list.buttonCount = menu.list.buttonCount + 1
end

local function stats_menu( root, properties )
	local controller = type( properties ) == "table" and ( properties.exclusiveController or properties.controller ) or nil
	if type( controller ) ~= "number" then
		controller = Engine.GetFirstActiveController()
	end
	for index = 1, #stats_toggles, 1 do
		local toggle = stats_toggles[index]
		if toggle.apply and stats_on( toggle ) then
			pcall( toggle.apply, controller, true )
		end
	end
	local menu = LUI.MenuTemplate.new( root, {
		menu_title = "@CODX_STATS_CAPS",
		menu_width = GenericMenuDims.menu_right_wide - GenericMenuDims.menu_left,
		menu_height = 548
	} )
	menu.codxSettled = false
	menu:registerEventHandler( "codx_stats_settle", function ( element, event )
		element.codxSettled = true
	end )
	menu:addElement( LUI.UITimer.new( 400, "codx_stats_settle", nil, true ) )
	for index = 1, #stats_pickers, 1 do
		local picker = stats_pickers[index]
		add_select( menu, picker.text, picker.desc, function ( element, event )
			return picker_text( picker, controller )
		end, function ( element, event )
			picker_step( picker, controller, -1 )
		end, function ( element, event )
			picker_step( picker, controller, 1 )
		end )
	end
	for index = 1, #stats_toggles, 1 do
		local toggle = stats_toggles[index]
		local flip = function ( element, event )
			stats_flip( toggle )
		end
		add_select( menu, toggle.text, toggle.desc, function ( element, event )
			return Engine.Localize( stats_on( toggle ) and "@LUA_MENU_ENABLED" or "@LUA_MENU_DISABLED" )
		end, flip, flip )
	end
	if stats_modified() then
		menu:AddButton( "@CODX_STATS_RESET_EARNED", stats_guard( menu, stats_reset ), nil, false, nil, {
			desc_text = Engine.Localize( "@CODX_STATS_RESET_EARNED_RANK_DESC" )
		} )
	end
	local described = pcall( function ()
		menu:AddBottomDescription( menu:InitScrolling() )
	end )
	if not described then
		pcall( function ()
			menu:AddMenuDescription( 2 )
		end )
	end
	menu:AddBackButton()
	return menu
end

local function challenges_on()
	return Engine.GetDvarBool( "cg_unlockall_challenges" ) == true
end

local function challenge_tiers( ref )
	if type( ref ) ~= "string" or string.find( ref, "^ch_daily_" ) or type( GetChallengeTierCount ) ~= "function" then
		return 0
	end
	local ok, tiers = pcall( GetChallengeTierCount, ref )
	return ok and tonumber( tiers ) or 0
end

local function hook_challenges()
	if not Engine or type( Engine.GetChallengeState ) ~= "function" or type( Engine.GetChallengeProgress ) ~= "function" then
		return
	end
	local stock_state = Engine.GetChallengeState
	local stock_progress = Engine.GetChallengeProgress
	Engine.GetChallengeState = function ( controller, ref, ... )
		if challenges_on() then
			local tiers = challenge_tiers( ref )
			if tiers > 0 then
				return tiers + 1
			end
		end
		return stock_state( controller, ref, ... )
	end
	Engine.GetChallengeProgress = function ( controller, ref, ... )
		if challenges_on() and type( GetChallengeTarget ) == "function" then
			local tiers = challenge_tiers( ref )
			if tiers > 0 then
				local ok, target = pcall( GetChallengeTarget, ref, tiers )
				if ok and tonumber( target ) then
					return tonumber( target )
				end
			end
		end
		return stock_progress( controller, ref, ... )
	end
end

hook_challenges()


local function classes_on()
	return Engine.GetDvarBool( "cg_unlockall_classes" ) == true
end

local function custom_location( location )
	return location == "customClasses" or location == "privateMatchCustomClasses"
end

local function hook_classes()
	if type( Cac ) ~= "table" or type( Cac.GetCustomClassCount ) ~= "function" or type( Cac.IsCustomClassLocked ) ~= "function" or type( Cac.IsCustomClassDlcLocked ) ~= "function" then
		return
	end
	local stock_count = Cac.GetCustomClassCount
	local stock_locked = Cac.IsCustomClassLocked
	local stock_dlc = Cac.IsCustomClassDlcLocked
	Cac.GetCustomClassCount = function ( location, ... )
		if classes_on() and custom_location( location ) and Cac.Settings and Cac.Settings.DataLoc and Cac.Settings.DataLoc[location] then
			return Cac.Settings.DataLoc[location].maxClassSlots
		end
		return stock_count( location, ... )
	end
	Cac.IsCustomClassLocked = function ( controller, location, slot, ... )
		if classes_on() and custom_location( location ) then
			return false
		end
		return stock_locked( controller, location, slot, ... )
	end
	Cac.IsCustomClassDlcLocked = function ( controller, location, slot, ... )
		if classes_on() and custom_location( location ) then
			return false
		end
		return stock_dlc( controller, location, slot, ... )
	end
	if type( Engine.HasExtendedLoadouts ) == "function" then
		local stock_extended = Engine.HasExtendedLoadouts
		Engine.HasExtendedLoadouts = function ( ... )
			if classes_on() then
				return true
			end
			return stock_extended( ... )
		end
	end
end

hook_classes()


local function local_member( state, slot, team )
	if type( Lobby.GetMemberControllerIndex ) ~= "function" then
		return nil
	end
	local ok, controller = pcall( Lobby.GetMemberControllerIndex, state, slot, team )
	if ok and type( controller ) == "number" and controller >= 0 and controller < 4 then
		return controller
	end
	return nil
end

local function local_rank( controller )
	local ok, rank = pcall( Lobby.GetRankForXP, player_xp( controller ) )
	return ok and tonumber( rank ) or nil
end

local function hook_member_rank()
	if type( Lobby ) ~= "table" or type( Lobby.GetMemberRank ) ~= "function" or type( Lobby.GetMemberPrestigeLevel ) ~= "function" or type( Lobby.GetRankForXP ) ~= "function" then
		return
	end
	local stock_rank = Lobby.GetMemberRank
	local stock_prestige = Lobby.GetMemberPrestigeLevel
	Lobby.GetMemberRank = function ( state, slot, team, ... )
		local controller = local_member( state, slot, team )
		local rank = controller and local_rank( controller )
		if rank then
			return rank
		end
		return stock_rank( state, slot, team, ... )
	end
	Lobby.GetMemberPrestigeLevel = function ( state, slot, team, ... )
		local controller = local_member( state, slot, team )
		if controller then
			local ok, prestige = pcall( player_prestige, controller )
			if ok and prestige then
				return prestige
			end
		end
		return stock_prestige( state, slot, team, ... )
	end
	if type( Lobby.GetMemberCustomRankIcons ) == "function" and type( Rank ) == "table" and type( Rank.GetCustomRankIcons ) == "function" then
		local stock_icons = Lobby.GetMemberCustomRankIcons
		Lobby.GetMemberCustomRankIcons = function ( state, slot, team, ... )
			local controller = local_member( state, slot, team )
			if controller then
				local ok, icons = pcall( Rank.GetCustomRankIcons, player_prestige( controller ), player_xp( controller ) )
				if ok and icons then
					return icons
				end
			end
			return stock_icons( state, slot, team, ... )
		end
	end
end

hook_member_rank()


local dlc_patterns = {
	"^FPSKU",
	"entitlement",
	"^em_",
	"^camo%d",
	"^retdlc",
	"dlc",
	"^sentinel$"
}

local function dlc_item( ref, pack )
	if pack ~= "" then
		return true
	end
	for index = 1, #dlc_patterns, 1 do
		if string.find( ref, dlc_patterns[index] ) then
			return true
		end
	end
	return false
end

local function send_dlc_guids()
	if type( Engine.TableLookupByRow ) ~= "function" or type( Engine.GetItemGUIDFromReference ) ~= "function" then
		return
	end
	local file = "mp/unlockTable.csv"
	local parts = {}
	local part = ""
	local empty = 0
	local row = 0
	while empty < 32 and row < 8192 do
		local ref = Engine.TableLookupByRow( file, row, 0 ) or ""
		if ref == "" then
			empty = empty + 1
		else
			empty = 0
			if Engine.TableLookupByRow( file, row, 1 ) == "loot" and dlc_item( ref, Engine.TableLookupByRow( file, row, 9 ) or "" ) then
				local ok, guid = pcall( Engine.GetItemGUIDFromReference, ref )
				guid = ok and tonumber( guid )
				if guid and guid > 0 then
					local text = string.format( "%x", guid )
					if string.len( part ) + string.len( text ) + 1 > 600 then
						parts[#parts + 1] = part
						part = ""
					end
					part = part == "" and text or part .. " " .. text
				end
			end
		end
		row = row + 1
	end
	if part ~= "" then
		parts[#parts + 1] = part
	end
	for index = 1, #parts, 1 do
		Engine.Exec( "set codx_dlc_guids_" .. ( index - 1 ) .. " \"" .. parts[index] .. "\"" )
	end
	Engine.Exec( "set codx_dlc_guids_count " .. #parts )
end

pcall( send_dlc_guids )

do
	local function max_out()
		local ok, wanted = pcall( Engine.GetDvarString, "codx_stats_max" )
		if not ok or wanted ~= "1" or not Engine.InFrontend() then
			return
		end
		Engine.Exec( "set codx_stats_max 0" )
		local controller = Engine.GetFirstActiveController()
		local prestige = max_prestige() - 1
		local level = max_rank() + 1
		stats_change( controller, function ()
			write_prestige( controller, prestige )
			write_xp( controller, level_xp( level ) )
		end )
		stats_log( "unlockall set prestige " .. prestige .. " and level " .. level )
	end

	local root = Engine.GetLuiRoot()
	if root and not root.codxStatsMax then
		root.codxStatsMax = true
		root:registerEventHandler( "codx_stats_max_poll", function ( element, event )
			pcall( max_out )
		end )
		local timer = LUI.UITimer.new( 500, "codx_stats_max_poll" )
		timer.id = "codx_stats_max_timer"
		root:addElement( timer )
	end
end

LUI.MenuBuilder.registerType( "codx_stats_menu", stats_menu )
