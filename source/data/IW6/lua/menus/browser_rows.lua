local sl_list_left = 40
local sl_list_right = 820
local sl_detail_left = 850
local sl_detail_right = 1240
local sl_top = 150
local sl_bottom = 640
local sl_column = { 0, 30, 315, 445, 625, 730, 780 }
local sl_map_chars = 16
local sl_text_height = 14
local sl_row_height = 26
local sl_max_rows = 64
local sl_accent = { r = 0.31, g = 0.42, b = 0.5 }

local function sl_set_accent()
	local columns = { 0, 30, 315, 445, 625, 730, 780 }
	sl_map_chars = 16
	if Engine.IsAliensMode() then
		columns = { 0, 30, 315, 480, 625, 730, 780 }
		sl_map_chars = 20
	end
	for index = 1, #columns, 1 do
		sl_column[index] = columns[index]
	end
	if Engine.IsAliensMode() then
		sl_accent.r = 0.72
		sl_accent.g = 0.24
		sl_accent.b = 0.14
	else
		sl_accent.r = 0.31
		sl_accent.g = 0.42
		sl_accent.b = 0.5
	end
end
local sl_bonus_image = "loadscreen_mp_bonusmaps"
local function codx_text( key, ... )
	local text = Engine.Localize( "@" .. key )
	if type( text ) ~= "string" or text == "" or text == key or text == "@" .. key then
		text = key
	end
	text = string.gsub( text, "\\n", "\n" )
	local values = { ... }
	for index = 1, #values, 1 do
		local value = tostring( values[index] )
		text = string.gsub( text, "&&" .. index, function ()
			return value
		end )
	end
	return text
end

local sl_tabs = { "CODX_TAB_SERVERS", "CODX_TAB_LAN", "CODX_TAB_FAVORITES", "CODX_TAB_RECENT" }
local sl_tab = 1

local function split_record( text )
	local fields = {}
	local start = 1
	while start <= string.len( text ) + 1 do
		local bar = string.find( text, "|", start, true )
		if not bar then
			fields[#fields + 1] = string.sub( text, start )
			return fields
		end
		fields[#fields + 1] = string.sub( text, start, bar - 1 )
		start = bar + 1
	end
	return fields
end

local function map_key( map )
	if not map or map == "" then
		return nil
	end
	local key = Engine.TableLookup( "mp/mapNames.csv", 0, map, 1 )
	if not key or key == "" then
		return nil
	end
	return key
end

local function map_display_name( map, longname )
	if longname and longname ~= "" then
		if string.sub( longname, 1, 1 ) == "@" then
			return Engine.Localize( longname )
		end
		return Engine.Localize( "@" .. longname )
	end
	if not map or map == "" then
		return "?"
	end
	local key = map_key( map )
	if not key then
		return map
	end
	return Engine.Localize( "@" .. key )
end

local function map_image( map, image )
	if image and image ~= "" then
		return image
	end
	if map_key( map ) then
		return "loadscreen_" .. map
	end
	return sl_bonus_image
end

local function gametype_display_name( gametype )
	if not gametype or gametype == "" then
		return "?"
	end
	local key = Engine.TableLookup( GameTypesTable.File, GameTypesTable.Cols.Ref, gametype, GameTypesTable.Cols.Name )
	if not key or key == "" then
		return gametype
	end
	return Engine.Localize( "@" .. key )
end

local function address_order( dvar )
	local order = {}
	local position = 0
	local text = Engine.GetDvarString( dvar ) or ""
	local start = 1
	while true do
		local first, last = string.find( text, "%S+", start )
		if not first then
			return order
		end
		position = position + 1
		order[string.sub( text, first, last )] = position
		start = last + 1
	end
end

local function is_favorite( address )
	return address_order( "iw6_sl_fav" )[address] ~= nil
end

local function server_rows()
	local rows = {}
	local count = math.min( sl_max_rows, tonumber( Engine.GetDvarString( "iw6_sl_count" ) ) or 0 )
	local aliens = Engine.IsAliensMode()
	for index = 0, count - 1, 1 do
		local record = Engine.GetDvarString( string.format( "iw6_sl_%02d", index ) )
		if record and record ~= "" then
			local fields = split_record( record )
			if 8 <= #fields and (fields[3] == "aliens") == aliens then
				rows[#rows + 1] = {
					idx = index,
					host = fields[1],
					map = fields[2],
					gametype = fields[3],
					clients = fields[4],
					maxClients = fields[5],
					bots = fields[6],
					address = fields[7],
					ping = tonumber( fields[8] ) or -1,
					description = fields[9] or "",
					mod = fields[10] or "",
					hardcore = fields[11] == "1",
					locked = fields[12] == "1",
					lan = fields[13] == "1",
					longname = fields[14] or "",
					image = fields[15] or ""
				}
			end
		end
	end
	local kept = {}
	if sl_tab == 1 or sl_tab == 2 then
		for number = 1, #rows, 1 do
			if rows[number].lan == (sl_tab == 2) then
				kept[#kept + 1] = rows[number]
			end
		end
		return kept
	end
	local order = address_order( sl_tab == 3 and "iw6_sl_fav" or "iw6_sl_recent" )
	for number = 1, #rows, 1 do
		local position = order[rows[number].address]
		if position then
			rows[number].order = position
			kept[#kept + 1] = rows[number]
		end
	end
	table.sort( kept, function ( a, b )
		return a.order < b.order
	end )
	return kept
end

local function clip_text( text, limit )
	if not text then
		return ""
	end
	local length = string.len( text )
	local position = 1
	local shown = 0
	while position <= length do
		if string.sub( text, position, position ) == "^" and position < length then
			position = position + 2
		else
			shown = shown + 1
			if limit < shown then
				return string.sub( text, 1, position - 1 ) .. "..."
			end
			position = position + 1
		end
	end
	return text
end

local function fit_text( text, width, font, height )
	if not text then
		return ""
	end
	local _, _, full = GetTextDimensions( text, font, height )
	if (full or 0) <= width then
		return text
	end
	local low = 0
	local high = string.len( text )
	while low < high do
		local middle = math.floor( (low + high + 1) / 2 )
		local _, _, size = GetTextDimensions( clip_text( text, middle ), font, height )
		if (size or 0) <= width then
			low = middle
		else
			high = middle - 1
		end
	end
	return clip_text( text, low )
end

local function players_text( row )
	local text = row.clients .. " / " .. row.maxClients
	if row.bots ~= "0" then
		text = text .. " [" .. row.bots .. "]"
	end
	return text
end

local function mode_text( row )
	local text = gametype_display_name( row.gametype )
	if row.hardcore then
		text = codx_text( "CODX_HARDCORE_SHORT" ) .. " " .. text
	end
	return text
end

local function row_background( color, alpha )
	return {
		type = "UIImage",
		id = "iw6_sl_bg",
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
				red = sl_accent.r,
				green = sl_accent.g,
				blue = sl_accent.b,
				alpha = 0.35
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
	local top = math.max( sl_accent.r, sl_accent.g, sl_accent.b, 0.01 )
	local light = {
		r = sl_accent.r * 0.9 / top,
		g = sl_accent.g * 0.9 / top,
		b = sl_accent.b * 0.9 / top
	}
	return {
		type = "UIElement",
		id = "iw6_sl_outline",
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
			outline_frame( "iw6_sl_outline_glow", 2, 2, light, 0.25 ),
			outline_frame( "iw6_sl_outline_line", 0, 2, light, 1 )
		}
	}
end

local function column_text( id, text, left, right, height, font )
	return {
		type = "UIText",
		id = id,
		properties = {
			text = text
		},
		states = {
			default = {
				font = font or CoD.TextSettings.NormalFont.Font,
				alignment = LUI.Alignment.Left,
				leftAnchor = true,
				rightAnchor = false,
				topAnchor = false,
				bottomAnchor = false,
				left = left + 6,
				right = right,
				top = -(height or sl_text_height) / 2,
				bottom = (height or sl_text_height) / 2,
				red = Colors.cac_label_text.r,
				green = Colors.cac_label_text.g,
				blue = Colors.cac_label_text.b,
				alpha = 1
			},
			over = {
				red = 1,
				green = 1,
				blue = 1,
				alpha = 1
			}
		},
		handlers = {
			button_over = MBh.AnimateToState( "over" ),
			button_up = MBh.AnimateToState( "default" )
		}
	}
end

local function lock_icon( shown )
	return {
		type = "UIImage",
		id = "iw6_sl_lock",
		states = {
			default = {
				topAnchor = false,
				bottomAnchor = false,
				leftAnchor = true,
				rightAnchor = false,
				left = sl_column[1] + 8,
				width = 14,
				top = -7,
				height = 14,
				material = RegisterMaterial( "icon_lock_mini" ),
				alpha = shown and 1 or 0
			}
		}
	}
end

local sl_marquee = {
	tick = 140,
	pause = 10,
	room = 4000
}

function sl_marquee.tokens( text )
	local tokens = {}
	local color = ""
	local length = string.len( text )
	local position = 1
	while position <= length do
		local char = string.sub( text, position, position )
		if char == "^" and position < length then
			color = string.sub( text, position, position + 1 )
			position = position + 2
		else
			tokens[#tokens + 1] = {
				char = char,
				color = color
			}
			position = position + 1
		end
	end
	return tokens
end

function sl_marquee.build( tokens, first, count )
	local parts = {}
	local color = ""
	for index = first, first + count - 1, 1 do
		local token = tokens[index]
		if token.color ~= color then
			parts[#parts + 1] = token.color == "" and "^7" or token.color
			color = token.color
		end
		parts[#parts + 1] = token.char
	end
	return table.concat( parts )
end

function sl_marquee.window( state, first )
	local tokens = state.tokens
	local low = 0
	local high = #tokens - first + 1
	while low < high do
		local middle = math.floor( (low + high + 1) / 2 )
		local _, _, size = GetTextDimensions( sl_marquee.build( tokens, first, middle ), state.font, state.height )
		if (size or 0) <= state.width then
			low = middle
		else
			high = middle - 1
		end
	end
	return sl_marquee.build( tokens, first, low ), first + low - 1 >= #tokens
end

function sl_marquee.step( element, event )
	local state = element.codx_marquee
	if not state then
		return
	end
	if state.hold > 0 then
		state.hold = state.hold - 1
		return
	end
	if state.ended then
		state.first = 1
		state.ended = false
		state.hold = sl_marquee.pause
	else
		state.first = state.first + 1
	end
	local text, ended = sl_marquee.window( state, state.first )
	element:setText( text )
	if ended then
		state.ended = true
		state.hold = sl_marquee.pause
	end
end

local function scroll_stop( element, text )
	element.codx_marquee = nil
	if element.codx_marquee_timer then
		element.codx_marquee_timer:close()
		element.codx_marquee_timer = nil
	end
	element:setText( text or "" )
end

local function scroll_start( element, text, width, font, height )
	scroll_stop( element, nil )
	if type( GetTextDimensions ) ~= "function" or not text or text == "" then
		element:setText( text or "" )
		return
	end
	local _, _, text_width = GetTextDimensions( text, font, height )
	if (text_width or 0) <= width then
		element:setText( text )
		return
	end
	local state = {
		tokens = sl_marquee.tokens( text ),
		width = width,
		font = font,
		height = height,
		first = 1,
		hold = sl_marquee.pause,
		ended = false
	}
	element.codx_marquee = state
	element:setText( ( sl_marquee.window( state, 1 ) ) )
	element:registerEventHandler( "codx_marquee_tick", sl_marquee.step )
	local timer = LUI.UITimer.new( sl_marquee.tick, "codx_marquee_tick" )
	timer.id = "codx_marquee_timer"
	element.codx_marquee_timer = timer
	element:addElement( timer )
end

local function scroll_handlers( handlers )
	return handlers
end

local function scroll_box( id, box_state, text_def )
	return {
		type = "UIElement",
		id = id,
		states = {
			default = box_state
		},
		children = {
			text_def
		}
	}
end

local function scroll_text( id, text, height, font, color )
	return {
		type = "UIText",
		id = id,
		properties = {
			text = text
		},
		states = {
			default = {
				font = font,
				alignment = LUI.Alignment.Left,
				leftAnchor = true,
				rightAnchor = false,
				topAnchor = false,
				bottomAnchor = false,
				left = 0,
				right = sl_marquee.room,
				top = -height / 2,
				bottom = height / 2,
				red = color.r,
				green = color.g,
				blue = color.b,
				alpha = 1
			}
		}
	}
end

local function host_cell( row )
	local font = CoD.TextSettings.NormalFont.Font
	local width = sl_column[3] - sl_column[2] - 36
	local short = fit_text( row.host, width, font, sl_text_height )
	local text = scroll_text( "iw6_sl_cell_1", short, sl_text_height, font, Colors.cac_label_text )
	text.states.over = {
		red = 1,
		green = 1,
		blue = 1,
		alpha = 1
	}
	text.handlers = scroll_handlers( {
		iw6_sl_focus = function ( element, event )
			if event.row == row then
				if not element.codx_focused then
					element.codx_focused = true
					element:animateToState( "over" )
					scroll_start( element, row.host, width, font, sl_text_height )
				end
			elseif element.codx_focused then
				element.codx_focused = nil
				element:animateToState( "default" )
				scroll_stop( element, short )
			end
		end
	} )
	return scroll_box( "iw6_sl_cell_1_box", {
		leftAnchor = true,
		rightAnchor = false,
		topAnchor = false,
		bottomAnchor = false,
		left = sl_column[2] + 6,
		right = sl_column[3],
		top = -sl_text_height,
		bottom = sl_text_height
	}, text )
end

local function header_def()
	return {
		type = "UIElement",
		id = "iw6_sl_header_row_id",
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
			column_text( "iw6_sl_header_1", codx_text( "CODX_SERVER_NAME" ), sl_column[2], sl_column[3] ),
			column_text( "iw6_sl_header_2", codx_text( "CODX_MAP" ), sl_column[3], sl_column[4] ),
			column_text( "iw6_sl_header_3", codx_text( "CODX_GAME_MODE" ), sl_column[4], sl_column[5] ),
			column_text( "iw6_sl_header_4", codx_text( "CODX_PLAYERS" ), sl_column[5], sl_column[6] ),
			column_text( "iw6_sl_header_5", codx_text( "CODX_PING" ), sl_column[6], sl_column[7] ),
			{
				type = "UIImage",
				id = "iw6_sl_header_line",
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
						red = sl_accent.r,
						green = sl_accent.g,
						blue = sl_accent.b,
						material = RegisterMaterial( "white" ),
						alpha = 1
					}
				}
			}
		}
	}
end

local function row_def( row, number, total )
	local shade = number % 2 == 1 and 0.06 or 0.02
	return {
		type = "UIButton",
		id = "iw6_sl_row_" .. number,
		properties = {
			button_height = sl_row_height
		},
		states = {
			default = {
				topAnchor = true,
				bottomAnchor = false,
				leftAnchor = true,
				rightAnchor = true,
				top = 0,
				bottom = sl_row_height,
				left = 0,
				right = 0
			}
		},
		handlers = {
			button_action = MBh.EmitEventToRoot( {
				name = "iw6_select_server",
				idx = row.idx
			} )
		},
		children = {
			row_background( Colors.white, shade ),
			row_outline(),
			lock_icon( row.locked ),
			host_cell( row ),
			column_text( "iw6_sl_cell_2", clip_text( map_display_name( row.map, row.longname ), sl_map_chars ), sl_column[3], sl_column[4] ),
			column_text( "iw6_sl_cell_3", clip_text( mode_text( row ), 22 ), sl_column[4], sl_column[5] ),
			column_text( "iw6_sl_cell_4", players_text( row ), sl_column[5], sl_column[6] ),
			column_text( "iw6_sl_cell_5", row.ping >= 0 and tostring( row.ping ) or "--", sl_column[6], sl_column[7] ),
			{
				type = "UIElement",
				id = "iw6_sl_focus_" .. number,
				handlers = {
					button_over = MBh.EmitEventToRoot( {
						name = "iw6_sl_focus",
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
	local state = Engine.GetDvarString( "iw6_sl_state" )
	if sl_tab == 3 then
		return codx_text( "CODX_NO_FAVORITES" )
	end
	if sl_tab == 4 then
		return codx_text( "CODX_NO_RECENT" )
	end
	if sl_tab == 2 and state ~= "searching" then
		return codx_text( "CODX_NO_LAN" )
	end
	if state == "searching" then
		return codx_text( "CODX_SEARCHING" )
	end
	if state == "ready" then
		if Engine.IsAliensMode() then
			return codx_text( "CODX_NO_EXTINCTION" )
		end
		return codx_text( "CODX_NO_MULTIPLAYER" )
	end
	return codx_text( "CODX_WAITING" )
end

local function list_feeder( event )
	local rows = server_rows()
	local items = {}
	if #rows == 0 then
		items[1] = {
			type = "UIElement",
			id = "iw6_sl_empty_id",
			states = {
				default = {
					topAnchor = true,
					bottomAnchor = false,
					leftAnchor = true,
					rightAnchor = true,
					top = 0,
					bottom = sl_row_height,
					left = 0,
					right = 0
				}
			},
			children = {
				column_text( "iw6_sl_empty_text", empty_text(), sl_column[2], sl_column[7] )
			}
		}
		return items
	end
	for number = 1, #rows, 1 do
		items[#items + 1] = row_def( rows[number], number, #rows )
	end
	return items
end
