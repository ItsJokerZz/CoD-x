local codx_title = {
	prefix = "s1"
}

do
	local function zombies()
		return Engine.IsZombiesMode() and true or false
	end

	local function look()
		local columns = { 0, 30, 315, 445, 625, 730, 780 }
		if zombies() then
			local red = { r = 0.78, g = 0.09, b = 0.06, glow = 0.3 }
			return {
				columns = columns,
				accent = red,
				line = red,
				over = { r = red.r, g = red.g, b = red.b, a = 0.35 },
				outline = red,
				row_text = red,
				tab_text = Colors.white
			}
		end
		local yellow = { r = 0.96, g = 0.84, b = 0.45 }
		return {
			columns = columns,
			accent = yellow,
			line = { r = 0.96, g = 0.8, b = 0.36 },
			over = { r = 1, g = 1, b = 1, a = 0.12 },
			row_text = yellow,
			tab_text = Colors.black
		}
	end

	codx_title.browser = {
		text_scale = 1.25,
		bottom = 600,
		coop_gametype = "zombies",
		no_coop_servers = "CODX_NO_ZOMBIES",
		empty_image = "black",
		refresh_prompts = true,
		look = look,
		coop = zombies,
		body_font = function ()
			return CoD.TextSettings.BodyFont.Font
		end,
		title_font = function ()
			if zombies() and CoD.TextSettings.zmTitleFont then
				return CoD.TextSettings.zmTitleFont.Font
			end
			return CoD.TextSettings.TitleFontSmall.Font
		end,
		label_color = function ()
			return Colors.cac_label_text
		end,
		lock_icon = function ()
			return "icon_lock_mini"
		end
	}
end
