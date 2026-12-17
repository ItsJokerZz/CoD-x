do
	local function hidden_button()
		return setmetatable( {}, {
			__index = function ()
				return function ()
				end
			end
		} )
	end

	LUI.MenuBuilder.registerDef( "codx_quit_popmenu", function ()
		return {
			type = "generic_yesno_popup",
			id = "codx_quit_popmenu_id",
			properties = {
				popup_title = Engine.Localize( "@MENU_NOTICE" ),
				message_text = Engine.Localize( "@MENU_QUIT_WARNING" ),
				yes_action = function ( element, event )
					Engine.Exec( "set codx_exit 1" )
				end
			}
		}
	end )

	local function pause_quit( menu )
		if menu == nil or menu.list == nil or menu.codxQuit then
			return
		end
		menu.codxQuit = true
		local style = LUI.MenuTemplate.ButtonStyle
		local height = type( style ) == "table" and tonumber( style.height ) or 30
		local gap = height * 9.5
		if gap > 0 then
			menu:AddSpacing( gap )
		end
		menu:AddButton( "@CODX_QUIT_HOME_CAPS", MBh.PopupMenu( "codx_quit_popmenu", false, false ) )
		local top = tonumber( LUI.MenuTemplate.ListTop ) or 60
		local rows = tonumber( menu.list.buttonCount ) or 6
		local tall = CoD.CreateState( 0, top, CoD.DesignGridHelper( 5, 1 ), top + gap + ( rows + 1 ) * height, CoD.AnchorTypes.TopLeft )
		menu.list:registerAnimationState( "codx_tall", tall )
		menu.list:animateToState( "codx_tall" )
	end

	local template = LUI.MenuTemplate
	if type( template ) == "table" and type( template.AddButton ) == "function" then
		local add_button = template.AddButton
		template.AddButton = function ( menu, text, ... )
			local label = type( text ) == "string" and text or ""
			if string.find( label, "MUTE_PLAYERS", 1, true ) then
				return hidden_button()
			end
			local button = add_button( menu, text, ... )
			if label == "@LUA_MENU_END_GAME" or label == "@LUA_MENU_LEAVE_GAME" then
				local ok, failure = pcall( pause_quit, menu )
				if not ok then
					pcall( Engine.Exec, "set codx_lua_error \"" .. string.sub( string.gsub( "pause quit: " .. tostring( failure ), "\"", "'" ), 1, 200 ) .. "\"" )
				end
			end
			return button
		end
	end
end
