do
	local function controller_of( event )
		return event and event.controller or Engine.GetFirstActiveController()
	end

	local function fresh_start_level()
		local ok, top = pcall( Rank.GetMaxRank )
		return ( ok and tonumber( top ) or 49 ) + 1
	end

	local function fresh_start_ready( controller )
		local ok, ready = pcall( function ()
			return codx_stats.xp( controller ) >= codx_stats.level_xp( fresh_start_level() + 1 )
		end )
		return ok and ready == true
	end

	local function locked_text()
		return Engine.Localize( "LUA_MP_FRONTEND_PRESTIGE_SUBHEADER", fresh_start_level() )
	end

	local function fresh_start_open( element, event )
		if not fresh_start_ready( controller_of( event ) ) then
			return
		end
		local menu = element.menu
		LUI.FlowManager.RequestPopupMenu( element, "generic_yesno_popup", true, controller_of( event ), false, {
			popup_title = Engine.Localize( "@CODX_FRESH_START_CAPS" ),
			message_text = Engine.Localize( "@CODX_FRESH_START_WARNING" ),
			yes_text = Engine.Localize( "@CODX_FRESH_START_CONFIRM" ),
			no_text = Engine.Localize( "@LUA_MENU_CANCEL" ),
			yes_action = function ()
				Engine.Exec( "set codx_stats_fresh_start 1" )
				if menu then
					menu:addElement( LUI.UITimer.new( 250, "codx_fresh_start_done", nil, true ) )
				end
			end
		} )
	end

	local function add_fresh_start( menu, add_button )
		local ready = fresh_start_ready( Engine.GetFirstActiveController() )
		add_button( menu, "@CODX_FRESH_START", fresh_start_open, not ready, false, nil, {
			desc_text = ready and Engine.Localize( "@CODX_FRESH_START_DESC" ) or locked_text()
		} )
		menu:registerEventHandler( "codx_fresh_start_done", function ( element )
			LUI.FlowManager.RequestLeaveMenu( element )
		end )
	end

	local function prestige_menu()
		return Engine.GetOnlineGame() and not Engine.GetDvarBool( "xblive_privatematch" )
	end

	local function describe( menu )
		local element = menu:AddBottomDescription( menu.list.buttonCount )
		element:registerAnimationState( "default", {
			topAnchor = true,
			bottomAnchor = false,
			leftAnchor = true,
			rightAnchor = false,
			top = LUI.MenuTemplate.ListTop + menu.list.buttonCount * LUI.MenuTemplate.ButtonStyle.height + 15,
			left = 0,
			width = 900,
			height = 32
		} )
		element:animateToState( "default" )
	end

	local function hook_fresh_start()
		local types = LUI.MenuBuilder.m_types_build
		local original = type( types ) == "table" and types.OperatorMenu
		if type( original ) ~= "function" then
			codx_report( "fresh start", "OperatorMenu not found" )
			return
		end
		types.OperatorMenu = function ( ... )
			local template = LUI.MenuTemplate
			local add_button = template.AddButton
			local added = not prestige_menu()
			local shown = false
			local function try_add( menu )
				if added then
					return
				end
				added = true
				local ok, err = pcall( add_fresh_start, menu, add_button )
				shown = ok
				if not ok then
					codx_report( "fresh start button", err )
				end
			end
			template.AddButton = function ( menu, label, action, disabled, upper, locking, extra )
				local settings = {}
				for key, value in pairs( extra or {} ) do
					settings[key] = value
				end
				settings.desc_text = settings.desc_text or ""
				local button = add_button( menu, label, action, disabled, upper, locking, settings )
				if label == "@MPUI_PRESTIGE" then
					try_add( menu )
				end
				return button
			end
			local ok, menu = pcall( original, ... )
			template.AddButton = add_button
			if not ok then
				error( menu, 0 )
			end
			try_add( menu )
			if shown then
				local described, err = pcall( describe, menu )
				if not described then
					codx_report( "fresh start text", err )
				end
			end
			return menu
		end
	end

	hook_fresh_start()
end
