do
	local browser = codx_browser

	local function mode_name( gametype )
		if not gametype or gametype == "" then
			return "?"
		end
		local key = Engine.TableLookup( GameTypesTable.File, GameTypesTable.Cols.Ref, gametype, GameTypesTable.Cols.Name )
		if not key or key == "" then
			return gametype
		end
		return Engine.Localize( "@" .. key )
	end

	function browser.mode_text( row )
		local text = mode_name( row.gametype )
		if row.hardcore then
			text = codx_text( "CODX_HARDCORE_SHORT" ) .. " " .. text
		end
		return text
	end

	local function players_text( row )
		local text = row.clients .. " / " .. row.maxClients
		if row.bots ~= "0" then
			text = text .. " [" .. row.bots .. "]"
		end
		return text
	end

	local function row_background( color, alpha )
		local over = browser.look.over
		return {
			type = "UIImage",
			id = browser.id( "bg" ),
			states = {
				default = {
					topAnchor = true,
					bottomAnchor = true,
					leftAnchor = true,
					rightAnchor = true,
					top = 0,
					bottom = 0,
					left = 1,
					right = -1,
					red = color.r,
					green = color.g,
					blue = color.b,
					material = RegisterMaterial( "white" ),
					alpha = alpha
				},
				over = {
					red = over.r,
					green = over.g,
					blue = over.b,
					alpha = over.a
				}
			},
			handlers = {
				button_over = MBh.AnimateToState( "over" ),
				button_up = MBh.AnimateToState( "default" )
			}
		}
	end

	local function outline_edge( id, state, color, alpha )
		state.material = RegisterMaterial( "white" )
		state.red = color.r
		state.green = color.g
		state.blue = color.b
		state.alpha = alpha
		return {
			type = "UIImage",
			id = id,
			states = {
				default = state
			}
		}
	end

	local function outline_frame( id, inset, size, color, alpha )
		return {
			type = "UIElement",
			id = id,
			states = {
				default = {
					topAnchor = true,
					bottomAnchor = true,
					leftAnchor = true,
					rightAnchor = true,
					top = -inset,
					bottom = inset,
					left = 1 - inset,
					right = inset - 1
				}
			},
			children = {
				outline_edge( id .. "_top", {
					topAnchor = true,
					bottomAnchor = false,
					leftAnchor = true,
					rightAnchor = true,
					top = 0,
					height = size,
					left = 0,
					right = 0
				}, color, alpha ),
				outline_edge( id .. "_bottom", {
					topAnchor = false,
					bottomAnchor = true,
					leftAnchor = true,
					rightAnchor = true,
					bottom = 0,
					height = size,
					left = 0,
					right = 0
				}, color, alpha ),
				outline_edge( id .. "_left", {
					topAnchor = true,
					bottomAnchor = true,
					leftAnchor = true,
					rightAnchor = false,
					top = size,
					bottom = -size,
					left = 0,
					width = size
				}, color, alpha ),
				outline_edge( id .. "_right", {
					topAnchor = true,
					bottomAnchor = true,
					leftAnchor = false,
					rightAnchor = true,
					top = size,
					bottom = -size,
					right = 0,
					width = size
				}, color, alpha )
			}
		}
	end

	local function row_outline()
		local outline = browser.look.outline
		if not outline then
			return {
				type = "generic_highlight",
				id = browser.id( "highlight" )
			}
		end
		return {
			type = "UIElement",
			id = browser.id( "outline" ),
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
					alpha = 0
				},
				over = {
					alpha = 1
				}
			},
			handlers = {
				button_over = MBh.AnimateToState( "over" ),
				button_up = MBh.AnimateToState( "default", 150 )
			},
			children = {
				outline_frame( browser.id( "outline_glow" ), 2, 2, outline, outline.glow ),
				outline_frame( browser.id( "outline_line" ), 0, 2, outline, 1 )
			}
		}
	end

	local function cell( name, text, first, last )
		local color = codx_title.browser.label_color()
		local over = browser.look.row_text
		local columns = browser.look.columns
		return {
			type = "UIText",
			id = browser.id( name ),
			properties = {
				text = text
			},
			states = {
				default = {
					font = codx_title.browser.body_font(),
					alignment = LUI.Alignment.Left,
					leftAnchor = true,
					rightAnchor = false,
					topAnchor = false,
					bottomAnchor = false,
					left = columns[first] + 6,
					right = columns[last],
					top = -browser.text_height / 2,
					bottom = browser.text_height / 2,
					red = color.r,
					green = color.g,
					blue = color.b,
					alpha = 1
				},
				over = {
					red = over.r,
					green = over.g,
					blue = over.b,
					alpha = 1
				}
			},
			handlers = {
				button_over = MBh.AnimateToState( "over" ),
				button_up = MBh.AnimateToState( "default" )
			}
		}
	end

	local function fitted( text, first, last )
		local columns = browser.look.columns
		return browser.fit( text, columns[last] - columns[first] - 18, codx_title.browser.body_font(), browser.text_height )
	end

	local function lock_icon( shown )
		return {
			type = "UIImage",
			id = browser.id( "lock" ),
			states = {
				default = {
					topAnchor = false,
					bottomAnchor = false,
					leftAnchor = true,
					rightAnchor = false,
					left = browser.look.columns[1] + 8,
					width = 14,
					top = -7,
					height = 14,
					material = RegisterMaterial( codx_title.browser.lock_icon() ),
					alpha = shown and 1 or 0
				}
			}
		}
	end

	local function host_cell( row )
		local columns = browser.look.columns
		local font = codx_title.browser.body_font()
		local width = columns[3] - columns[2] - 36
		local height = browser.text_height
		local short = browser.fit( row.host, width, font, height )
		local text = browser.scroll_text( browser.id( "cell_1" ), short, height, font, codx_title.browser.label_color() )
		text.states.over = {
			red = 1,
			green = 1,
			blue = 1,
			alpha = 1
		}
		text.handlers = {
			[browser.id( "focus" )] = function ( element, event )
				if event.row == row then
					if not element.codx_focused then
						element.codx_focused = true
						element:animateToState( "over" )
						browser.scroll_start( element, row.host, width, font, height )
					end
				elseif element.codx_focused then
					element.codx_focused = nil
					element:animateToState( "default" )
					browser.scroll_stop( element, short )
				end
			end
		}
		return browser.scroll_box( browser.id( "cell_1_box" ), {
			leftAnchor = true,
			rightAnchor = false,
			topAnchor = false,
			bottomAnchor = false,
			left = columns[2] + 6,
			right = columns[3],
			top = -height,
			bottom = height
		}, text )
	end

	function browser.header()
		local line = browser.look.line
		return {
			type = "UIElement",
			id = browser.id( "header_row_id" ),
			states = {
				default = {
					topAnchor = true,
					bottomAnchor = false,
					leftAnchor = true,
					rightAnchor = true,
					top = 0,
					left = 0,
					right = 0,
					height = 28
				}
			},
			children = {
				row_background( Colors.black, 0.6 ),
				lock_icon( true ),
				cell( "header_1", codx_text( "CODX_SERVER_NAME" ), 2, 3 ),
				cell( "header_2", codx_text( "MENU_MAP" ), 3, 4 ),
				cell( "header_3", codx_text( "MENU_GAME_TYPE1" ), 4, 5 ),
				cell( "header_4", codx_text( "CODX_PLAYERS" ), 5, 6 ),
				cell( "header_5", codx_text( "CODX_PING" ), 6, 7 ),
				{
					type = "UIImage",
					id = browser.id( "header_line" ),
					states = {
						default = {
							topAnchor = false,
							bottomAnchor = true,
							leftAnchor = true,
							rightAnchor = true,
							left = 0,
							right = 0,
							top = -3,
							bottom = 0,
							red = line.r,
							green = line.g,
							blue = line.b,
							material = RegisterMaterial( "white" ),
							alpha = 1
						}
					}
				}
			}
		}
	end

	local function row_def( row, number, total )
		return {
			type = "UIButton",
			id = browser.id( "row_" .. number ),
			properties = {
				button_height = browser.row_height
			},
			states = {
				default = {
					topAnchor = true,
					bottomAnchor = false,
					leftAnchor = true,
					rightAnchor = true,
					top = 0,
					bottom = browser.row_height,
					left = 0,
					right = 0
				}
			},
			handlers = {
				button_action = MBh.EmitEventToRoot( {
					name = codx_title.prefix .. "_select_server",
					idx = row.idx
				} )
			},
			children = {
				row_background( Colors.white, number % 2 == 1 and 0.06 or 0.02 ),
				row_outline(),
				lock_icon( row.locked ),
				host_cell( row ),
				cell( "cell_2", fitted( browser.map_name( row.map, row.longname ), 3, 4 ), 3, 4 ),
				cell( "cell_3", fitted( browser.mode_text( row ), 4, 5 ), 4, 5 ),
				cell( "cell_4", players_text( row ), 5, 6 ),
				cell( "cell_5", row.ping >= 0 and tostring( row.ping ) or "--", 6, 7 ),
				{
					type = "UIElement",
					id = browser.id( "focus_" .. number ),
					handlers = {
						button_over = MBh.EmitEventToRoot( {
							name = browser.id( "focus" ),
							row = row,
							number = number,
							total = total,
							dispatchChildren = true
						} )
					}
				}
			}
		}
	end

	local function empty_text()
		local state = browser.value( "state" )
		if browser.tab == 3 then
			return codx_text( "CODX_NO_FAVORITES" )
		end
		if browser.tab == 4 then
			return codx_text( "CODX_NO_RECENT" )
		end
		if browser.tab == 2 and state ~= "searching" then
			return codx_text( "CODX_NO_LAN" )
		end
		if state == "searching" then
			return codx_text( "CODX_SEARCHING" )
		end
		if state == "ready" then
			return codx_text( codx_title.browser.coop() and codx_title.browser.no_coop_servers or "CODX_NO_MULTIPLAYER" )
		end
		return codx_text( "CODX_WAITING" )
	end

	function browser.list_items( event )
		local rows = browser.rows()
		local items = {}
		if #rows == 0 then
			items[1] = {
				type = "UIElement",
				id = browser.id( "empty_id" ),
				states = {
					default = {
						topAnchor = true,
						bottomAnchor = false,
						leftAnchor = true,
						rightAnchor = true,
						top = 0,
						bottom = browser.row_height,
						left = 0,
						right = 0
					}
				},
				children = {
					cell( "empty_text", empty_text(), 2, 7 )
				}
			}
			return items
		end
		for number = 1, #rows, 1 do
			items[#items + 1] = row_def( rows[number], number, #rows )
		end
		return items
	end
end
