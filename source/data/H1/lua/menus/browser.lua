do
	local browser = codx_browser

	local function register_notice( name, key )
		LUI.MenuBuilder.registerDef( name, function ()
			return {
				type = "generic_confirmation_popup",
				id = name .. "_id",
				properties = {
					popup_title = Engine.Localize( "@MENU_NOTICE" ),
					message_text = codx_text( key ),
					button_text = Engine.Localize( "@MENU_OK" )
				}
			}
		end )
	end

	register_notice( "codx_pc_mod_popmenu", "CODX_PC_MODS_UNSUPPORTED" )
	register_notice( "codx_missing_map_popmenu", "PLATFORM_MISSINGMAP" )
	register_notice( "codx_hmw_popmenu", "CODX_HMW_UNSUPPORTED" )

	local function mod_text( row )
		local mod = string.gsub( tostring( row.mod or "" ), "^[Mm][Oo][Dd][Ss][/\\]", "" )
		return mod
	end

	function browser.detail_badge( right, top )
		local width = 78
		local height = 18
		return {
			type = "UIElement",
			id = browser.id( "detail_hmw" ),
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
				[browser.id( "focus" )] = function ( element, event )
					element:animateToState( event.row and event.row.hmw and "shown" or "default" )
				end,
				[browser.id( "tab" )] = function ( element, event )
					element:animateToState( "default" )
				end
			},
			children = {
				browser.box( "detail_hmw_box", 0, 0, width, height, Colors.black, 0.7 ),
				browser.label( "detail_hmw_text", codx_text( "CODX_HMW_SERVER_CAPS" ), 0, 2, width, 14, nil, browser.look.accent, nil, LUI.Alignment.Center )
			}
		}
	end

	function browser.detail_mod( children, left, top, right )
		children[#children + 1] = browser.label( "detail_mod_label", "", left, top, left + 150, 16, nil, Colors.white, function ( row )
			return mod_text( row ) ~= "" and codx_text( "CODX_MOD" ) or ""
		end )
		children[#children + 1] = browser.label( "detail_mod", "", left + 150, top, right, 16, nil, browser.look.accent, function ( row )
			return browser.clip( mod_text( row ), 28 )
		end )
	end
end
