do
	local killstreaks = {
		get_omnvar = Game and Game.GetOmnvar,
		register_omnvar = LUI.UIElement and LUI.UIElement.registerOmnvarHandler,
		handlers = {},
		timed = {},
		last = nil
	}

	function killstreaks.state()
		local text = codx_dvar( "codx_ks_selected" )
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
