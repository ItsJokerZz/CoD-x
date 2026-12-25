do
	local types = LUI.MenuBuilder.m_types_build
	local original = type( types ) == "table" and types.OperatorMenu
	if type( original ) == "function" then
		types.OperatorMenu = function ( ... )
			local template = LUI.MenuTemplate
			local add_button = template.AddButton
			local added = false
			template.AddButton = function ( menu, label, ... )
				local button = add_button( menu, label, ... )
				if label == "@MPUI_PRESTIGE" and not added then
					added = true
					add_button( menu, "@CODX_STATS_CAPS", "codx_stats_menu" )
				end
				return button
			end
			if Engine.GetDvarString( "codx_pc_server" ) ~= "1" then
				pcall( Engine.SetDvarBool, "xblive_privatematch", false )
			end
			local ok, menu = pcall( original, ... )
			template.AddButton = add_button
			if not ok then
				error( menu, 0 )
			end
			if not added and menu and type( menu.AddButton ) == "function" then
				menu:AddButton( "@CODX_STATS_CAPS", "codx_stats_menu" )
			end
			return menu
		end
	else
		codx_report( "stats button", "OperatorMenu not found" )
	end
end

do
	local function chosen_name( name )
		if type( name ) ~= "string" or name == "" then
			return name
		end
		local psn = Engine.GetDvarString( "codx_psn_name" )
		if psn == "" or name ~= psn then
			return name
		end
		local chosen = Engine.GetDvarString( "name" )
		if chosen == "" then
			return name
		end
		return chosen
	end
	local function is_local( name )
		if type( name ) ~= "string" or name == "" then
			return false
		end
		return name == Engine.GetDvarString( "codx_psn_name" ) or name == Engine.GetDvarString( "name" )
	end
	local wrapped = 0
	local libraries = { rawget( _G, "Lobby" ), rawget( _G, "Engine" ), rawget( _G, "Party" ) }
	for index = 1, 3, 1 do
		local library = libraries[index]
		if type( library ) == "table" and type( library.GetMemberName ) == "function" then
			local original = library.GetMemberName
			library.GetMemberName = function ( ... )
				return chosen_name( original( ... ) )
			end
			if type( library.GetMemberClanTag ) == "function" then
				local original_tag = library.GetMemberClanTag
				library.GetMemberClanTag = function ( ... )
					local tag = original_tag( ... )
					local ok, name = pcall( original, ... )
					if ok and is_local( name ) and Engine.GetDvarString( "codx_clan_tag" ) ~= nil then
						return Engine.GetDvarString( "codx_clan_tag" )
					end
					return tag
				end
			end
			wrapped = wrapped + 1
		end
	end
	if wrapped == 0 then
		codx_report( "name", "GetMemberName not found" )
	end
end

do
	local function with_exit( list )
		if type( list ) ~= "table" then
			return list
		end
		local anchor = nil
		local exit = nil
		for index = 1, #list, 1 do
			local item = list[index]
			if type( item ) == "table" then
				if item.id == "main_choose_exit_button" then
					exit = item
				elseif item.id == "main_choose_cancel_button" or anchor == nil then
					anchor = item
				end
			end
		end
		if exit == nil and anchor ~= nil then
			list[#list + 1] = codx_menus.exit_item( anchor )
		end
		return codx_menus.exit_only( list )
	end
	local choose_hooked = false
	local function hook_choose_exe()
		if choose_hooked then
			return
		end
		local popups = package and package.loaded and package.loaded["LUI.mp_menus.MPPopups"]
		if type( popups ) ~= "table" and LUI.mp_menus then
			popups = LUI.mp_menus.MPPopups
		end
		if type( popups ) ~= "table" or type( popups.MainChooseExeChildrenFeeder ) ~= "function" then
			return
		end
		local original = popups.MainChooseExeChildrenFeeder
		popups.MainChooseExeChildrenFeeder = function ( ... )
			return with_exit( original( ... ) )
		end
		choose_hooked = true
	end
	hook_choose_exe()
	codx_menus.wrap_popups( function ( name )
		if name ~= "main_choose_exe_popup_menu" then
			return
		end
		hook_choose_exe()
		if not choose_hooked then
			codx_report( "exit game", "MainChooseExeChildrenFeeder not found" )
		end
	end )
end

codx_menus.wrap_map_select()
