do
	local browser = codx_browser
	local image_height = math.floor( (browser.detail_right - browser.detail_left) * 9 / 16 )

	function browser.box( name, left, top, right, bottom, color, alpha )
		return {
			type = "UIImage",
			id = browser.id( name ),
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

	function browser.label( name, text, left, top, right, height, font, color, on_focus, alignment )
		local def = {
			type = "UIText",
			id = browser.id( name ),
			properties = {
				text = text
			},
			states = {
				default = {
					font = font or codx_title.browser.body_font(),
					alignment = alignment or LUI.Alignment.Left,
					topAnchor = true,
					bottomAnchor = false,
					leftAnchor = true,
					rightAnchor = false,
					left = left,
					top = top,
					width = right - left,
					height = height,
					red = color.r,
					green = color.g,
					blue = color.b,
					alpha = 1
				}
			}
		}
		if on_focus then
			def.handlers = {
				[browser.id( "focus" )] = function ( element, event )
					element:setText( on_focus( event.row, event ) )
				end
			}
		end
		return def
	end

	local function detail_name( left, right )
		local font = codx_title.browser.title_font()
		local width = right - left - 4
		local height = browser.size( 20 )
		local text = browser.scroll_text( browser.id( "detail_name" ), "", height, font, Colors.white )
		text.handlers = {
			[browser.id( "focus" )] = function ( element, event )
				if element.codx_shown ~= event.row.host then
					element.codx_shown = event.row.host
					browser.scroll_start( element, event.row.host, width, font, height )
				end
			end,
			[browser.id( "tab" )] = function ( element, event )
				element.codx_shown = nil
				browser.scroll_stop( element, "" )
			end
		}
		return browser.scroll_box( browser.id( "detail_name_box" ), {
			topAnchor = true,
			bottomAnchor = false,
			leftAnchor = true,
			rightAnchor = false,
			left = left,
			right = right,
			top = browser.top + 2,
			bottom = browser.top + 22
		}, text )
	end

	local function detail_image( left, top, right )
		return {
			type = "UIImage",
			id = browser.id( "detail_image" ),
			states = {
				default = {
					topAnchor = true,
					bottomAnchor = false,
					leftAnchor = true,
					rightAnchor = false,
					left = left,
					top = top,
					width = right - left,
					height = image_height,
					material = RegisterMaterial( codx_title.browser.empty_image ),
					alpha = 0
				},
				shown = {
					alpha = 1
				}
			},
			handlers = {
				[browser.id( "focus" )] = function ( element, event )
					local image = browser.map_image( event.row.map, event.row.image )
					if image then
						element:setImage( RegisterMaterial( image ) )
						element:animateToState( "shown" )
					else
						element:animateToState( "default" )
					end
				end
			}
		}
	end

	local function detail_favorite( left, top, right )
		local def = browser.label( "detail_favorite", "", left + 10, top, right - 10, browser.size( 14 ), codx_title.browser.title_font(), browser.look.accent, nil, LUI.Alignment.Right )
		def.handlers = {
			[browser.id( "focus" )] = function ( element, event )
				browser.focused = event.row
				local favorite = browser.is_favorite( event.row.address )
				element:setText( favorite and codx_text( "CODX_FAVORITE_CAPS" ) or "" )
				browser.favorite_helper( element, favorite )
			end,
			[browser.id( "fav_state" )] = function ( element, event )
				element:setText( event.favorite and codx_text( "CODX_FAVORITE_CAPS" ) or "" )
				browser.favorite_helper( element, event.favorite )
			end,
			[browser.id( "tab" )] = function ( element, event )
				element:setText( "" )
			end
		}
		return def
	end

	function browser.details()
		local left = browser.detail_left
		local right = browser.detail_right
		local accent = browser.look.accent
		local image_top = browser.top + 30
		local image_bottom = image_top + image_height
		local lock_top = image_bottom + 14
		local children = {
			detail_name( left, right ),
			browser.box( "detail_frame", left - 2, image_top - 2, right + 2, image_bottom + 2, Colors.black, 0.8 ),
			detail_image( left, image_top, right )
		}
		if browser.detail_badge then
			children[#children + 1] = browser.detail_badge( right, image_top )
		end
		children[#children + 1] = browser.box( "detail_strip", left, image_bottom - browser.size( 46 ), right, image_bottom, Colors.black, 0.7 )
		children[#children + 1] = browser.label( "detail_map", "", left + 10, image_bottom - browser.size( 42 ), right - 10, browser.size( 20 ), codx_title.browser.title_font(), Colors.white, function ( row )
			return browser.fit( browser.map_name( row.map, row.longname ), right - left - 120, codx_title.browser.title_font(), browser.size( 20 ) )
		end )
		children[#children + 1] = browser.label( "detail_mode", "", left + 10, image_bottom - browser.size( 20 ), right - 10, browser.size( 14 ), nil, accent, function ( row )
			return browser.mode_text( row )
		end )
		children[#children + 1] = browser.label( "detail_address", "", left + 10, image_bottom - browser.size( 20 ), right - 10, browser.size( 14 ), nil, Colors.white, function ( row )
			return row.address
		end, LUI.Alignment.Right )
		if browser.detail_mod then
			browser.detail_mod( children, left, lock_top, right )
			lock_top = lock_top + 30
		end
		children[#children + 1] = browser.label( "detail_lock", "", left, lock_top, right, browser.size( 16 ), nil, accent, function ( row )
			if row.locked then
				return codx_text( "CODX_PASSWORD_PROTECTED" )
			end
			return ""
		end )
		children[#children + 1] = detail_favorite( left, image_bottom - browser.size( 40 ), right )
		return {
			type = "UIElement",
			id = browser.id( "detail_id" ),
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
end
