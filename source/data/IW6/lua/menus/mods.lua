do
	local mods_dims = {
		menu_top = 117,
		menu_left = 0,
		menu_right = 445
	}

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

	local function mods_request( text )
		pcall( Engine.SetDvarString, "codx_mod_request", text )
	end

	local mods_pending = nil
	local mods_focus = nil
	local mods_root = nil
	local mods_count = 0

	local function mods_current()
		if mods_pending ~= nil then
			return mods_pending
		end
		return mods_dvar( "codx_mod_loaded" )
	end

	local function mods_reopen( element, event )
		local controller = event and event.controller or Engine.GetFirstActiveController()
		LUI.FlowManager.RequestLeaveMenu( element )
		codx_menus.open_mods( nil, { controller = controller } )
	end

	local mods_helpers

	local function mods_request_later( text, pending )
		mods_pending = pending
		mods_request( text )
		if mods_root then
			codx_menus.add_timer( mods_root, "codx_mods_reopen_timer", 300, "codx_mods_reopen", true )
		end
	end

	local function mods_feeder( element )
		local buttons = {}
		mods_count = 0
		mods_focus = nil
		local settings = rawget( _G, "GenericButtonSettings" )
		local variants = type( settings ) == "table" and settings.Variants or nil
		local count = tonumber( mods_dvar( "codx_mods_count" ) ) or 0
		for index = 0, count - 1, 1 do
			local folder = mods_folder( mods_dvar( "codx_mod_" .. index ) )
			if folder ~= "" then
				mods_count = mods_count + 1
				if mods_focus == nil then
					mods_focus = folder
				end
				buttons[#buttons + 1] = {
					type = "UIGenericButton",
					id = "codx_mod_button_" .. index,
					properties = {
						variant = type( variants ) == "table" and variants.Common or nil,
						button_text = folder,
						button_over_func = function ()
							if mods_focus ~= folder then
								mods_focus = folder
								if mods_root then
									mods_helpers( mods_root )
								end
							end
						end,
						button_action_func = function ( button, event )
							if not ( mods_root and mods_root.codx_ready ) then
								return
							end
							if folder == mods_current() then
								mods_pending = ""
								mods_request( "unload" )
							else
								mods_pending = folder
								mods_request( "load " .. folder )
							end
							mods_reopen( button, event )
						end
					}
				}
			end
		end
		return buttons
	end

	mods_helpers = function ( element )
		mods_root = element
		element:dispatchEventToRoot( {
			name = "add_button_helper_text",
			button_ref = "button_secondary",
			helper_text = Engine.Localize( "@LUA_MENU_BACK" ),
			side = "left",
			clickable = true,
			immediate = true
		} )
		if mods_count > 0 and mods_focus ~= nil then
			element:dispatchEventToRoot( {
				name = "add_button_helper_text",
				button_ref = "button_action",
				helper_text = codx_text( mods_focus == mods_current() and "CODX_MOD_UNLOAD" or "CODX_MOD_LOAD" ),
				side = "left",
				clickable = true,
				immediate = true
			} )
			element:dispatchEventToRoot( {
				name = "add_button_helper_text",
				button_ref = "button_alt1",
				helper_text = codx_text( "CODX_MOD_DELETE" ),
				side = "left",
				clickable = true,
				immediate = true
			} )
		end
		element:dispatchEventToRoot( {
			name = "add_button_helper_text",
			button_ref = "button_alt2",
			helper_text = codx_text( "CODX_MOD_REFRESH" ),
			side = "left",
			clickable = true,
			immediate = true
		} )
	end

	local function mods_list_state()
		local dims = rawget( _G, "GenericMenuDims" )
		if type( dims ) ~= "table" or type( dims.menu_top ) ~= "number" then
			dims = mods_dims
		end
		local height = 40
		local settings = rawget( _G, "GenericButtonSettings" )
		if type( settings ) == "table" and type( settings.Styles ) == "table" and type( settings.Styles.GradientButton ) == "table" and type( settings.Styles.GradientButton.height ) == "number" then
			height = settings.Styles.GradientButton.height
		end
		return {
			leftAnchor = true,
			rightAnchor = false,
			topAnchor = true,
			bottomAnchor = false,
			left = dims.menu_left,
			right = dims.menu_right,
			top = dims.menu_top,
			bottom = dims.menu_top + height * 11 + 2 + 60
		}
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
					local target = mods_delete
					mods_delete = nil
					if target ~= nil then
						mods_request_later( "delete " .. target, target == mods_current() and "" or nil )
					end
				end,
				no_action = function ( element, event )
					mods_delete = nil
				end
			}
		}
	end )

	LUI.MenuBuilder.registerDef( "codx_mods_menu", function ()
		return {
			type = "UIElement",
			id = "codx_mods_menu_root",
			properties = {
				rotationAllowed = false
			},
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
					element.codx_ready = false
					mods_helpers( element )
					codx_wrap_lists( element )
					codx_menus.add_timer( element, "codx_mods_ready_timer", 250, "codx_mods_ready", true )
				end,
				codx_mods_ready = function ( element, event )
					element.codx_ready = true
				end,
				codx_mods_reopen = function ( element, event )
					mods_reopen( element, nil )
				end
			},
			children = {
				{
					type = "generic_menu_title",
					id = "codx_mods_title_id",
					properties = {
						menu_title = codx_text( "CODX_MODS_CAPS" )
					}
				},
				{
					type = LUI.UIScrollingVerticalList and "UIScrollingVerticalList" or "UIVerticalList",
					id = "codx_mods_list_id",
					childrenFeeder = mods_feeder,
					properties = {
						use_arrows = true,
						use_scrollbar = false,
						bar_width = 20
					},
					states = {
						default = mods_list_state()
					}
				},
				{
					type = "UIBindButton",
					id = "codx_mods_bind_id",
					handlers = {
						button_secondary = MBh.LeaveMenu(),
						button_alt2 = function ( element, event )
							mods_request_later( "refresh", nil )
						end,
						button_alt1 = function ( element, event )
							if mods_focus == nil then
								return
							end
							mods_delete = mods_focus
							pcall( LUI.FlowManager.RequestPopupMenu, element, "codx_mod_delete_popmenu", true, event and event.controller or Engine.GetFirstActiveController(), false )
						end
					}
				},
				{
					type = "button_helper_text_main",
					id = "codx_mods_helper_id"
				}
			}
		}
	end )

	codx_menus.open_mods = function ( element, event )
		if element then
			mods_pending = nil
		end
		LUI.FlowManager.RequestAddMenu( element, "codx_mods_menu", true, event and event.controller or Engine.GetFirstActiveController() )
	end
end
