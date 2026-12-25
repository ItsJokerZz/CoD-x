do
	local fresh_start_menu = nil

	local function fresh_start_ready( controller )
		local ok, ready = pcall( function ()
			local prestige = codx_stats.prestige( controller ) or 0
			local top = codx_stats.max_rank( prestige )
			return codx_stats.xp( controller ) >= codx_stats.level_xp( top + 2, prestige )
		end )
		return ok and ready == true
	end

	local function fresh_start_popup( root, properties )
		return LUI.MenuBuilder.BuildRegisteredType( "generic_yesno_popup", {
			popup_title = Engine.Localize( "@CODX_FRESH_START_CAPS" ),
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
							return codx_stats.max_rank( codx_stats.prestige( controller ) ) + 1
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
end
