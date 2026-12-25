do
	local pco = codx_options

	function pco.auto_choices( real )
		if pco.is_bool( real ) then
			return {
				{ text = "@LUA_MENU_DISABLED", value = "0" },
				{ text = "@LUA_MENU_ENABLED", value = "1" }
			}
		end
		return pco.enum_choices( real )
	end

	function pco.choice_index( real, choices )
		local current = codx_dvar( real )
		for index = 1, #choices, 1 do
			if pco.same( choices[index].value, current ) then
				return index
			end
		end
		return 1
	end

	function pco.choice_text( text )
		if type( text ) == "string" and string.sub( text, 1, 1 ) == "@" then
			local ok, localized = pcall( Engine.Localize, text )
			if ok and localized then
				return localized
			end
		end
		return text
	end

	function pco.select_row( menu, label, desc, real, choices )
		if pco.kind( real ) == nil then
			return nil
		end
		choices = choices or pco.auto_choices( real )
		if #choices < 2 then
			return nil
		end
		local function step( delta )
			local index = pco.choice_index( real, choices ) + delta
			if index < 1 then
				index = #choices
			elseif index > #choices then
				index = 1
			end
			pco.set( real, choices[index].value )
			pco.mark_saved( { real } )
		end
		return LUI.Options.AddButtonOptionVariant( menu, GenericButtonSettings.Variants.Select, label, desc, function ()
			return pco.choice_text( choices[pco.choice_index( real, choices )].text )
		end, function ()
			step( -1 )
		end, function ()
			step( 1 )
		end )
	end

	function pco.toggle_row( menu, label, desc, real, on, off )
		return pco.select_row( menu, label, desc, real, {
			{ text = "@LUA_MENU_DISABLED", value = off },
			{ text = "@LUA_MENU_ENABLED", value = on }
		} )
	end

	function pco.red_dot()
		local value = tonumber( codx_dvar( "r_redDotBrightnessScale" ) ) or 1
		return math.min( pco.RED_DOT_MAX, math.max( pco.RED_DOT_MIN, value ) )
	end

	function pco.set_red_dot( value )
		value = math.min( pco.RED_DOT_MAX, math.max( pco.RED_DOT_MIN, value ) )
		pco.set( "r_redDotBrightnessScale", string.format( "%.1f", value ) )
		pco.mark_saved( { "r_redDotBrightnessScale" } )
	end

	function pco.add_rows( create, menu )
		local refresh = LUI.Options.RefreshVideoSetting
		pcall( create, menu, "ui_com_maxfps", "@CODX_MAX_FPS", "", pco.maxfps_choices(), nil, nil, refresh )
	end

	function pco.add_display_rows( menu )
		local options = LUI.Options
		pcall( options.AddButtonOptionVariant, menu, GenericButtonSettings.Variants.Slider, "@LUA_MENU_RED_DOT_BRIGHTNESS", "@LUA_MENU_RED_DOT_BRIGHTNESS_DESC", function ()
			return ( pco.red_dot() - pco.RED_DOT_MIN ) / ( pco.RED_DOT_MAX - pco.RED_DOT_MIN )
		end, function ()
			pco.set_red_dot( pco.red_dot() - pco.RED_DOT_STEP )
		end, function ()
			pco.set_red_dot( pco.red_dot() + pco.RED_DOT_STEP )
		end )
		local advanced = package.loaded["LUI.AdvancedVideo"]
		local divider = type( advanced ) == "table" and rawget( advanced, "CreateDivider" )
		if type( divider ) == "function" then
			pcall( divider, menu, "@LUA_MENU_TELEMETRY", 8 )
		end
		pcall( pco.toggle_row, menu, "@LUA_MENU_LATENCY", "@LUA_MENU_LATENCY_DESC", "cg_infobar_ping", "1", "0" )
		pcall( pco.toggle_row, menu, "@LUA_MENU_FPS", "@LUA_MENU_FPS_DESC", "cg_drawFPS", "On", "Off" )
		if menu.list and type( options.InitScrollingList ) == "function" then
			pcall( options.InitScrollingList, menu.list, nil )
		end
	end

	function pco.add_extra_rows( menu )
		for index = 1, #pco.extra_rows, 1 do
			local row = pco.extra_rows[index]
			pcall( pco.select_row, menu, row.label, row.desc, row.real, row.choices )
		end
	end

	function pco.add_video_rows( menu )
		local choices = {}
		for value = pco.FOV_MIN, pco.FOV_MAX, 1 do
			local text = tostring( value )
			choices[#choices + 1] = { text = pco.mark( text ), value = tostring( value ) }
		end
		pcall( pco.select_row, menu, "@PLATFORM_FOV", "@PLATFORM_FOV_OPTION_SUB", "cg_fov", choices )
	end
end
