do
	local browser = codx_browser

	local function keyboard_prompts()
		if codx_title.browser.keyboard_prompts then
			return codx_title.browser.keyboard_prompts()
		end
		local ok, gamepad = pcall( Engine.IsGamepadEnabled )
		return ok and ( gamepad == false or gamepad == 0 )
	end

	local function shoulder_text( side )
		if keyboard_prompts() then
			return Engine.Localize( "@PLATFORM_KB_" .. side .. "_SHOULDER_BUTTON" )
		end
		return Engine.Localize( "@LUA_MENU_PAD_" .. side .. "_SHOULDER_BUTTON" )
	end

	local function shoulder_label( name, side, left )
		local def = browser.label( name, shoulder_text( side ), left, 103, left + 44, 28, codx_title.browser.title_font(), codx_title.browser.label_color(), nil, LUI.Alignment.Center )
		def.handlers = {
			refresh_button_helper = function ( element, event )
				element:setText( shoulder_text( side ) )
			end
		}
		return def
	end

	local function tab_handlers( index )
		return {
			menu_create = function ( element, event )
				if index == browser.tab then
					element:animateToState( "selected" )
				end
			end,
			[browser.id( "tab" )] = function ( element, event )
				element:animateToState( event.tab == index and "selected" or "default" )
			end
		}
	end

	local function tab_background( index )
		local accent = browser.look.accent
		return {
			type = "UIImage",
			id = browser.id( "tab_bg_" .. index ),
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
					red = accent.r,
					green = accent.g,
					blue = accent.b,
					alpha = 0.95
				}
			},
			handlers = tab_handlers( index )
		}
	end

	local function tab_text( index )
		local selected = browser.look.tab_text
		return {
			type = "UIText",
			id = browser.id( "tab_text_" .. index ),
			properties = {
				text = codx_text( browser.tabs[index] )
			},
			states = {
				default = {
					font = codx_title.browser.title_font(),
					alignment = LUI.Alignment.Center,
					topAnchor = false,
					bottomAnchor = false,
					leftAnchor = true,
					rightAnchor = true,
					left = 0,
					right = 0,
					top = -browser.size( 8 ),
					bottom = browser.size( 8 ),
					red = 1,
					green = 1,
					blue = 1,
					alpha = 1
				},
				selected = selected and {
					red = selected.r,
					green = selected.g,
					blue = selected.b,
					alpha = 1
				} or nil
			},
			handlers = selected and tab_handlers( index ) or nil
		}
	end

	local function tab_def( index, left, width )
		local function select_tab( element, event )
			if index ~= browser.tab then
				browser.switch_tab( element, index - browser.tab )
			end
		end
		return {
			type = "UIButton",
			id = browser.id( "tab_" .. index ),
			handlers = {
				menu_create = function ( element, event )
					if type( FocusType ) == "table" and FocusType.MouseOver then
						element.m_requireFocusType = FocusType.MouseOver
					end
					element:setHandleMouseButton( true )
				end,
				leftmousedown = select_tab,
				button_action = select_tab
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
				tab_background( index ),
				tab_text( index )
			}
		}
	end

	local function tab_bar()
		local children = {}
		local hint_width = 44
		local width = 150
		local left = browser.list_left
		children[#children + 1] = shoulder_label( "tab_l1", "LEFT", left )
		left = left + hint_width + 6
		for index = 1, #browser.tabs, 1 do
			children[#children + 1] = tab_def( index, left, width )
			left = left + width + 6
		end
		children[#children + 1] = shoulder_label( "tab_r1", "RIGHT", left )
		return {
			type = "UIElement",
			id = browser.id( "tabs_id" ),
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

	local function scroll_bar()
		local track_top = browser.top + 30
		local track_height = browser.bottom - track_top
		local visible = math.max( 1, math.floor( track_height / browser.row_height ) )
		local first = 1
		local width = 5
		local track = browser.box( "bar_track", 0, 0, width, track_height, { r = 0.75, g = 0.75, b = 0.75 }, 0 )
		local thumb = browser.box( "bar_thumb", 0, 0, width, track_height, browser.look.accent, 0 )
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
		local function bar_handlers( is_thumb )
			return {
				[browser.id( "focus" )] = function ( element, event )
					place( element, event, is_thumb )
				end,
				[browser.id( "bar_hide" )] = function ( element, event )
					place( element, {}, is_thumb )
				end
			}
		end
		track.handlers = bar_handlers( false )
		thumb.handlers = bar_handlers( true )
		return {
			type = "UIElement",
			id = browser.id( "bar" ),
			states = {
				default = {
					topAnchor = true,
					bottomAnchor = false,
					leftAnchor = true,
					rightAnchor = false,
					left = browser.list_right + 10,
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

	local function list_style()
		if codx_title.browser.list then
			return codx_title.browser.list()
		end
		return {
			type = "UIVerticalList",
			stencil = true,
			rebuilds = true,
			properties = {
				scrollByChildHeight = true,
				disableOutsideChildren = true,
				sendScrollEvents = true,
				autoScroll = LUI.AutoScroll and LUI.AutoScroll.AnchoredEdges,
				autoScrollTime = 120
			}
		}
	end

	local function server_list()
		local style = list_style()
		local handlers = {
			[codx_title.prefix .. "_update_server_list"] = codx_guard( "server list update", browser.update ),
			menu_create = function ( element, event )
				LUI.FlowManager.GetMenuScopedDataFromElement( element ).serverList = element
				if style.stencil then
					element:setUseStencil( true )
				end
			end
		}
		if style.rebuilds then
			handlers.refresh_scroll_list = function ( element, event )
				element:closeChildren()
				element:clearSavedState()
				element:processEvent( {
					name = "menu_refresh"
				} )
			end
		end
		return {
			type = style.type,
			id = browser.id( "list_id" ),
			focusable = true,
			properties = style.properties,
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
			childrenFeeder = codx_guard( "server list rows", browser.list_items ),
			handlers = handlers
		}
	end

	local function status_label()
		local def = browser.label( "status_id", "", browser.list_left + 200, browser.bottom + 9, browser.list_right, browser.size( 18 ), codx_title.browser.title_font(), browser.look.accent, nil, LUI.Alignment.Right )
		def.handlers = {
			[codx_title.prefix .. "_update_server_list"] = function ( element, event )
				element:setText( browser.status_text() )
			end
		}
		return def
	end

	local function helper_bar()
		local def = codx_title.browser.helper_bar and codx_title.browser.helper_bar( browser ) or {}
		def.type = "button_helper_text_main"
		def.id = browser.id( "helper_id" )
		return def
	end

	local function server_browser_def()
		browser.look = codx_title.browser.look()
		local handlers = {
			menu_create = codx_guard( "server browser open", browser.create ),
			[codx_title.prefix .. "_select_server"] = codx_guard( "server browser join", browser.join ),
			text_input_complete = codx_guard( "server password", browser.password_typed )
		}
		if codx_title.browser.refresh_prompts then
			handlers.refresh_button_helper = codx_guard( "server browser prompts", browser.refresh_helpers )
		end
		return {
			type = "UIElement",
			id = codx_title.prefix .. "_server_list_root",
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
			handlers = handlers,
			children = {
				{
					type = "UIImage",
					id = browser.id( "overlay_id" ),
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
				browser.label( "title_id", codx_text( "CODX_SERVER_BROWSER" ), browser.list_left, 78 - browser.size( 34 ), browser.detail_right, browser.size( 34 ), codx_title.browser.title_font(), Colors.white ),
				browser.box( "title_line", browser.list_left, 84, browser.detail_right, 87, browser.look.line, 1 ),
				tab_bar(),
				browser.box( "list_back", browser.list_left, browser.top, browser.list_right, browser.bottom, Colors.black, 0.45 ),
				{
					type = "UIElement",
					id = browser.id( "list_panel_id" ),
					states = {
						default = {
							topAnchor = true,
							bottomAnchor = false,
							leftAnchor = true,
							rightAnchor = false,
							left = browser.list_left,
							top = browser.top,
							width = browser.list_right - browser.list_left,
							height = browser.bottom - browser.top
						}
					},
					children = {
						browser.header(),
						server_list()
					}
				},
				scroll_bar(),
				browser.label( "counter_id", "0 / 0", browser.list_left, browser.bottom + 10, browser.list_left + 200, browser.size( 16 ), nil, Colors.white, function ( row, event )
					return event.number .. " / " .. event.total
				end ),
				status_label(),
				browser.details(),
				helper_bar(),
				{
					type = "UITimer",
					id = browser.id( "timer_id" ),
					properties = {
						event = codx_title.prefix .. "_update_server_list",
						interval = 250,
						disposable = false,
						broadcastToRoot = true
					}
				},
				{
					type = "UIBindButton",
					id = browser.id( "bind_id" ),
					handlers = {
						button_secondary = MBh.LeaveMenu(),
						button_alt1 = browser.refresh,
						button_alt2 = browser.toggle_favorite,
						button_shoulderl = function ( element, event )
							browser.switch_tab( element, -1 )
						end,
						button_shoulderr = function ( element, event )
							browser.switch_tab( element, 1 )
						end
					}
				}
			}
		}
	end

	LUI.MenuBuilder.registerDef( codx_title.prefix .. "_server_list", codx_guard( "server browser layout", server_browser_def ) )

	browser.open = codx_guard( "server browser button", function ( element, event )
		if browser.forget_maps then
			browser.forget_maps()
		end
		browser.tab = 1
		browser.focused = nil
		LUI.FlowManager.RequestAddMenu( element, codx_title.prefix .. "_server_list", true, event and event.controller or Engine.GetFirstActiveController() )
	end )
end
