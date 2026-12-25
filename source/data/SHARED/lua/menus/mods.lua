do
	local rows_shown = 12
	local mods_pending = nil

	local function mods_dvar( name )
		return codx_dvar( name ) or ""
	end

	local function mods_folder( record )
		local bar = string.find( record, "|", 1, true )
		if bar then
			return string.sub( record, 1, bar - 1 )
		end
		return record
	end

	local function mods_current()
		if mods_pending ~= nil then
			return mods_pending
		end
		return mods_dvar( "codx_mod_loaded" )
	end

	local mods_focus = nil
	local mods_controller = nil

	local function mods_reopen( element )
		LUI.FlowManager.RequestLeaveMenu( element )
		LUI.FlowManager.RequestAddMenu( nil, "codx_mods_menu", true, mods_controller or Engine.GetFirstActiveController(), false )
	end

	local function mods_request( element, event, text, pending )
		mods_pending = pending
		mods_controller = event and event.controller or mods_controller
		pcall( Engine.SetDvarString, "codx_mod_request", text )
		mods_reopen( element )
	end

	local function mods_request_later( menu, event, text, pending )
		mods_pending = pending
		mods_controller = event and event.controller or mods_controller
		pcall( Engine.SetDvarString, "codx_mod_request", text )
		codx_menus.add_timer( menu, "codx_mods_reopen_timer", 300, "codx_mods_reopen", true )
	end

	local mods_delete = nil

	LUI.MenuBuilder.registerDef( "codx_mod_delete_popmenu", function ()
		return {
			type = "generic_yesno_popup",
			id = "codx_mod_delete_popmenu_id",
			properties = {
				popup_title = codx_text( "CODX_MOD_DELETE" ),
				message_text = codx_text( "CODX_MOD_DELETE_PROMPT" ),
				yes_action = function ( element, event )
					local pending = mods_delete
					mods_delete = nil
					if pending == nil then
						return
					end
					mods_focus = nil
					mods_request_later( pending.menu, event, "delete " .. pending.target, pending.target == mods_current() and "" or nil )
				end,
				no_action = function ( element, event )
					mods_delete = nil
				end
			}
		}
	end )

	local function mods_labels( menu, count )
		if count > 0 and mods_focus ~= nil then
			local loaded = mods_current()
			menu:AddHelp( {
				name = "add_button_helper_text",
				button_ref = "button_action",
				helper_text = codx_text( mods_focus == loaded and "CODX_MOD_UNLOAD" or "CODX_MOD_LOAD" ),
				side = "left",
				clickable = false
			} )
			menu:AddHelp( {
				name = "add_button_helper_text",
				button_ref = "button_alt1",
				helper_text = codx_text( "CODX_MOD_DELETE" ),
				side = "left",
				clickable = true
			}, function ( element, event )
				if mods_focus == nil then
					return
				end
				mods_delete = { menu = menu, target = mods_focus }
				pcall( LUI.FlowManager.RequestPopupMenu, menu, "codx_mod_delete_popmenu", true, event and event.controller or Engine.GetFirstActiveController(), false )
			end )
		end
		menu:AddHelp( {
			name = "add_button_helper_text",
			button_ref = "button_alt2",
			helper_text = codx_text( "CODX_MOD_REFRESH" ),
			side = "left",
			clickable = true
		}, function ( element, event )
			mods_request_later( menu, event, "refresh", nil )
		end )
	end

	local function mods_menu( root, properties )
		local menu = LUI.MenuTemplate.new( root, {
			menu_title = "@CODX_MODS_CAPS",
			menu_width = math.floor( CoD.DesignGridHelper( 5, 1 ) * 400 / 340 )
		} )
		mods_focus = nil
		menu.codx_ready = false
		menu:registerEventHandler( "codx_mods_reopen", function ( element, event )
			mods_reopen( menu )
		end )
		menu:registerEventHandler( "codx_mods_ready", function ( element, event )
			menu.codx_ready = true
		end )
		codx_menus.add_timer( menu, "codx_mods_ready_timer", 250, "codx_mods_ready", true )
		local count = 0
		local total = tonumber( mods_dvar( "codx_mods_count" ) ) or 0
		for index = 0, total - 1, 1 do
			local folder = mods_folder( mods_dvar( "codx_mod_" .. index ) )
			if folder ~= "" then
				count = count + 1
				if mods_focus == nil then
					mods_focus = folder
				end
				local button = menu:AddButton( folder, function ( element, event )
					if not menu.codx_ready then
						return
					end
					if folder == mods_current() then
						mods_request( element, event, "unload", "" )
					else
						mods_request( element, event, "load " .. folder, folder )
					end
				end )
				if type( button ) == "table" and type( button.properties ) == "table" then
					button.properties.button_over_func = function ()
						if mods_focus ~= folder then
							mods_focus = folder
							mods_labels( menu, count )
						end
					end
				end
			end
		end
		if count > rows_shown then
			pcall( function ()
				menu:InitScrolling()
			end )
		end
		codx_wrap_lists( menu.list )
		menu:AddBackButton()
		mods_labels( menu, count )
		return menu
	end

	LUI.MenuBuilder.registerType( "codx_mods_menu", mods_menu )
end
