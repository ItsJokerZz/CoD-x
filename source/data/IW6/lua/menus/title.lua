local codx_title = {
	prefix = "iw6"
}

do
	local function look()
		local coop = Engine.IsAliensMode()
		local accent = coop and { r = 0.72, g = 0.24, b = 0.14 } or { r = 0.31, g = 0.42, b = 0.5 }
		local top = math.max( accent.r, accent.g, accent.b, 0.01 )
		local light = { r = accent.r * 0.9 / top, g = accent.g * 0.9 / top, b = accent.b * 0.9 / top, glow = 0.25 }
		return {
			columns = coop and { 0, 30, 315, 480, 625, 730, 780 } or { 0, 30, 315, 445, 625, 730, 780 },
			accent = accent,
			line = accent,
			over = { r = accent.r, g = accent.g, b = accent.b, a = 0.35 },
			outline = light,
			row_text = light
		}
	end

	codx_title.browser = {
		text_scale = 1.25,
		bottom = 640,
		coop_gametype = "aliens",
		no_coop_servers = "CODX_NO_EXTINCTION",
		empty_image = "loadscreen_mp_bonusmaps",
		look = look,
		coop = function ()
			return Engine.IsAliensMode()
		end,
		body_font = function ()
			return CoD.TextSettings.NormalFont.Font
		end,
		title_font = function ()
			return CoD.TextSettings.BoldFont.Font
		end,
		label_color = function ()
			return Colors.cac_label_text
		end,
		lock_icon = function ()
			return "icon_lock_mini"
		end,
		keyboard_prompts = function ()
			return codx_dvar( "codx_kbm_active" ) == "1"
		end,
		list = function ()
			return {
				type = "UIScrollingVerticalList",
				properties = {
					use_scrollbar = false
				}
			}
		end,
		helper_bar = function ( browser )
			return {
				properties = {
					left_inset = browser.list_left,
					right_inset = -40,
					top_margin = 0,
					height = 42,
					spacing = 16,
					background_alpha = 0
				},
				states = {
					default = {
						topAnchor = false,
						bottomAnchor = true,
						leftAnchor = true,
						rightAnchor = true,
						left = 0,
						right = 0,
						top = -50,
						bottom = -8
					}
				}
			}
		end
	}
end
