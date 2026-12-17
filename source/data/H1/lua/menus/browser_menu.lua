local sl_quote = string.char( 34 )
local sl_unsafe = "[" .. string.char( 34, 92, 59, 10, 13 ) .. "]"

local function sl_report( where, problem )
	local text = string.gsub( tostring( problem ), sl_unsafe, " " )
	Engine.Exec( "set codx_lua_error " .. sl_quote .. where .. ": " .. string.sub( text, 1, 200 ) .. sl_quote )
end

local function sl_guard( where, func )
	return function ( ... )
		local ok, first, second = pcall( func, ... )
		if not ok then
			sl_report( where, first )
			return nil
		end
		return first, second
	end
end

local sl_image_width = sl_detail_right - sl_detail_left
local sl_image_height = math.floor( sl_image_width * 9 / 16 )

local function list_rebuild( list )
	list:processEvent( {
		name = "refresh_scroll_list",
		dispatchChildren = true
	} )
end

local sl_focused = nil

local function list_signature()
	local text = sl_tab .. "\n" .. (Engine.GetDvarString( "h1_sl_state" ) or "")
	if sl_tab == 3 then
		text = text .. "\n" .. (Engine.GetDvarString( "h1_sl_fav" ) or "")
	elseif sl_tab == 4 then
		text = text .. "\n" .. (Engine.GetDvarString( "h1_sl_recent" ) or "")
	end
	local count = math.min( sl_max_rows, tonumber( Engine.GetDvarString( "h1_sl_count" ) ) or 0 )
	for index = 0, count - 1, 1 do
		text = text .. "\n" .. (Engine.GetDvarString( string.format( "h1_sl_%02d", index ) ) or "")
	end
	return text
end

local function status_text()
	if Engine.GetDvarString( "h1_sl_state" ) == "searching" then
		return codx_text( "CODX_RETRIEVING_SERVERS" )
	end
	local count = #server_rows()
	if count == 1 then
		return codx_text( "CODX_ONE_SERVER" )
	end
	return codx_text( "CODX_SERVER_COUNT", count )
end

local function favorite_helper( element, favorite )
	local data = LUI.FlowManager.GetMenuScopedDataFromElement( element )
	if data and data.menu then
		data.menu:processEvent( {
			name = "add_button_helper_text",
			button_ref = "button_alt2",
			helper_text = codx_text( favorite and "CODX_UNFAVORITE" or "CODX_FAVORITE" ),
			side = "left",
			clickable = true
		} )
	end
end

local function browser_helpers( element )
	element:processEvent( {
		name = "add_button_helper_text",
		button_ref = "button_action",
		helper_text = Engine.Localize( "@MENU_JOIN_GAME1" ),
		side = "left",
		clickable = true
	} )
	element:processEvent( LUI.ButtonHelperText.CommonEvents.addBackButton )
	element:processEvent( {
		name = "add_button_helper_text",
		button_ref = "button_alt1",
		helper_text = Engine.Localize( "@MENU_SB_TOOLTIP_BTN_REFRESH" ),
		side = "left",
		clickable = true
	} )
	element:processEvent( {
		name = "add_button_helper_text",
		button_ref = "button_alt2",
		helper_text = codx_text( "CODX_FAVORITE" ),
		side = "left",
		clickable = true
	} )
end

local function browser_create( element, event )
	local data = LUI.FlowManager.GetMenuScopedDataFromElement( element )
	data.menu = element
	data.signature = nil
	browser_helpers( element )
end

local function browser_refresh_helpers( element, event )
	browser_helpers( element )
	if sl_focused then
		favorite_helper( element, is_favorite( sl_focused.address ) )
	end
end

local function browser_update( element, event )
	local data = LUI.FlowManager.GetMenuScopedDataFromElement( element )
	local signature = list_signature()
	if signature ~= data.signature then
		data.signature = signature
		list_rebuild( element )
		element:dispatchEventToRoot( {
			name = "h1_sl_bar_hide",
			dispatchChildren = true
		} )
		element:processEvent( {
			name = "gain_focus",
			immediate = true
		} )
	end
end

local function browser_refresh( element, event )
	Engine.Exec( "set h1_sl_refresh 1" )
	local data = LUI.FlowManager.GetMenuScopedDataFromElement( element )
	data.signature = nil
	if data.serverList then
		data.serverList:processEvent( {
			name = "lose_focus",
			immediate = true
		} )
		list_rebuild( data.serverList )
	end
end

local sl_password = { address = nil, text = "", waiting = false }

function sl_password.clean( text )
	return ( string.gsub( text or "", "[\"\\;%c]", "" ) )
end

function sl_password.connect( address, password )
	Engine.Exec( "set h1_sl_password \"" .. sl_password.clean( password ) .. "\"" )
	Engine.Exec( "set h1_sl_joined " .. address )
	Engine.Exec( "set h1_sl_connect " .. address )
end

function sl_password.ask( controller )
	local lobby = Lobby
	local codx_cod = CoD
	local limit = type( lobby ) == "table" and tonumber( lobby.PasswordLength ) or 32
	local kind = type( codx_cod ) == "table" and type( codx_cod.KeyboardInputTypes ) == "table" and tonumber( codx_cod.KeyboardInputTypes.Password ) or nil
	sl_password.waiting = true
	if kind then
		Engine.OpenScreenKeyboard( controller, codx_text( "CODX_PASSWORD" ), sl_password.text, limit, false, false, kind )
	else
		Engine.OpenScreenKeyboard( controller, codx_text( "CODX_PASSWORD" ), sl_password.text, limit, false, false )
	end
end

function sl_password.typed( element, event )
	if not sl_password.waiting then
		return
	end
	sl_password.waiting = false
	local address = sl_password.address
	if type( event.text ) ~= "string" or not address or address == "" then
		return
	end
	sl_password.text = sl_password.clean( event.text )
	sl_password.connect( address, sl_password.text )
end

LUI.MenuBuilder.registerDef( "codx_pc_mod_popmenu", function ()
	return {
		type = "generic_confirmation_popup",
		id = "codx_pc_mod_popmenu_id",
		properties = {
			popup_title = Engine.Localize( "@MENU_NOTICE" ),
			message_text = codx_text( "CODX_PC_MODS_UNSUPPORTED" ),
			button_text = Engine.Localize( "@MENU_OK" )
		}
	}
end )

LUI.MenuBuilder.registerDef( "codx_hmw_popmenu", function ()
	return {
		type = "generic_confirmation_popup",
		id = "codx_hmw_popmenu_id",
		properties = {
			popup_title = Engine.Localize( "@MENU_NOTICE" ),
			message_text = codx_text( "CODX_HMW_UNSUPPORTED" ),
			button_text = Engine.Localize( "@MENU_OK" )
		}
	}
end )

local function browser_join( element, event )
	local record = Engine.GetDvarString( string.format( "h1_sl_%02d", event.idx ) )
	local fields = split_record( record or "" )
	local address = fields[7]
	if not address or address == "" then
		return
	end
	if fields[16] == "other" then
		LUI.FlowManager.RequestPopupMenu( element, "codx_hmw_popmenu", true, event.controller or Engine.GetFirstActiveController(), false )
		return
	end
	if fields[10] and fields[10] ~= "" then
		LUI.FlowManager.RequestPopupMenu( element, "codx_pc_mod_popmenu", true, event.controller or Engine.GetFirstActiveController(), false )
		return
	end
	if fields[12] == "1" then
		if sl_password.address ~= address then
			sl_password.text = ""
		end
		sl_password.address = address
		sl_password.ask( event.controller or Engine.GetFirstActiveController() )
		return
	end
	sl_password.connect( address, "" )
end

local function box( id, left, top, right, bottom, color, alpha )
	return {
		type = "UIImage",
		id = id,
		states = {
			default = {
				topAnchor = true,
				bottomAnchor = false,
				leftAnchor = true,
				rightAnchor = false,
				left = left,
				top = top,
				width = right - left,
				height = bottom - top,
				red = color.r,
				green = color.g,
				blue = color.b,
				material = RegisterMaterial( "white" ),
				alpha = alpha
			}
		}
	}
end

local function label( id, text, left, top, right, height, font, color, on_focus, alignment )
	local def = {
		type = "UIText",
		id = id,
		properties = {
			text = text
		},
		states = {
			default = {
				font = font or sl_body_font(),
				alignment = alignment or LUI.Alignment.Left,
				topAnchor = true,
				bottomAnchor = false,
				leftAnchor = true,
				rightAnchor = false,
				left = left,
				top = top,
				width = right - left,
				height = height,
				red = (color or Colors.white).r,
				green = (color or Colors.white).g,
				blue = (color or Colors.white).b,
				alpha = 1
			}
		}
	}
	if on_focus then
		def.handlers = {
			h1_sl_focus = function ( element, event )
				element:setText( on_focus( event.row, event ) )
			end
		}
	end
	return def
end

local function switch_tab( element, step )
	sl_tab = sl_tab + step
	if sl_tab < 1 then
		sl_tab = #sl_tabs
	elseif #sl_tabs < sl_tab then
		sl_tab = 1
	end
	sl_focused = nil
	MBh.EmitEventToRoot( {
		name = "h1_sl_tab",
		tab = sl_tab,
		dispatchChildren = true
	} )( element, {} )
	if sl_tab == 2 then
		Engine.Exec( "set h1_sl_refresh 1" )
	end
end

local function select_tab( element, index )
	if index ~= sl_tab then
		switch_tab( element, index - sl_tab )
	end
end

local function shoulder_text( side )
	local ok, gamepad = pcall( Engine.IsGamepadEnabled )
	if ok and ( gamepad == false or gamepad == 0 ) then
		return Engine.Localize( "@PLATFORM_KB_" .. side .. "_SHOULDER_BUTTON" )
	end
	return Engine.Localize( "@LUA_MENU_PAD_" .. side .. "_SHOULDER_BUTTON" )
end

local function shoulder_label( id, side, left )
	local def = label( id, shoulder_text( side ), left, 103, left + 44, 28, sl_title_font(), sl_label_text, nil, LUI.Alignment.Center )
	def.handlers = def.handlers or {}
	def.handlers.refresh_button_helper = function ( element, event )
		element:setText( shoulder_text( side ) )
	end
	return def
end

local function toggle_favorite( element, event )
	if not sl_focused then
		return
	end
	local favorite = not is_favorite( sl_focused.address )
	Engine.Exec( "set h1_sl_favorite " .. sl_focused.address )
	MBh.EmitEventToRoot( {
		name = "h1_sl_fav_state",
		favorite = favorite,
		dispatchChildren = true
	} )( element, {} )
end

local function tab_def( index, left, width )
	local selected = index == sl_tab
	return {
		type = "UIButton",
		id = "h1_sl_tab_" .. index,
		handlers = {
			menu_create = function ( element, event )
				if type( FocusType ) == "table" and FocusType.MouseOver then
					element.m_requireFocusType = FocusType.MouseOver
				end
				element:setHandleMouseButton( true )
			end,
			leftmousedown = function ( element, event )
				select_tab( element, index )
			end,
			button_action = function ( element, event )
				select_tab( element, index )
			end
		},
		states = {
			default = {
				topAnchor = true,
				bottomAnchor = false,
				leftAnchor = true,
				rightAnchor = false,
				left = left,
				top = 102,
				width = width,
				height = 30
			}
		},
		children = {
			{
				type = "UIImage",
				id = "h1_sl_tab_bg_" .. index,
				states = {
					default = {
						topAnchor = true,
						bottomAnchor = true,
						leftAnchor = true,
						rightAnchor = true,
						top = 0,
						bottom = 0,
						left = 0,
						right = 0,
						red = 1,
						green = 1,
						blue = 1,
						material = RegisterMaterial( "white" ),
						alpha = 0.08
					},
					selected = {
						red = sl_accent.r,
						green = sl_accent.g,
						blue = sl_accent.b,
						alpha = 0.95
					}
				},
				handlers = {
					menu_create = function ( element, event )
						if index == sl_tab then
							element:animateToState( "selected" )
						end
					end,
					h1_sl_tab = function ( element, event )
						element:animateToState( event.tab == index and "selected" or "default" )
					end
				}
			},
			{
				type = "UIText",
				id = "h1_sl_tab_text_" .. index,
				properties = {
					text = codx_text( sl_tabs[index] )
				},
				states = {
					default = {
						font = sl_title_font(),
						alignment = LUI.Alignment.Center,
						topAnchor = false,
						bottomAnchor = false,
						leftAnchor = true,
						rightAnchor = true,
						left = 0,
						right = 0,
						top = -8,
						bottom = 8,
						red = 1,
						green = 1,
						blue = 1,
						alpha = 1
					},
					selected = {
						red = sl_over_text.r,
						green = sl_over_text.g,
						blue = sl_over_text.b,
						alpha = 1
					}
				},
				handlers = {
					menu_create = function ( element, event )
						if index == sl_tab then
							element:animateToState( "selected" )
						end
					end,
					h1_sl_tab = function ( element, event )
						element:animateToState( event.tab == index and "selected" or "default" )
					end
				}
			}
		}
	}
end

local function tab_bar()
	local children = {}
	local hint_width = 44
	local width = 150
	local left = sl_list_left
	children[#children + 1] = shoulder_label( "h1_sl_tab_l1", "LEFT", left )
	left = left + hint_width + 6
	for index = 1, #sl_tabs, 1 do
		children[#children + 1] = tab_def( index, left, width )
		left = left + width + 6
	end
	children[#children + 1] = shoulder_label( "h1_sl_tab_r1", "RIGHT", left )
	return {
		type = "UIElement",
		id = "h1_sl_tabs_id",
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
		children = children
	}
end

local function detail_name( left, right )
	local font = sl_title_font()
	local width = right - 90 - left
	local text = scroll_text( "h1_sl_detail_name", "", 20, font, Colors.white )
	text.handlers = {
		h1_sl_focus = function ( element, event )
			if element.codx_shown ~= event.row.host then
				element.codx_shown = event.row.host
				scroll_start( element, event.row.host, width, font, 20 )
			end
		end,
		h1_sl_tab = function ( element, event )
			element.codx_shown = nil
			scroll_stop( element, "" )
		end
	}
	return scroll_box( "h1_sl_detail_name_box", {
		topAnchor = true,
		bottomAnchor = false,
		leftAnchor = true,
		rightAnchor = false,
		left = left,
		right = right - 90,
		top = sl_top + 2,
		bottom = sl_top + 22
	}, text )
end

local function hmw_badge( right, top )
	local width = 78
	local height = 18
	return {
		type = "UIElement",
		id = "h1_sl_detail_hmw",
		states = {
			default = {
				topAnchor = true,
				bottomAnchor = false,
				leftAnchor = true,
				rightAnchor = false,
				left = right - width,
				top = top,
				width = width,
				height = height,
				alpha = 0
			},
			shown = {
				alpha = 1
			}
		},
		handlers = {
			h1_sl_focus = function ( element, event )
				element:animateToState( event.row and event.row.hmw and "shown" or "default" )
			end,
			h1_sl_tab = function ( element, event )
				element:animateToState( "default" )
			end
		},
		children = {
			box( "h1_sl_detail_hmw_box", 0, 0, width, height, Colors.black, 0.7 ),
			label( "h1_sl_detail_hmw_text", codx_text( "CODX_HMW_SERVER_CAPS" ), 0, 2, width, 14, nil, sl_accent, nil, LUI.Alignment.Center )
		}
	}
end

local function detail_panel()
	local left = sl_detail_left
	local right = sl_detail_right
	local image_top = sl_top + 30
	local image_bottom = image_top + sl_image_height
	local info_top = image_bottom + 14
	return {
		type = "UIElement",
		id = "h1_sl_detail_id",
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
		children = {
			detail_name( left, right ),
			box( "h1_sl_detail_frame", left - 2, image_top - 2, right + 2, image_bottom + 2, Colors.black, 0.8 ),
			{
				type = "UIImage",
				id = "h1_sl_detail_image",
				states = {
					default = {
						topAnchor = true,
						bottomAnchor = false,
						leftAnchor = true,
						rightAnchor = false,
						left = left,
						top = image_top,
						width = right - left,
						height = sl_image_height,
						material = RegisterMaterial( "black" ),
						alpha = 0
					},
					shown = {
						alpha = 1
					}
				},
				handlers = {
					h1_sl_focus = function ( element, event )
						local image = map_image( event.row.map, event.row.image )
						if image then
							element:setImage( RegisterMaterial( image ) )
							element:animateToState( "shown" )
						else
							element:animateToState( "default" )
						end
					end
				}
			},
			hmw_badge( right, image_top ),
			box( "h1_sl_detail_strip", left, image_bottom - 46, right, image_bottom, Colors.black, 0.7 ),
			label( "h1_sl_detail_map", "", left + 10, image_bottom - 42, right - 10, 20, sl_title_font(), Colors.white, function ( row )
				return clip_text( map_display_name( row.map, row.longname ), 30 )
			end ),
			label( "h1_sl_detail_mode", "", left + 10, image_bottom - 20, right - 10, 14, nil, sl_accent, function ( row )
				return mode_text( row )
			end ),
			label( "h1_sl_detail_address", "", left + 10, image_bottom - 20, right - 10, 14, nil, Colors.white, function ( row )
				return row.address
			end, LUI.Alignment.Right ),
			label( "h1_sl_detail_mod_label", "", left, info_top, left + 150, 16, nil, Colors.white, function ( row )
				if mod_text( row ) ~= "" then
					return codx_text( "CODX_MOD" )
				end
				return ""
			end ),
			label( "h1_sl_detail_mod", "", left + 150, info_top, right, 16, nil, sl_accent, function ( row )
				return clip_text( mod_text( row ), 28 )
			end ),
			label( "h1_sl_detail_lock", "", left, info_top + 30, right, 16, nil, sl_accent, function ( row )
				if row.locked then
					return codx_text( "CODX_PASSWORD_PROTECTED" )
				end
				return ""
			end ),
			{
				type = "UIText",
				id = "h1_sl_detail_favorite",
				properties = {
					text = ""
				},
				states = {
					default = {
						font = sl_title_font(),
						alignment = LUI.Alignment.Right,
						topAnchor = true,
						bottomAnchor = false,
						leftAnchor = true,
						rightAnchor = false,
						left = left + 10,
						top = image_bottom - 40,
						width = right - left - 20,
						height = 14,
						red = sl_accent.r,
						green = sl_accent.g,
						blue = sl_accent.b,
						alpha = 1
					}
				},
				handlers = {
					h1_sl_focus = function ( element, event )
						sl_focused = event.row
						local favorite = is_favorite( event.row.address )
						element:setText( favorite and codx_text( "CODX_FAVORITE_CAPS" ) or "" )
						favorite_helper( element, favorite )
					end,
					h1_sl_fav_state = function ( element, event )
						element:setText( event.favorite and codx_text( "CODX_FAVORITE_CAPS" ) or "" )
						favorite_helper( element, event.favorite )
					end,
					h1_sl_tab = function ( element, event )
						element:setText( "" )
					end
				}
			}
		}
	}
end

local function scroll_bar()
	local track_top = sl_top + 30
	local track_height = sl_bottom - track_top
	local visible = math.max( 1, math.floor( track_height / sl_row_height ) )
	local first = 1
	local width = 5
	local track = box( "h1_sl_bar_track", 0, 0, width, track_height, { r = 0.75, g = 0.75, b = 0.75 }, 0 )
	local thumb = box( "h1_sl_bar_thumb", 0, 0, width, track_height, sl_accent, 0 )
	local function place( element, event, is_thumb )
		local total = event.total or 0
		local number = event.number or 0
		local state = {
			topAnchor = true,
			bottomAnchor = false,
			leftAnchor = true,
			rightAnchor = false,
			left = 0,
			width = width,
			top = 0,
			height = track_height,
			alpha = 0
		}
		if visible < total and 0 < number then
			if number < first then
				first = number
			elseif first + visible - 1 < number then
				first = number - visible + 1
			end
			first = math.max( 1, math.min( first, total - visible + 1 ) )
			if is_thumb then
				local size = math.max( 18, math.floor( track_height * visible / total ) )
				state.top = math.floor( (track_height - size) * (first - 1) / (total - visible) )
				state.height = size
				state.alpha = 1
			else
				state.alpha = 0.25
			end
		else
			first = 1
		end
		element:registerAnimationState( "codx_bar", state )
		element:animateToState( "codx_bar", is_thumb and 120 or 0 )
	end
	track.handlers = {
		h1_sl_focus = function ( element, event )
			place( element, event, false )
		end,
		h1_sl_bar_hide = function ( element, event )
			place( element, {}, false )
		end
	}
	thumb.handlers = {
		h1_sl_focus = function ( element, event )
			place( element, event, true )
		end,
		h1_sl_bar_hide = function ( element, event )
			place( element, {}, true )
		end
	}
	return {
		type = "UIElement",
		id = "h1_sl_bar",
		states = {
			default = {
				topAnchor = true,
				bottomAnchor = false,
				leftAnchor = true,
				rightAnchor = false,
				left = sl_list_right + 10,
				top = track_top,
				width = width,
				height = track_height
			}
		},
		children = {
			track,
			thumb
		}
	}
end

local function sl_helper_type()
	local found = nil
	for name, registry in pairs( LUI.MenuBuilder ) do
		if type( registry ) == "table" then
			if registry["button_helper_text_main"] ~= nil then
				return "button_helper_text_main"
			end
			for key, _ in pairs( registry ) do
				if not found and type( key ) == "string" and string.find( key, "helper_text", 1, true ) then
					found = key
				end
			end
		end
	end
	if found then
		return found
	end
	sl_report( "button bar", "no button helper element in this game" )
	return "UIElement"
end

local function server_browser_def()
	return {
		type = "UIElement",
		id = "h1_server_list_root",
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
			menu_create = sl_guard( "server browser open", browser_create ),
			refresh_button_helper = sl_guard( "server browser prompts", browser_refresh_helpers ),
			h1_select_server = sl_guard( "server browser join", browser_join ),
			text_input_complete = sl_guard( "server password", sl_password.typed )
		},
		children = {
			{
				type = "UIImage",
				id = "h1_sl_overlay_id",
				states = {
					default = {
						topAnchor = true,
						bottomAnchor = true,
						leftAnchor = true,
						rightAnchor = true,
						top = 0,
						bottom = 0,
						left = 0,
						right = 0,
						red = 0.03,
						green = 0.05,
						blue = 0.06,
						material = RegisterMaterial( "white" ),
						alpha = 0.92
					}
				}
			},
			label( "h1_sl_title_id", codx_text( "CODX_SERVER_BROWSER" ), sl_list_left, 44, sl_detail_right, 34, sl_title_font(), Colors.white ),
			box( "h1_sl_title_line", sl_list_left, 84, sl_detail_right, 87, sl_line, 1 ),
			tab_bar(),
			box( "h1_sl_list_back", sl_list_left, sl_top, sl_list_right, sl_bottom, Colors.black, 0.45 ),
			{
				type = "UIElement",
				id = "h1_sl_list_panel_id",
				states = {
					default = {
						topAnchor = true,
						bottomAnchor = false,
						leftAnchor = true,
						rightAnchor = false,
						left = sl_list_left,
						top = sl_top,
						width = sl_list_right - sl_list_left,
						height = sl_bottom - sl_top
					}
				},
				children = {
					header_def(),
					{
						type = "UIVerticalList",
						id = "h1_sl_list_id",
						focusable = true,
						properties = {
							scrollByChildHeight = true,
							disableOutsideChildren = true,
							sendScrollEvents = true,
							autoScroll = LUI.AutoScroll and LUI.AutoScroll.AnchoredEdges,
							autoScrollTime = 120
						},
						states = {
							default = {
								topAnchor = true,
								bottomAnchor = true,
								leftAnchor = true,
								rightAnchor = true,
								top = 30,
								bottom = 0,
								left = 0,
								right = 0
							}
						},
						childrenFeeder = sl_guard( "server list rows", list_feeder ),
						handlers = {
							refresh_scroll_list = function ( element, event )
								element:closeChildren()
								element:clearSavedState()
								element:processEvent( {
									name = "menu_refresh"
								} )
							end,
							h1_update_server_list = sl_guard( "server list update", browser_update ),
							menu_create = function ( element, event )
								LUI.FlowManager.GetMenuScopedDataFromElement( element ).serverList = element
								element:setUseStencil( true )
							end
						}
					}
				}
			},
			scroll_bar(),
			label( "h1_sl_counter_id", "0 / 0", sl_list_left, sl_bottom + 10, sl_list_left + 200, 16, nil, Colors.white, function ( row, event )
				return event.number .. " / " .. event.total
			end ),
			{
				type = "UIText",
				id = "h1_sl_status_id",
				properties = {
					text = ""
				},
				states = {
					default = {
						font = sl_title_font(),
						alignment = LUI.Alignment.Right,
						topAnchor = true,
						bottomAnchor = false,
						leftAnchor = true,
						rightAnchor = false,
						left = sl_list_left + 200,
						top = sl_bottom + 9,
						width = sl_list_right - sl_list_left - 200,
						height = 18,
						red = sl_accent.r,
						green = sl_accent.g,
						blue = sl_accent.b,
						alpha = 1
					}
				},
				handlers = {
					h1_update_server_list = function ( element, event )
						element:setText( status_text() )
					end
				}
			},
			detail_panel(),
			{
				type = sl_helper_type(),
				id = "h1_sl_helper_id"
			},
			{
				type = "UITimer",
				id = "h1_sl_timer_id",
				properties = {
					event = "h1_update_server_list",
					interval = 250,
					disposable = false,
					broadcastToRoot = true
				}
			},
			{
				type = "UIBindButton",
				id = "h1_sl_bind_id",
				handlers = {
					button_secondary = MBh.LeaveMenu(),
					button_alt1 = browser_refresh,
					button_alt2 = toggle_favorite,
					button_shoulderl = function ( element, event )
						switch_tab( element, -1 )
					end,
					button_shoulderr = function ( element, event )
						switch_tab( element, 1 )
					end
				}
			}
		}
	}
end

LUI.MenuBuilder.registerDef( "h1_server_list", sl_guard( "server browser layout", server_browser_def ) )

local open_server_browser = sl_guard( "server browser button", function ( element, event )
	sl_maps = nil
	sl_tab = 1
	sl_focused = nil
	sl_set_accent()
	LUI.FlowManager.RequestAddMenu( element, "h1_server_list", true, event and event.controller or Engine.GetFirstActiveController() )
end )
