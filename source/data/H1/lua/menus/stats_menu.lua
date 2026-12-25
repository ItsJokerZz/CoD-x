do
	local stats = codx_stats
	local open_menu = nil

	stats.toggles = {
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

	local function stats_group()
		return CoD.StatsGroup.Ranked
	end

	local function read_data( controller, ... )
		local get = Engine.GetPlayerDataEx or Engine.GetPlayerData
		return tonumber( get( controller, stats_group(), ... ) ) or 0
	end

	local function write_data( controller, ... )
		local set = Engine.SetPlayerDataEx or Engine.SetPlayerData
		set( controller, stats_group(), ... )
	end

	local function game_max_prestige()
		local ok, value = pcall( Lobby.GetMaxPrestigeLevel )
		return ok and tonumber( value ) or 0
	end

	local function max_prestige()
		return math.max( 21, game_max_prestige() )
	end

	function stats.max_rank( prestige )
		local ok, value = pcall( Rank.GetMaxRank, prestige or 0 )
		return ok and tonumber( value ) or 0
	end

	function stats.xp( controller )
		local ok, info = pcall( CombatRecord.GetRankInfo, controller )
		if ok and type( info ) == "table" and tonumber( info.experience ) then
			return math.floor( tonumber( info.experience ) )
		end
		return read_data( controller, "experience" )
	end

	function stats.prestige( controller )
		return read_data( controller, "prestige" )
	end

	local function top_xp( prestige )
		return tonumber( Rank.GetRankMaxXP( stats.max_rank( prestige ), prestige or 0 ) ) or 0
	end

	local function rank_for_xp( xp, prestige )
		return tonumber( Lobby.GetRankForXP( xp, prestige or 0 ) ) or 0
	end

	function stats.level( controller )
		local prestige = stats.prestige( controller )
		local xp = math.min( stats.xp( controller ), top_xp( prestige ) )
		return math.min( rank_for_xp( xp, prestige ), stats.max_rank( prestige ) ) + 1
	end

	function stats.level_xp( level, prestige )
		local top = stats.max_rank( prestige )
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

	function stats.write_xp( controller, target )
		local top = top_xp( stats.prestige( controller ) )
		local value = math.max( 0, math.floor( tonumber( target ) or 0 ) )
		if top > 0 then
			value = math.min( value, top )
		end
		write_data( controller, "experience", value )
	end

	function stats.write_prestige( controller, value )
		write_data( controller, "prestige", value )
	end

	function stats.rank( controller )
		return stats.level( controller ) - 1
	end

	function stats.top()
		local prestige = game_max_prestige()
		return prestige, stats.max_rank( prestige ) + 1
	end

	stats.pickers = {
		{
			name = "prestige",
			text = "@CODX_STATS_PRESTIGE",
			desc = "@CODX_STATS_PRESTIGE_RANK_DESC",
			low = function ()
				return 0
			end,
			high = max_prestige,
			get = stats.prestige,
			set = function ( controller, value )
				local cap = stats.max_rank( 0 ) + 1
				local level = stats.level( controller )
				stats.write_prestige( controller, value )
				if value ~= game_max_prestige() and level > cap then
					stats.write_xp( controller, stats.level_xp( cap, value ) )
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
				return stats.max_rank( game_max_prestige() ) + 1
			end,
			jump = function ( before, step )
				local cap = stats.max_rank( 0 ) + 1
				local top = stats.max_rank( game_max_prestige() ) + 1
				if step > 0 and before >= cap and before < top then
					return math.min( before + 50, top )
				end
				if step < 0 and before > cap then
					return math.max( before - 50, cap )
				end
				return nil
			end,
			get = stats.level,
			set = function ( controller, value )
				local master = game_max_prestige()
				local prestige = stats.prestige( controller )
				if value > stats.max_rank( 0 ) + 1 and prestige ~= master then
					prestige = master
					stats.write_prestige( controller, prestige )
				end
				stats.write_xp( controller, stats.level_xp( value, prestige ) )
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

	function stats.picker_step( picker, controller, step )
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
				stats.change( controller, function ()
					forced = picker.set( controller, value )
				end )
			end
			picker.shown = value
			for index = 1, #stats.pickers, 1 do
				local other = stats.pickers[index]
				if other ~= picker and not other.plain then
					if picker.name == "level" and other.name == "prestige" and forced then
						other.shown = forced
					elseif picker.name == "prestige" then
						other.shown = nil
					end
				end
			end
			if open_menu then
				open_menu:processEvent( {
					name = "content_refresh",
					dispatchChildren = true
				} )
			end
		end )
		if not ok then
			codx_report( picker.name .. " change", err )
		end
	end

	function stats.add_select( menu, entry, display, left, right )
		menu:AddButton( entry.text, nil, nil, nil, nil, {
			variant = GenericButtonSettings.Variants.Select,
			button_text = Engine.Localize( entry.text ),
			desc_text = Engine.Localize( entry.desc ),
			H1OptionButton = true,
			button_display_func = display,
			button_left_func = left,
			button_right_func = right,
			maxLabelWidth = 200,
			maxContentWidth = 175,
			buttonActionIsRightAction = true
		} )
	end

	LUI.MenuBuilder.registerType( "codx_stats_menu", function ( root, properties )
		pcall( stats.max_out )
		local menu = LUI.MenuTemplate.new( root, {
			menu_title = "@CODX_STATS_CAPS",
			menu_width = GenericMenuDims and GenericMenuDims.OptionMenuWidth or nil
		} )
		open_menu = menu
		for index = 1, #stats.pickers, 1 do
			stats.pickers[index].shown = nil
		end
		stats.add_rows( menu, stats.menu_controller( properties ) )
		menu:AddBackButton()
		pcall( function ()
			LUI.Options.InitScrollingList( menu.list, nil )
		end )
		pcall( function ()
			LUI.Options.AddOptionTextInfo( menu )
		end )
		return menu
	end )
end
