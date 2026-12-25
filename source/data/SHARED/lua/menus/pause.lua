function codx_menus.pause_quit( menu )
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

function codx_menus.wrap_pause( muted )
	local template = LUI.MenuTemplate
	if type( template ) ~= "table" or type( template.AddButton ) ~= "function" then
		return
	end
	local add_button = template.AddButton
	template.AddButton = function ( menu, label, ... )
		local hidden, stand_in = muted( label )
		if hidden then
			return stand_in
		end
		local button = add_button( menu, label, ... )
		if label == "@LUA_MENU_END_GAME" or label == "@LUA_MENU_LEAVE_GAME" then
			local ok, problem = pcall( codx_menus.pause_quit, menu )
			if not ok then
				codx_report( "pause menu", problem )
			end
		end
		return button
	end
end
