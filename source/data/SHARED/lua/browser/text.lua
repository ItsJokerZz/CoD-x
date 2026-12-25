do
	local browser = codx_browser

	function browser.clip( text, limit )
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

	local function text_width( text, font, height )
		local _, _, width = GetTextDimensions( text, font, height )
		return width or 0
	end

	function browser.fit( text, width, font, height )
		if not text then
			return ""
		end
		if text_width( text, font, height ) <= width then
			return text
		end
		local low = 0
		local high = string.len( text )
		while low < high do
			local middle = math.floor( (low + high + 1) / 2 )
			if text_width( browser.clip( text, middle ), font, height ) <= width then
				low = middle
			else
				high = middle - 1
			end
		end
		return browser.clip( text, low )
	end

	local marquee = {
		tick = 140,
		pause = 10,
		room = 4000
	}

	function marquee.tokens( text )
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

	function marquee.build( tokens, first, count )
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

	function marquee.window( state, first )
		local tokens = state.tokens
		local low = 0
		local high = #tokens - first + 1
		while low < high do
			local middle = math.floor( (low + high + 1) / 2 )
			if text_width( marquee.build( tokens, first, middle ), state.font, state.height ) <= state.width then
				low = middle
			else
				high = middle - 1
			end
		end
		return marquee.build( tokens, first, low ), first + low - 1 >= #tokens
	end

	function marquee.step( element, event )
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
			state.hold = marquee.pause
		else
			state.first = state.first + 1
		end
		local text, ended = marquee.window( state, state.first )
		element:setText( text )
		if ended then
			state.ended = true
			state.hold = marquee.pause
		end
	end

	function browser.scroll_stop( element, text )
		element.codx_marquee = nil
		if element.codx_marquee_timer then
			element.codx_marquee_timer:close()
			element.codx_marquee_timer = nil
		end
		element:setText( text or "" )
	end

	function browser.scroll_start( element, text, width, font, height )
		browser.scroll_stop( element, nil )
		if type( GetTextDimensions ) ~= "function" or not text or text == "" then
			element:setText( text or "" )
			return
		end
		if text_width( text, font, height ) <= width then
			element:setText( text )
			return
		end
		local state = {
			tokens = marquee.tokens( text ),
			width = width,
			font = font,
			height = height,
			first = 1,
			hold = marquee.pause,
			ended = false
		}
		element.codx_marquee = state
		element:setText( ( marquee.window( state, 1 ) ) )
		element:registerEventHandler( "codx_marquee_tick", marquee.step )
		local timer = LUI.UITimer.new( marquee.tick, "codx_marquee_tick" )
		timer.id = "codx_marquee_timer"
		element.codx_marquee_timer = timer
		element:addElement( timer )
	end

	function browser.scroll_box( id, box_state, text_def )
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

	function browser.scroll_text( id, text, height, font, color )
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
					right = marquee.room,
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
end
