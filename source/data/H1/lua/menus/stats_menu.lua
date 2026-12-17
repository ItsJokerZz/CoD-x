do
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
			dvar = "cg_unlockall_killstreaks",
			text = "@CODX_STATS_UNLOCK_KILLSTREAKS",
			desc = "@CODX_STATS_UNLOCK_KILLSTREAKS_DESC"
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

	local function read_data( controller, ... )
		local get = Engine.GetPlayerDataEx or Engine.GetPlayerData
		return tonumber( get( controller, stats_group(), ... ) ) or 0
	end

	local function write_data( controller, ... )
		local set = Engine.SetPlayerDataEx or Engine.SetPlayerData
		set( controller, stats_group(), ... )
	end

	local function player_xp( controller )
		local ok, info = pcall( CombatRecord.GetRankInfo, controller )
		if ok and type( info ) == "table" and tonumber( info.experience ) then
			return math.floor( tonumber( info.experience ) )
		end
		return read_data( controller, "experience" )
	end

	local function player_prestige( controller )
		return read_data( controller, "prestige" )
	end

	local function game_max_prestige()
		local ok, value = pcall( Lobby.GetMaxPrestigeLevel )
		return ok and tonumber( value ) or 0
	end

	local function max_prestige()
		return math.max( 21, game_max_prestige() )
	end

	local function rank_prestige( prestige )
		return prestige or 0
	end

	local function max_rank( prestige )
		local ok, value = pcall( Rank.GetMaxRank, rank_prestige( prestige ) )
		return ok and tonumber( value ) or 0
	end

	local function stats_log( text )
		Engine.Exec( "set codx_stats_log \"" .. string.gsub( tostring( text ), "\"", "'" ) .. "\"" )
	end

	local function top_xp( prestige )
		return tonumber( Rank.GetRankMaxXP( max_rank( prestige ), rank_prestige( prestige ) ) ) or 0
	end

	local function rank_for_xp( xp, prestige )
		return tonumber( Lobby.GetRankForXP( xp, rank_prestige( prestige ) ) ) or 0
	end

	local function player_level( controller )
		local prestige = player_prestige( controller )
		local xp = math.min( player_xp( controller ), top_xp( prestige ) )
		return math.min( rank_for_xp( xp, prestige ), max_rank( prestige ) ) + 1
	end

	local function level_xp( level, prestige )
		local top = max_rank( prestige )
		local high = top_xp( prestige )
		if level - 1 >= top then
			return high
		end
		local low = 0
		while low < high do
			local middle = math.floor( ( low + high ) / 2 )
			if rank_for_xp( middle, prestige ) >= level - 1 then
				high = middle
			else
				low = middle + 1
			end
		end
		return low
	end

	local function write_xp( controller, target )
		local top = top_xp( player_prestige( controller ) )
		local value = math.max( 0, math.floor( tonumber( target ) or 0 ) )
		if top > 0 then
			value = math.min( value, top )
		end
		write_data( controller, "experience", value )
	end

	local function write_prestige( controller, value )
		write_data( controller, "prestige", value )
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
			set = function ( controller, value )
				local cap = max_rank( 0 ) + 1
				local level = player_level( controller )
				write_prestige( controller, value )
				if value ~= game_max_prestige() and level > cap then
					write_xp( controller, level_xp( cap, value ) )
				end
			end
		},
		{
			name = "level",
			text = "@CODX_STATS_RANK_LEVEL",
			desc = "@CODX_STATS_RANK_LEVEL_RANK_DESC",
			low = function ()
				return 1
			end,
			high = function ()
				return max_rank( game_max_prestige() ) + 1
			end,
			jump = function ( before, step )
				local cap = max_rank( 0 ) + 1
				local top = max_rank( game_max_prestige() ) + 1
				if step > 0 and before >= cap and before < top then
					return math.min( before + 50, top )
				end
				if step < 0 and before > cap then
					return math.max( before - 50, cap )
				end
				return nil
			end,
			get = player_level,
			set = function ( controller, value )
				local master = game_max_prestige()
				local prestige = player_prestige( controller )
				if value > max_rank( 0 ) + 1 and prestige ~= master then
					prestige = master
					write_prestige( controller, prestige )
				end
				write_xp( controller, level_xp( value, prestige ) )
				return prestige
			end
		},
		{
			name = "credits",
			text = "@DEPOT_CREDITS",
			desc = "@CODX_STATS_DEPOT_CREDITS_DESC",
			plain = true,
			step = 10,
			low = function ()
				return 0
			end,
			high = function ()
				return 999999
			end,
			jump = function ( before, step )
				if step > 0 and before < 999999 and before + 10 > 999999 then
					return 999999
				end
				if step < 0 and before == 999999 then
					return 999999 - 999999 % 10
				end
				return nil
			end,
			get = function ( controller )
				return math.floor( codx_depot.credits() )
			end,
			set = function ( controller, value )
				codx_depot.set_credits( value )
			end
		},
		{
			name = "parts",
			text = "@DEPOT_PARTS",
			desc = "@CODX_STATS_DEPOT_PARTS_DESC",
			plain = true,
			step = 100,
			low = function ()
				return 0
			end,
			high = function ()
				return 999999
			end,
			jump = function ( before, step )
				if step > 0 and before < 999999 and before + 100 > 999999 then
					return 999999
				end
				if step < 0 and before == 999999 then
					return 999999 - 999999 % 100
				end
				return nil
			end,
			get = function ( controller )
				return math.floor( codx_depot.parts() )
			end,
			set = function ( controller, value )
				codx_depot.set_parts( value )
			end
		}
	}

	local stats_menu_open = nil

	local function picker_step( picker, controller, step )
		local ok, err = pcall( function ()
			local before = picker.shown or picker.get( controller )
			local value = picker.jump and picker.jump( before, step ) or before + step * ( picker.step or 1 )
			if value > picker.high() then
				value = picker.low()
			elseif value < picker.low() then
				value = picker.high()
			end
			local forced = nil
			if picker.plain then
				picker.set( controller, value )
			else
				stats_change( controller, function ()
					forced = picker.set( controller, value )
				end )
			end
			picker.shown = value
			for index = 1, #stats_pickers, 1 do
				local other = stats_pickers[index]
				if other ~= picker and not other.plain then
					if picker.name == "level" and other.name == "prestige" and forced then
						other.shown = forced
					elseif picker.name == "prestige" then
						other.shown = nil
					end
				end
			end
			if stats_menu_open then
				stats_menu_open:processEvent( {
					name = "content_refresh",
					dispatchChildren = true
				} )
			end
		end )
		if not ok then
			stats_log( picker.name .. " change failed: " .. tostring( err ) )
		end
	end

	local function picker_text( picker, controller )
		if picker.shown then
			return tostring( picker.shown )
		end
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

	local function settled( menu )
		return menu ~= nil and menu.codxSettled == true
	end

	local function guarded( menu, action )
		return function ( element, event )
			if settled( menu ) then
				action( element, event )
			end
		end
	end

	local function add_select( menu, text, desc, display, left, right )
		left = guarded( menu, left )
		right = guarded( menu, right )
		menu:AddButton( text, nil, nil, nil, nil, {
			variant = GenericButtonSettings.Variants.Select,
			button_text = Engine.Localize( text ),
			desc_text = Engine.Localize( desc ),
			H1OptionButton = true,
			button_display_func = display,
			button_left_func = left,
			button_right_func = right,
			maxLabelWidth = 200,
			maxContentWidth = 175,
			buttonActionIsRightAction = true
		} )
	end

	local function max_out()
		local ok, wanted = pcall( Engine.GetDvarString, "codx_stats_max" )
		if not ok or wanted ~= "1" then
			return
		end
		Engine.Exec( "set codx_stats_max 0" )
		local controller = Engine.GetFirstActiveController()
		local prestige = game_max_prestige()
		local level = max_rank( prestige ) + 1
		stats_change( controller, function ()
			write_prestige( controller, prestige )
			write_xp( controller, level_xp( level, prestige ) )
		end )
		stats_log( "unlockall set prestige " .. prestige .. " and level " .. level )
	end

	local function stats_menu( root, properties )
		pcall( max_out )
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
		local menu_width = GenericMenuDims and GenericMenuDims.OptionMenuWidth or nil
		local menu = LUI.MenuTemplate.new( root, {
			menu_title = "@CODX_STATS_CAPS",
			menu_width = menu_width
		} )
		menu.codxSettled = false
		stats_menu_open = menu
		for index = 1, #stats_pickers, 1 do
			stats_pickers[index].shown = nil
		end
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
			menu:AddButton( "@CODX_STATS_RESET_EARNED", guarded( menu, stats_reset ), nil, false, nil, {
				desc_text = Engine.Localize( "@CODX_STATS_RESET_EARNED_RANK_DESC" )
			} )
		end
		menu:AddBackButton()
		pcall( function ()
			LUI.Options.InitScrollingList( menu.list, nil )
		end )
		pcall( function ()
			LUI.Options.AddOptionTextInfo( menu )
		end )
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
		local ok, level = pcall( player_level, controller )
		return ok and tonumber( level ) and level - 1 or nil
	end

	local function hook_member_rank()
		if type( Lobby ) ~= "table" or type( Lobby.GetMemberRank ) ~= "function" or type( Lobby.GetMemberPrestigeLevel ) ~= "function" or type( Lobby.GetMemberControllerIndex ) ~= "function" or type( Lobby.GetRankForXP ) ~= "function" or Lobby.codxMemberRank then
			return
		end
		Lobby.codxMemberRank = true
		local stock_rank = Lobby.GetMemberRank
		local stock_prestige = Lobby.GetMemberPrestigeLevel
		Lobby.GetMemberRank = function ( state, slot, team, ... )
			local ok, rank = pcall( function ()
				local controller = local_member( state, slot, team )
				return controller and local_rank( controller )
			end )
			if ok and type( rank ) == "number" then
				return rank
			end
			local value = stock_rank( state, slot, team, ... )
			return value
		end
		Lobby.GetMemberPrestigeLevel = function ( state, slot, team, ... )
			local ok, prestige = pcall( function ()
				local controller = local_member( state, slot, team )
				return controller and player_prestige( controller )
			end )
			if ok and type( prestige ) == "number" then
				return prestige
			end
			local value = stock_prestige( state, slot, team, ... )
			return value
		end
	end

	hook_member_rank()

	local function xp_probe()
		local ok, want = pcall( Engine.GetDvarString, "codx_xp_probe" )
		if not ok or want ~= "1" then
			return
		end
		Engine.Exec( "set codx_xp_probe 0" )
		local c = Engine.GetFirstActiveController() or 0
		local parts = {}
		local function add( label, fn )
			local done, value = pcall( fn )
			parts[#parts + 1] = label .. "=" .. ( done and tostring( value ) or ( "ERR " .. string.gsub( tostring( value ), "\"", "'" ) ) )
		end
		add( "c", function () return c end )
		add( "mpxp", function () return Engine.GetPlayerDataMPXP( c, CoD.StatsGroup.Ranked, "experience" ) end )
		add( "plain", function () return Engine.GetPlayerData( c, CoD.StatsGroup.Ranked, "experience" ) end )
		add( "prestige", function () return Engine.GetPlayerData( c, CoD.StatsGroup.Ranked, "prestige" ) end )
		add( "combat", function () return type( CombatRecord ) end )
		add( "info", function () local i = CombatRecord.GetRankInfo( c ) return tostring( i.experience ) .. "/" .. tostring( i.rank ) end )
		add( "xp", function () return player_xp( c ) end )
		add( "level", function () return player_level( c ) end )
		add( "hooked", function () return tostring( Lobby.codxMemberRank ) end )
		add( "rankfor", function () return Lobby.GetRankForXP( Engine.GetPlayerData( c, CoD.StatsGroup.Ranked, "experience" ), 0 ) end )
		Engine.Exec( "set codx_xp_probe_out \"" .. string.gsub( table.concat( parts, " " ), "\"", "'" ) .. "\"" )
	end

	local probe_root = Engine.GetLuiRoot()
	if probe_root and not probe_root.codxXpProbe then
		probe_root.codxXpProbe = true
		probe_root:registerEventHandler( "codx_xp_probe_poll", function ( element, event )
			pcall( xp_probe )
		end )
		local probe_timer = LUI.UITimer.new( 500, "codx_xp_probe_poll" )
		probe_timer.id = "codx_xp_probe_timer"
		probe_root:addElement( probe_timer )
	end


	local fresh_start_menu = nil

	local function fresh_start_ready( controller )
		local ok, ready = pcall( function ()
			local prestige = player_prestige( controller ) or 0
			local top = max_rank( prestige )
			return player_xp( controller ) >= level_xp( top + 2, prestige )
		end )
		return ok and ready == true
	end

	local function fresh_start_popup( root, properties )
		return LUI.MenuBuilder.BuildRegisteredType( "generic_yesno_popup", {
			popup_title = Engine.Localize( "@CODX_FRESH_START_TITLE" ),
			message_text = Engine.Localize( "@CODX_FRESH_START_WARNING" ),
			yes_text = Engine.Localize( "@CODX_FRESH_START_CONFIRM" ),
			no_text = Engine.Localize( "@LUA_MENU_CANCEL" ),
			yes_action = function ( element, event )
				Engine.Exec( "set codx_stats_fresh_start 1" )
				if fresh_start_menu ~= nil then
					pcall( LUI.FlowManager.RequestLeaveMenu, fresh_start_menu )
				end
			end
		} )
	end

	local function fresh_start_open( element, event )
		LUI.FlowManager.RequestAddMenu( nil, "codx_fresh_start_popup", true, event and event.controller or Engine.GetFirstActiveController() )
	end

	local function hook_fresh_start()
		local types = LUI.MenuBuilder.m_types_build
		local original = type( types ) == "table" and types.OperatorMenu
		if type( original ) ~= "function" then
			return
		end
		types.OperatorMenu = function ( ... )
			local template = LUI.MenuTemplate
			local add_button = template.AddButton
			local shown = true
			local ready = fresh_start_ready( Engine.GetFirstActiveController() )
			template.AddButton = function ( menu, label, ... )
				local button = add_button( menu, label, ... )
				if shown and label == "@MPUI_PRESTIGE" then
					shown = false
					local desc = Engine.Localize( "@CODX_FRESH_START_DESC" )
					if not ready then
						local ok, top = pcall( function ()
							local controller = Engine.GetFirstActiveController()
							return max_rank( player_prestige( controller ) ) + 1
						end )
						desc = Engine.Localize( "@LUA_MENU_UNLOCKED_AT_RANK", ok and top or 55 )
					end
					add_button( menu, "@CODX_FRESH_START_CAPS", fresh_start_open, not ready, false, nil, {
						showLockOnDisable = true,
						desc_text = desc
					} )
				end
				return button
			end
			local ok, menu = pcall( original, ... )
			template.AddButton = add_button
			if not ok then
				error( menu, 0 )
			end
			fresh_start_menu = menu
			return menu
		end
	end

	LUI.MenuBuilder.registerPopupType( "codx_fresh_start_popup", fresh_start_popup )
	hook_fresh_start()

	LUI.MenuBuilder.registerType( "codx_stats_menu", stats_menu )
end
