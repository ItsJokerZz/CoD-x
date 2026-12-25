local codx_title = {
	prefix = "h1"
}

do
	local gray = { r = 0.75, g = 0.75, b = 0.75 }

	local function look()
		local color = Colors.mw1_green or { r = 0.35, g = 0.76, b = 0.39 }
		local green = { r = color.r, g = color.g, b = color.b, glow = 0.3 }
		return {
			columns = { 0, 30, 315, 445, 625, 730, 780 },
			accent = green,
			line = green,
			over = { r = 1, g = 1, b = 1, a = 0.12 },
			outline = green,
			row_text = green,
			tab_text = Colors.black
		}
	end

	codx_title.browser = {
		bottom = 600,
		coop_gametype = "zombies",
		empty_image = "black",
		refresh_prompts = true,
		known_maps_only = true,
		look = look,
		coop = function ()
			return false
		end,
		body_font = function ()
			return CoD.TextSettings.BodyFont.Font
		end,
		title_font = function ()
			return CoD.TextSettings.TitleFontSmall.Font
		end,
		label_color = function ()
			return Colors.cac_label_text or (Colors.h1 and Colors.h1.light_grey) or (Colors.h1 and Colors.h1.medium_grey) or gray
		end,
		lock_icon = function ()
			return CoD.Material and CoD.Material.LockedIcon or "icon_lock_mini"
		end,
		refuse = function ( fields )
			if fields[16] == "other" then
				return "codx_hmw_popmenu"
			end
			if fields[10] and fields[10] ~= "" then
				return "codx_pc_mod_popmenu"
			end
			return nil
		end
	}
end
