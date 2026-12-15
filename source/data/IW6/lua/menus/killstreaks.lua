do
	local killstreaks = {
		get_player_data = Engine.GetPlayerData,
		register_omnvar = LUI.UIElement and LUI.UIElement.registerOmnvarHandler,
		scroll = nil,
		cycles = nil,
		announcing = false
	}

	function killstreaks.state()
		local text = pc_dvar_text( "codx_ks_selected" )
		if type( text ) ~= "string" then
			return nil
		end
		local selected, cycles = string.match( text, "^(%-?%d+) (%d+)$" )
		if not selected then
			return nil
		end
		return tonumber( selected ), cycles
	end

	function killstreaks.announce( cycles )
		if killstreaks.cycles == nil then
			killstreaks.cycles = cycles
			return
		end
		if cycles == killstreaks.cycles or killstreaks.announcing or not killstreaks.scroll then
			return
		end
		killstreaks.cycles = cycles
		killstreaks.announcing = true
		pcall( killstreaks.scroll.handler, killstreaks.scroll.element, {
			name = "omnvar_update",
			omnvar = "ui_killstreak_scroll",
			value = 1
		} )
		killstreaks.announcing = false
	end

	Engine.GetPlayerData = function ( ... )
		local count = select( "#", ... )
		if count >= 2 and select( count, ... ) == "selectedIndex" and select( count - 1, ... ) == "killstreaksState" then
			local selected, cycles = killstreaks.state()
			if selected then
				killstreaks.announce( cycles )
				return selected
			end
			killstreaks.cycles = nil
		end
		return killstreaks.get_player_data( ... )
	end

	if type( killstreaks.register_omnvar ) == "function" then
		LUI.UIElement.registerOmnvarHandler = function ( element, name, handler, ... )
			if name == "ui_killstreak_scroll" and type( handler ) == "function" then
				killstreaks.scroll = {
					element = element,
					handler = handler
				}
			end
			return killstreaks.register_omnvar( element, name, handler, ... )
		end
	end
end
