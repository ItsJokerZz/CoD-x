local stats_toggles = {
	{
		name = "weapons_mp",
		dvar = "cg_unlockall_weapons_mp",
		text = "CODX_STATS_UNLOCK_WEAPONS",
		desc = "CODX_STATS_UNLOCK_WEAPONS_DESC"
	},
	{
		name = "attachments_mp",
		dvar = "cg_unlockall_attachments_mp",
		text = "CODX_STATS_UNLOCK_ATTACHMENTS",
		desc = "CODX_STATS_UNLOCK_ATTACHMENTS_DESC"
	},
	{
		name = "camos_mp",
		dvar = "cg_unlockall_camos_mp",
		text = "CODX_STATS_UNLOCK_CAMOS",
		desc = "CODX_STATS_UNLOCK_CAMOS_DESC"
	},
	{
		name = "reticles_mp",
		dvar = "cg_unlockall_reticles_mp",
		text = "CODX_STATS_UNLOCK_RETICLES",
		desc = "CODX_STATS_UNLOCK_RETICLES_DESC"
	},
	{
		name = "killstreaks_mp",
		dvar = "cg_unlockall_killstreaks_mp",
		text = "CODX_STATS_UNLOCK_KILLSTREAKS",
		desc = "CODX_STATS_UNLOCK_KILLSTREAKS_DESC"
	},
	{
		name = "perks_mp",
		dvar = "cg_unlockall_perks_mp",
		text = "CODX_STATS_UNLOCK_PERKS",
		desc = "CODX_STATS_UNLOCK_PERKS_DESC"
	},
	{
		name = "class_slots_mp",
		dvar = "cg_unlockall_class_slots_mp",
		text = "CODX_STATS_UNLOCK_CLASS_SLOTS",
		desc = "CODX_STATS_UNLOCK_CLASS_SLOTS_DESC"
	},
	{
		name = "items_mp",
		dvar = "cg_unlockall_items_mp",
		text = "CODX_STATS_UNLOCK_ITEMS",
		desc = "CODX_STATS_UNLOCK_ITEMS_DESC",
		modes = "both"
	},
	{
		name = "challenges_mp",
		dvar = "cg_unlockall_challenges_mp",
		text = "CODX_STATS_UNLOCK_CHALLENGES",
		desc = "CODX_STATS_UNLOCK_CHALLENGES_DESC"
	},
	{
		name = "upgrades_alien",
		dvar = "cg_unlockall_upgrades_alien",
		text = "CODX_STATS_UNLOCK_UPGRADES",
		desc = "CODX_STATS_UNLOCK_UPGRADES_DESC",
		modes = "aliens"
	},
	{
		name = "abilities_alien",
		dvar = "cg_unlockall_abilities_alien",
		text = "CODX_STATS_UNLOCK_ABILITIES",
		desc = "CODX_STATS_UNLOCK_ABILITIES_DESC",
		modes = "aliens"
	}
}

local stats_pickers = {
	{
		name = "prestige",
		now = "codx_stats_prestige_now",
		low = 0,
		high = 11,
		text = "CODX_STATS_PRESTIGE",
		desc = "CODX_STATS_PRESTIGE_DESC"
	},
	{
		name = "level",
		now = "codx_stats_level_now",
		low = 1,
		high = 60,
		text = "CODX_STATS_RANK_LEVEL",
		desc = "CODX_STATS_RANK_LEVEL_DESC"
	},
	{
		name = "points",
		now = "codx_stats_points_now",
		low = 0,
		high = 100000,
		steps = {
			0,
			10,
			50,
			100,
			250,
			500,
			1000,
			2500,
			5000,
			10000,
			25000,
			50000,
			100000
		},
		text = "LUA_MENU_CAC_COMMENDATIONS",
		desc = "CODX_STATS_SQUAD_POINTS_DESC"
	},
	{
		name = "alien_prestige",
		now = "codx_stats_alien_prestige_now",
		high_dvar = "codx_stats_alien_prestige_max",
		low = 0,
		high = 25,
		text = "CODX_STATS_PRESTIGE",
		desc = "CODX_STATS_ALIEN_PRESTIGE_DESC",
		modes = "aliens"
	},
	{
		name = "alien_level",
		now = "codx_stats_alien_level_now",
		high_dvar = "codx_stats_alien_level_max",
		low = 1,
		high = 30,
		text = "CODX_STATS_RANK_LEVEL",
		desc = "CODX_STATS_ALIEN_RANK_DESC",
		modes = "aliens"
	},
	{
		name = "teeth",
		now = "codx_stats_teeth_now",
		low = 0,
		high = 100000,
		steps = {
			0,
			100,
			500,
			1000,
			2500,
			5000,
			10000,
			25000,
			50000,
			100000
		},
		text = "ALIENS_TOKENS",
		desc = "CODX_STATS_TEETH_DESC",
		modes = "aliens"
	}
}

local stats_state = {}
local STATS_LIST_HEIGHT = 530
local stats_dims = {
	menu_top = 117,
	menu_bottom = 600,
	menu_left = 0,
	menu_right = 445
}

local function stats_on( toggle )
	if stats_state[toggle.name] ~= nil then
		return stats_state[toggle.name]
	end
	return Engine.GetDvarBool( toggle.dvar ) == true
end

local function stats_flip( toggle )
	local on = not stats_on( toggle )
	stats_state[toggle.name] = on
	Engine.Exec( "set codx_unlock_set_" .. toggle.name .. " " .. ( on and "1" or "0" ) )
end

local function picker_high( picker )
	if picker.high_dvar then
		local ok, value = pcall( Engine.GetDvarInt, picker.high_dvar )
		value = ok and tonumber( value ) or 0
		if value > picker.low then
			return value
		end
	end
	return picker.high
end

local function picker_value( picker )
	if stats_state[picker.name] ~= nil then
		return stats_state[picker.name]
	end
	local ok, value = pcall( Engine.GetDvarInt, picker.now )
	value = ok and tonumber( value ) or picker.low
	if value < picker.low then
		return picker.low
	end
	if value > picker_high( picker ) then
		return picker_high( picker )
	end
	return value
end

local function next_step( picker, current, step )
	local steps = picker.steps
	if step > 0 then
		for index = 1, #steps, 1 do
			if steps[index] > current then
				return steps[index]
			end
		end
		return steps[1]
	end
	for index = #steps, 1, -1 do
		if steps[index] < current then
			return steps[index]
		end
	end
	return steps[#steps]
end

local function picker_step( picker, step )
	local value = picker_value( picker ) + step
	if picker.steps then
		value = next_step( picker, picker_value( picker ), step )
	end
	local high = picker_high( picker )
	if value > high then
		value = picker.low
	elseif value < picker.low then
		value = high
	end
	stats_state[picker.name] = value
	if picker.name == "prestige" then
		stats_state.level = value >= 10 and 60 or 1
	end
	if picker.name == "alien_level" then
		local maxed = value >= high
		stats_state.abilities_alien = maxed
		Engine.Exec( "set codx_unlock_set_abilities_alien " .. ( maxed and "1" or "0" ) )
	end
	Engine.Exec( "set codx_stats_set_" .. picker.name .. " " .. value )
end

local function stats_shown( entry, aliens )
	if aliens then
		return entry.modes ~= nil
	end
	return entry.modes ~= "aliens"
end

local stats_settled = false

local function stats_guard( action )
	if type( action ) ~= "function" then
		return action
	end
	return function ( element, event )
		if stats_settled then
			action( element, event )
		end
	end
end

local function stats_rows()
	local aliens = Engine.IsAliensMode() == true
	local settings = rawget( _G, "GenericButtonSettings" )
	local variants = type( settings ) == "table" and settings.Variants or nil
	local rows = {}
	for index = 1, #stats_pickers, 1 do
		local picker = stats_pickers[index]
		if stats_shown( picker, aliens ) then
			rows[#rows + 1] = {
				type = "UIGenericButton",
				id = "codx_stats_" .. picker.name .. "_id",
				properties = {
					variant = type( variants ) == "table" and variants.Select or nil,
					button_text = codx_text( picker.text ),
					desc_text = codx_text( picker.desc ),
					button_display_func = function ( element, event )
						return tostring( picker_value( picker ) )
					end,
					button_left_func = function ( element, event )
						picker_step( picker, -1 )
					end,
					button_right_func = function ( element, event )
						picker_step( picker, 1 )
					end
				}
			}
		end
	end
	for index = 1, #stats_toggles, 1 do
		local toggle = stats_toggles[index]
		local flip = function ( element, event )
			stats_flip( toggle )
		end
		if stats_shown( toggle, aliens ) then
			rows[#rows + 1] = {
				type = "UIGenericButton",
				id = "codx_stats_" .. toggle.name .. "_id",
				properties = {
					variant = type( variants ) == "table" and variants.Select or nil,
					button_text = codx_text( toggle.text ),
					desc_text = codx_text( toggle.desc ),
					button_display_func = function ( element, event )
						return Engine.Localize( stats_on( toggle ) and "@LUA_MENU_ENABLED" or "@LUA_MENU_DISABLED" )
					end,
					button_left_func = flip,
					button_right_func = flip
				}
			}
		end
	end
	local ok, earned = pcall( Engine.GetDvarInt, aliens and "codx_stats_alien_earned" or "codx_stats_earned" )
	local modified = ok and tonumber( earned ) == 1
	for index = 1, #stats_toggles, 1 do
		if stats_shown( stats_toggles[index], aliens ) and Engine.GetDvarBool( stats_toggles[index].dvar ) == true then
			modified = true
		end
	end
	if modified then
		rows[#rows + 1] = {
			type = "UIGenericButton",
			id = "codx_stats_reset_earned_id",
			properties = {
				button_text = codx_text( "CODX_STATS_RESET_EARNED" ),
				desc_text = codx_text( aliens and "CODX_STATS_RESET_ALIEN_DESC" or "CODX_STATS_RESET_EARNED_DESC" ),
				button_action_func = function ( element, event )
					stats_state = {}
					for index = 1, #stats_toggles, 1 do
						if stats_shown( stats_toggles[index], aliens ) then
							Engine.Exec( "set codx_unlock_set_" .. stats_toggles[index].name .. " 0" )
						end
					end
					Engine.Exec( aliens and "set codx_stats_reset_alien 1" or "set codx_stats_reset_earned 1" )
					LUI.FlowManager.RequestLeaveMenu( element )
				end
			}
		}
	end
	rows[#rows + 1] = {
		type = "button_desc_text",
		id = "codx_stats_desc_id"
	}
	for index = 1, #rows, 1 do
		local properties = rows[index].properties
		if type( properties ) == "table" then
			properties.button_left_func = stats_guard( properties.button_left_func )
			properties.button_right_func = stats_guard( properties.button_right_func )
			properties.button_action_func = stats_guard( properties.button_action_func )
		end
	end
	return rows
end

local function stats_list_state()
	local dims = rawget( _G, "GenericMenuDims" )
	if type( dims ) ~= "table" or type( dims.menu_top ) ~= "number" then
		dims = stats_dims
	end
	return {
		alignment = LUI.Alignment.Top,
		topAnchor = true,
		leftAnchor = true,
		bottomAnchor = false,
		rightAnchor = false,
		top = dims.menu_top,
		bottom = dims.menu_top + STATS_LIST_HEIGHT,
		left = dims.menu_left,
		right = dims.menu_right
	}
end

LUI.MenuBuilder.registerDef( "codx_stats_menu", function ()
	return {
		type = "UIElement",
		id = "codx_stats_menu_root",
		states = {
			default = {
				topAnchor = true,
				bottomAnchor = true,
				leftAnchor = true,
				rightAnchor = true,
				top = 0,
				bottom = 0,
				left = 0,
				right = 0
			}
		},
		handlers = {
			menu_create = function ( element, event )
				stats_settled = false
				element:registerEventHandler( "codx_stats_settle", function ( target, settle )
					stats_settled = true
				end )
				element:addElement( LUI.UITimer.new( 400, "codx_stats_settle", nil, true ) )
				element:processEvent( LUI.ButtonHelperText.CommonEvents.addBackButton )
			end
		},
		children = {
			{
				type = "generic_menu_title",
				id = "codx_stats_title_id",
				properties = {
					menu_title = codx_text( "CODX_STATS_CAPS" )
				}
			},
			{
				type = "UIVerticalList",
				id = "codx_stats_list_id",
				states = {
					default = stats_list_state()
				},
				children = stats_rows()
			},
			{
				type = "button_helper_text_main",
				id = "codx_stats_helper_id"
			},
			{
				type = "UIBindButton",
				id = "codx_stats_bind_id",
				handlers = {
					button_secondary = MBh.LeaveMenu()
				}
			}
		}
	}
end )

local function open_stats_menu( element, event )
	stats_state = {}
	LUI.FlowManager.RequestAddMenu( element, "codx_stats_menu", true, event and event.controller or Engine.GetFirstActiveController() )
end
