local codx_stats = {
	toggles = {},
	pickers = {}
}

function codx_stats.change( controller, apply )
	local prestige = codx_stats.prestige( controller )
	local xp = codx_stats.xp( controller )
	apply()
	Engine.Exec( "set codx_stats_earn \"" .. prestige .. " " .. xp .. " " .. codx_stats.xp( controller ) .. "\"" )
end

function codx_stats.is_on( toggle )
	return Engine.GetDvarBool( toggle.dvar ) == true
end

function codx_stats.flip( toggle )
	local on = not codx_stats.is_on( toggle )
	Engine.SetDvarBool( toggle.dvar, on )
	if on and toggle.also then
		for index = 1, #toggle.also, 1 do
			Engine.SetDvarBool( toggle.also[index], true )
		end
	end
end

function codx_stats.modified()
	if codx_dvar( "codx_stats_earned" ) == "1" then
		return true
	end
	for index = 1, #codx_stats.toggles, 1 do
		if codx_stats.is_on( codx_stats.toggles[index] ) then
			return true
		end
	end
	return false
end

function codx_stats.reset( element, event )
	local controller = event and event.controller or Engine.GetFirstActiveController()
	local prestige, xp, xp_set = string.match( codx_dvar( "codx_stats_earned_values" ) or "", "^(%-?%d+) (%-?%d+) (%-?%d+)$" )
	if prestige then
		local gained = math.max( 0, codx_stats.xp( controller ) - tonumber( xp_set ) )
		codx_stats.write_prestige( controller, tonumber( prestige ) )
		codx_stats.write_xp( controller, tonumber( xp ) + gained )
	end
	for index = 1, #codx_stats.toggles, 1 do
		Engine.SetDvarBool( codx_stats.toggles[index].dvar, false )
	end
	Engine.Exec( "set codx_stats_reset_earned 1" )
	LUI.FlowManager.RequestLeaveMenu( element )
end

function codx_stats.max_out()
	if codx_dvar( "codx_stats_max" ) ~= "1" then
		return
	end
	Engine.Exec( "set codx_stats_max 0" )
	local controller = Engine.GetFirstActiveController()
	local prestige, level = codx_stats.top()
	codx_stats.change( controller, function ()
		codx_stats.write_prestige( controller, prestige )
		codx_stats.write_xp( controller, codx_stats.level_xp( level, prestige ) )
	end )
end

function codx_stats.settled( menu, action )
	return function ( element, event )
		if menu ~= nil and menu.codxSettled == true then
			action( element, event )
		end
	end
end

function codx_stats.picker_text( picker, controller )
	if picker.shown then
		return tostring( picker.shown )
	end
	local ok, value = pcall( picker.get, controller )
	return ok and tostring( value ) or "?"
end

function codx_stats.add_row( menu, entry, display, left, right )
	codx_stats.add_select( menu, entry, display, codx_stats.settled( menu, left ), codx_stats.settled( menu, right ) )
end

function codx_stats.add_rows( menu, controller )
	menu.codxSettled = false
	menu:registerEventHandler( "codx_stats_settle", function ( element )
		element.codxSettled = true
	end )
	menu:addElement( LUI.UITimer.new( 400, "codx_stats_settle", nil, true ) )
	for index = 1, #codx_stats.pickers, 1 do
		local picker = codx_stats.pickers[index]
		codx_stats.add_row( menu, picker, function ()
			return codx_stats.picker_text( picker, controller )
		end, function ()
			codx_stats.picker_step( picker, controller, -1 )
		end, function ()
			codx_stats.picker_step( picker, controller, 1 )
		end )
	end
	for index = 1, #codx_stats.toggles, 1 do
		local toggle = codx_stats.toggles[index]
		local function flip()
			codx_stats.flip( toggle )
		end
		codx_stats.add_row( menu, toggle, function ()
			return Engine.Localize( codx_stats.is_on( toggle ) and "@LUA_MENU_ENABLED" or "@LUA_MENU_DISABLED" )
		end, flip, flip )
	end
	if codx_stats.modified() then
		menu:AddButton( "@CODX_STATS_RESET_EARNED", codx_stats.settled( menu, codx_stats.reset ), nil, false, nil, {
			desc_text = Engine.Localize( "@CODX_STATS_RESET_EARNED_RANK_DESC" )
		} )
	end
end

function codx_stats.menu_controller( properties )
	local controller = type( properties ) == "table" and ( properties.exclusiveController or properties.controller ) or nil
	if type( controller ) ~= "number" then
		return Engine.GetFirstActiveController()
	end
	return controller
end
