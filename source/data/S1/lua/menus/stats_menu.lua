do
	local stats = codx_stats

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
			desc = "@CODX_STATS_UNLOCK_CHALLENGES_DESC",
			also = { "cg_unlockall_emblems", "cg_unlockall_cards" }
		},
		{
			dvar = "cg_unlockall_camos",
			text = "@CODX_STATS_UNLOCK_CAMOS",
			desc = "@CODX_STATS_UNLOCK_CAMOS_RANK_DESC"
		},
		{
			dvar = "cg_unlockall_emblems",
			text = "@CODX_STATS_UNLOCK_EMBLEMS",
			desc = "@CODX_STATS_UNLOCK_EMBLEMS_DESC"
		},
		{
			dvar = "cg_unlockall_cards",
			text = "@CODX_STATS_UNLOCK_CARDS",
			desc = "@CODX_STATS_UNLOCK_CARDS_DESC"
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

	local function stats_group()
		return CoD.StatsGroup.Ranked
	end

	local function max_rank()
		return tonumber( Rank.GetMaxRank() ) or 0
	end

	local function max_prestige()
		local ok, value = pcall( Lobby.GetMaxPrestigeLevel )
		return math.max( 31, ok and tonumber( value ) or 0 )
	end

	function stats.xp( controller )
		return math.floor( tonumber( Engine.GetPlayerDataMPXP( controller, stats_group(), "experience" ) ) or 0 )
	end

	function stats.prestige( controller )
		return tonumber( Engine.GetPlayerDataEx( controller, stats_group(), "prestige" ) ) or 0
	end

	function stats.level( controller )
		local xp = stats.xp( controller )
		local level = 1
		for rank = 0, max_rank(), 1 do
			local low = tonumber( Rank.GetRankMinXP( rank ) )
			if low and low <= xp then
				level = rank + 1
			end
		end
		return level
	end

	function stats.level_xp( level )
		local top = max_rank()
		if level - 1 >= top then
			return tonumber( Rank.GetRankMaxXP( top ) ) or 0
		end
		return tonumber( Rank.GetRankMinXP( level - 1 ) ) or 0
	end

	function stats.write_xp( controller, target )
		local stored = tonumber( Engine.GetPlayerDataEx( controller, stats_group(), "experience" ) ) or 0
		Engine.SetPlayerDataEx( controller, stats_group(), "experience", stored + target - stats.xp( controller ) )
	end

	function stats.write_prestige( controller, value )
		Engine.SetPlayerDataEx( controller, stats_group(), "prestige", value )
	end

	function stats.rank( controller )
		local rank = Lobby.GetRankForXP( stats.xp( controller ) )
		return tonumber( rank )
	end

	if type( Rank ) == "table" and type( Rank.GetCustomRankIcons ) == "function" then
		stats.rank_icons = function ( controller )
			return Rank.GetCustomRankIcons( stats.prestige( controller ), stats.xp( controller ) )
		end
	end

	function stats.top()
		return max_prestige() - 1, max_rank() + 1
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
			set = stats.write_prestige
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
			get = stats.level,
			set = function ( controller, value )
				stats.write_xp( controller, stats.level_xp( value ) )
			end
		}
	}

	function stats.picker_step( picker, controller, step )
		local ok, err = pcall( function ()
			local before = picker.get( controller )
			local value = before + step
			if value > picker.high() then
				value = picker.low()
			elseif value < picker.low() then
				value = picker.high()
			end
			stats.change( controller, function ()
				picker.set( controller, value )
			end )
		end )
		if not ok then
			codx_report( picker.name .. " change", err )
		end
	end

	function stats.add_select( menu, entry, display, left, right )
		local properties = {
			variant = GenericButtonSettings.Variants.Select,
			button_text = Engine.Localize( entry.text ),
			desc_text = Engine.Localize( entry.desc ),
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

	LUI.MenuBuilder.registerType( "codx_stats_menu", function ( root, properties )
		local menu = LUI.MenuTemplate.new( root, {
			menu_title = "@CODX_STATS_CAPS",
			menu_width = GenericMenuDims.menu_right_wide - GenericMenuDims.menu_left,
			menu_height = 548
		} )
		stats.add_rows( menu, stats.menu_controller( properties ) )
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
	end )

	local function max_out()
		if Engine.InFrontend() then
			stats.max_out()
		end
	end

	local root = Engine.GetLuiRoot()
	if root and not root.codxStatsMax then
		root.codxStatsMax = true
		root:registerEventHandler( "codx_stats_max_poll", function ()
			pcall( max_out )
		end )
		local timer = LUI.UITimer.new( 500, "codx_stats_max_poll" )
		timer.id = "codx_stats_max_timer"
		root:addElement( timer )
	end
end
