do
	local pco = {}

	pco.frontend_modules = {
		"LUI.GroupedOptionsBase",
		"LUI.PCOptions",
		"LUI.PCDisplay",
		"LUI.PCVideo",
		"LUI.AdvancedVideo",
		"LUI.PCAudio",
		"LUI.MovementControls",
		"LUI.ActionsControls",
		"LUI.LookControls",
		"LUI.ChatControls",
		"LUI.GamepadControls"
	}

	pco.redirects = {
		console_controls = "pc_controls"
	}

	pco.pairs = {
		{ ui = "ui_r_vsync", real = "r_vsync", on = "1", off = "0" },
		{ ui = "ui_com_maxfps", real = "com_maxfps" },
		{ ui = "ui_r_texFilterAnisoMin", real = "r_texFilterAnisoMin" },
		{ ui = "ui_sm_enable", real = "sm_enable", on = "true", off = "false" },
		{ ui = "ui_sm_cacheSunShadow", real = "sm_cacheSunShadow" },
		{ ui = "ui_sm_cacheSpotShadows", real = "sm_cacheSpotShadows" },
		{ ui = "ui_r_dof_limit", real = "r_dof_enable", on = "2", off = "0" },
		{ ui = "ui_r_ssaoLimit", real = "r_ssao" },
		{ ui = "ui_r_mdaoLimit", real = "r_mdao", on = "2", off = "0" },
		{ ui = "ui_r_depthPrepass", real = "r_depthPrepass" },
		{ ui = "ui_r_postAA", real = "r_postAA" },
		{ ui = "ui_fx_marks", real = "fx_marks", on = "true", off = "false" },
		{ ui = "ui_r_dlightForceLimit", real = "r_dlightLimit" }
	}

	pco.custom = {
		ui_r_picmip = { real = "r_texFilterMipBias", choices = {
			{ text = "@MENU_EXTRA", value = "0" },
			{ text = "@MENU_HIGH", value = "0.5" },
			{ text = "@MENU_NORMAL", value = "1" },
			{ text = "@MENU_LOW", value = "2" },
			{ text = "@MENU_VERY_LOW", value = "3" }
		} },
		ui_sm_tileResolution = { real = "sm_qualitySpotShadow", choices = {
			{ text = "@MENU_HIGH", value = "1" },
			{ text = "@MENU_LOW", value = "0" }
		} },
		ui_r_mbLimit = { real = "r_mbEnable" },
		ui_r_picmip_bump = { real = "r_normalMap" },
		ui_r_picmip_spec = { real = "r_specularMap" },
		ui_r_sssLimit = { real = "r_sssEnable" },
		ui_r_renderResolution = { real = "codx_render_scale", desc = "@CODX_RENDER_SCALE_DESC", build = "render_choices" }
	}

	pco.extra_rows = {
		{ real = "r_forceLod", label = "@CODX_MODEL_DETAIL", desc = "@CODX_MODEL_DETAIL_DESC", choices = {
			{ text = "@MENU_AUTO", value = "none" },
			{ text = "@MENU_HIGH", value = "high" },
			{ text = "@MENU_NORMAL", value = "medium" },
			{ text = "@MENU_LOW", value = "low" },
			{ text = "@MENU_VERY_LOW", value = "lowest" }
		} },
		{ real = "r_tessellation", label = "@CODX_TESSELLATION", desc = "@CODX_TESSELLATION_DESC" },
		{ real = "r_volumeLightScatter", label = "@CODX_VOLUMETRIC", desc = "@CODX_VOLUMETRIC_DESC" },
		{ real = "r_distortion", label = "@CODX_DISTORTION", desc = "@CODX_DISTORTION_DESC" },
		{ real = "r_fxaaSubpixel", label = "@CODX_FXAA_SHARPNESS", desc = "@CODX_FXAA_SHARPNESS_DESC", choices = {
			{ text = "0%", value = "0" },
			{ text = "25%", value = "0.25" },
			{ text = "33%", value = "0.33" },
			{ text = "50%", value = "0.5" },
			{ text = "75%", value = "0.75" },
			{ text = "100%", value = "1" }
		} },
		{ real = "r_tonemap", label = "@CODX_TONEMAP", desc = "@CODX_TONEMAP_DESC" }
	}

	pco.direct = { "r_normalMap", "r_specularMap", "r_texFilterMipBias", "sm_qualitySpotShadow", "r_mbEnable", "r_sssEnable", "r_forceLod", "r_tessellation", "r_volumeLightScatter", "r_distortion", "codx_render_scale", "r_fxaaSubpixel", "r_tonemap" }

	pco.RED_DOT_MIN = 0.2
	pco.RED_DOT_MAX = 4
	pco.RED_DOT_STEP = 0.2

	pco.hidden = {
		ui_r_adapter = true,
		ui_r_displayMode = true,
		ui_r_monitor = true,
		ui_r_refreshRate = true,
		ui_r_letterboxAspectRatio = true,
		ui_r_preloadShadersFrontendAllow = true,
		ui_r_aspectRatio = true,
		ui_r_renderResolutionNative = true,
		ui_r_fill_texture_memory = true,
		ui_r_ssaaSamples = true,
		ui_r_preloadShaders = true,
		ui_r_preloadShadersAfterCinematic = true
	}

	pco.hidden_labels = {
		["@PLATFORM_SHADER_POPULATE_CACHE_BUTTON"] = true
	}

	pco.allowed = {
		ui_r_ssaoLimit = { ["0"] = true, ["1"] = true }
	}

	pco.hidden_profile = {
		gpadEnabled = true
	}

	pco.hidden_pages = {}

	pco.soft_builders = {
		"CreateOptionButton",
		"CreateDVarVideoOptionHelper",
		"AddButtonOptionVariant",
		"CreateControlProfileDataButton",
		"ProfileMenuOption",
		"ProfileDataMenuOption",
		"AddOptionTextInfo"
	}

	pco.swallowed = { "vid_sync", "vid_reconfig", "vid_restart", "r_applyPicmip" }
	pco.wrapped = {}
	pco.exec = Engine.Exec
	pco.exec_now = Engine.ExecNow or Engine.Exec
	pco.FOV_MIN = 65
	pco.FOV_MAX = 120
	pco.RENDER_SCALES = { 25, 30, 40, 50, 60, 67, 70, 75, 80, 85, 90, 95, 100, 110, 120, 125, 133, 140, 150, 167, 175, 200 }
	pco.RENDER_WIDTH = 1920
	pco.RENDER_HEIGHT = 1080

	function pco.run_now( text )
		local ok = pcall( pco.exec_now, text )
		if not ok then
			pcall( pco.exec, text )
		end
	end

	function pco.kind( name )
		local ok, kind = pcall( Engine.GetDvarType, name )
		if not ok then
			return nil
		end
		return kind
	end

	function pco.text( name )
		local types = DvarTypeTable
		local kind = pco.kind( name )
		if kind == nil or type( types ) ~= "table" then
			return nil
		end
		local ok, value = false, nil
		if kind == types.DvarString or kind == types.DvarEnum then
			ok, value = pcall( Engine.GetDvarString, name )
		elseif kind == types.DvarBool then
			ok, value = pcall( Engine.GetDvarBool, name )
			value = ok and ( value and "1" or "0" ) or nil
		elseif kind == types.DvarInt then
			ok, value = pcall( Engine.GetDvarInt, name )
		elseif kind == types.DvarFloat then
			ok, value = pcall( Engine.GetDvarFloat, name )
		end
		if not ok or value == nil then
			return nil
		end
		return tostring( value )
	end

	function pco.is_enum( name )
		local types = DvarTypeTable
		return type( types ) == "table" and pco.kind( name ) == types.DvarEnum
	end

	function pco.is_bool( name )
		local types = DvarTypeTable
		return type( types ) == "table" and pco.kind( name ) == types.DvarBool
	end

	function pco.enum_from_number( name, value )
		if not pco.is_enum( name ) or not string.find( value, "^%d+$" ) then
			return value
		end
		local ok, list = pcall( Engine.GetDvarEnumList, name )
		if ok and type( list ) == "table" then
			for index = 1, #list, 1 do
				local entry = tostring( list[index] )
				if entry == value or string.sub( entry, 1, #value + 1 ) == value .. "_" then
					return entry
				end
			end
		end
		return value
	end

	function pco.mark_saved( names )
		if #names == 0 then
			return
		end
		local pending = pco.text( "codx_graphics_save" ) or ""
		for index = 1, #names, 1 do
			if not string.find( " " .. pending .. " ", " " .. names[index] .. " ", 1, true ) then
				pending = pending == "" and names[index] or pending .. " " .. names[index]
			end
		end
		pcall( pco.exec, "set codx_graphics_save \"" .. pending .. "\"" )
	end

	function pco.save_first()
		if pco.text( "codx_graphics_new" ) ~= "1" then
			return
		end
		pcall( pco.exec, "set codx_graphics_new 0" )
		local saved = {}
		for index = 1, #( pco.direct or {} ), 1 do
			if pco.kind( pco.direct[index] ) ~= nil then
				saved[#saved + 1] = pco.direct[index]
			end
		end
		for index = 1, #pco.pairs, 1 do
			if pco.kind( pco.pairs[index].real ) ~= nil then
				saved[#saved + 1] = pco.pairs[index].real
			end
		end
		pco.mark_saved( saved )
	end

	function pco.ui_value( pair )
		local value = pco.text( pair.real )
		if value == nil then
			return nil
		end
		if pair.on and pco.is_bool( pair.real ) then
			value = value == "1" and pair.on or pair.off
		end
		if pco.is_enum( pair.real ) then
			local number = string.match( value, "^(%d+)_" )
			if number then
				value = number
			end
		end
		if pair.step and tonumber( value ) then
			value = tostring( math.floor( tonumber( value ) / pair.step + 0.5 ) * pair.step )
		end
		return value
	end

	function pco.to_ui()
		for index = 1, #pco.pairs, 1 do
			local pair = pco.pairs[index]
			local value = pco.ui_value( pair )
			if value then
				pco.run_now( "set " .. pair.ui .. " \"" .. value .. "\"" )
			end
		end
	end

	function pco.to_game()
		local saved = {}
		if pco.text( "ui_r_vsync" ) == "0" and pco.text( "r_vsync" ) == "1" then
			pco.run_now( "set ui_com_maxfps \"0\"" )
		end
		for index = 1, #pco.pairs, 1 do
			local pair = pco.pairs[index]
			local value = pco.text( pair.ui )
			if value and value ~= "" and pco.kind( pair.real ) ~= nil then
				if pair.on and pco.is_bool( pair.real ) then
					value = ( value == pair.on or value == "true" or value == "1" ) and "1" or "0"
				end
				value = pco.enum_from_number( pair.real, value )
				if value ~= pco.text( pair.real ) then
					pco.run_now( "set " .. pair.real .. " \"" .. value .. "\"" )
				end
				saved[#saved + 1] = pair.real
			end
		end
		pco.mark_saved( saved )
	end

	function pco.restore_defaults()
		local saved = {}
		for index = 1, #pco.direct, 1 do
			if pco.kind( pco.direct[index] ) ~= nil then
				pco.run_now( "reset " .. pco.direct[index] )
				saved[#saved + 1] = pco.direct[index]
			end
		end
		for index = 1, #pco.pairs, 1 do
			local pair = pco.pairs[index]
			if not pair.keep and pco.kind( pair.real ) ~= nil then
				pco.run_now( "reset " .. pair.real )
				saved[#saved + 1] = pair.real
			end
		end
		pco.mark_saved( saved )
		pco.to_ui()
	end

	function pco.swallow( text )
		if type( text ) ~= "string" then
			return false
		end
		for index = 1, #pco.swallowed, 1 do
			if string.find( text, pco.swallowed[index], 1, true ) then
				return true
			end
		end
		return false
	end

	function pco.wrap_engine()
		if pco.wrapped.engine then
			return
		end
		pco.wrapped.engine = true
		Engine.Exec = function ( text, ... )
			if pco.swallow( text ) then
				return
			end
			return pco.exec( text, ... )
		end
		if Engine.ExecNow then
			Engine.ExecNow = function ( text, ... )
				if pco.swallow( text ) then
					return
				end
				return pco.exec_now( text, ... )
			end
		end
		Engine.SetRecommended = function ( ... )
			pco.restore_defaults()
		end
		local stubs = {
			GetAdapterList = function () return {} end,
			GetMonitorList = function () return {} end,
			GetRefreshRateList = function () return {} end,
			GetModeList = function () return {} end,
			GetUIImageQualityOptions = function () return {} end,
			CanVidRestart = function () return false end,
			HasNoDedicatedVRAM = function () return false end,
			ShouldWarnLowVRAM = function () return false end,
			GetAvailableTextureMemMB = function () return 0 end,
			GetEstimatedVRAMUsageFromUISettingsMB = function () return 0 end,
			GetDisplayWidth = function () return 1920 end,
			GetDisplayHeight = function () return 1080 end,
			GetVSyncControlDisable = function () return false end,
			GetRenderResolutionOptions = function () return {} end,
			ShaderUploadFrontendOptionsAreAvailable = function () return false end,
			ShaderUploadFrontendSystemIsAvailable = function () return false end,
			SetDvarFromString = function ( name, value )
				pco.run_now( "set " .. tostring( name ) .. " \"" .. tostring( value ) .. "\"" )
			end
		}
		for name, stub in pairs( stubs ) do
			if rawget( Engine, name ) == nil then
				pcall( rawset, Engine, name, stub )
			end
		end
	end

	function pco.filter_choices( dvar, choices )
		if type( choices ) ~= "table" then
			return choices
		end
		local allowed = pco.allowed[dvar]
		if dvar == "ui_r_postAA" then
			local ok, list = pcall( Engine.GetDvarEnumList, "r_postAA" )
			allowed = {}
			if ok and type( list ) == "table" and #list > 0 then
				for index = 1, #list, 1 do
					allowed[tostring( list[index] )] = true
				end
			else
				allowed = { None = true, FXAA = true }
			end
		end
		if not allowed then
			return choices
		end
		local kept = {}
		for index = 1, #choices, 1 do
			if type( choices[index] ) == "table" and allowed[tostring( choices[index].value )] then
				kept[#kept + 1] = choices[index]
			end
		end
		return kept
	end

	function pco.maxfps_choices()
		local values = { 30, 45, 60, 75, 90, 100, 120, 144, 165, 200, 240, 0 }
		local choices = {}
		for index = 1, #values, 1 do
			local text = tostring( values[index] )
			if values[index] == 0 then
				text = "@CODX_UNLIMITED"
			elseif Engine.MarkLocalized then
				local ok, marked = pcall( Engine.MarkLocalized, text )
				if ok and marked then
					text = marked
				end
			end
			choices[index] = { text = text, value = tostring( values[index] ) }
		end
		return choices
	end

	function pco.add_rows( create, menu )
		local refresh = LUI.Options.RefreshVideoSetting
		pcall( create, menu, "ui_com_maxfps", "@CODX_MAX_FPS", "", pco.maxfps_choices(), nil, nil, refresh )
	end

	function pco.same( a, b )
		if a == b then
			return true
		end
		local x, y = tonumber( a ), tonumber( b )
		return x ~= nil and y ~= nil and math.abs( x - y ) < 0.001
	end

	function pco.auto_choices( real )
		if pco.is_bool( real ) then
			return {
				{ text = "@LUA_MENU_DISABLED", value = "0" },
				{ text = "@LUA_MENU_ENABLED", value = "1" }
			}
		end
		local choices = {}
		if pco.is_enum( real ) then
			local ok, list = pcall( Engine.GetDvarEnumList, real )
			if ok and type( list ) == "table" then
				for index = 1, #list, 1 do
					local entry = tostring( list[index] )
					local shown = string.match( entry, "^%d+_(.+)$" ) or entry
					if Engine.MarkLocalized then
						local marked_ok, marked = pcall( Engine.MarkLocalized, shown )
						if marked_ok and marked then
							shown = marked
						end
					end
					choices[#choices + 1] = { text = shown, value = entry }
				end
			end
		end
		return choices
	end

	function pco.choice_index( real, choices )
		local current = pco.text( real )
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
			pco.run_now( "set " .. real .. " \"" .. choices[index].value .. "\"" )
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
		local value = tonumber( pco.text( "r_redDotBrightnessScale" ) ) or 1
		return math.min( pco.RED_DOT_MAX, math.max( pco.RED_DOT_MIN, value ) )
	end

	function pco.set_red_dot( value )
		value = math.min( pco.RED_DOT_MAX, math.max( pco.RED_DOT_MIN, value ) )
		pco.run_now( "set r_redDotBrightnessScale \"" .. string.format( "%.1f", value ) .. "\"" )
		pco.mark_saved( { "r_redDotBrightnessScale" } )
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

	function pco.wrap_display( module )
		if type( module ) ~= "table" or pco.wrapped.display then
			return
		end
		local create = rawget( module, "CreateOptions" )
		if type( create ) ~= "function" then
			return
		end
		pco.wrapped.display = true
		pcall( rawset, module, "CreateOptions", function ( menu, ... )
			local result = { pcall( create, menu, ... ) }
			local ok, problem = pcall( pco.add_display_rows, menu )
			if not ok then
				pco.report( "display rows", problem )
			end
			if not result[1] then
				error( result[2] )
			end
			return unpack( result, 2 )
		end )
	end

	function pco.report( what, problem )
		pcall( pco.exec, "set codx_pco_error \"" .. string.gsub( tostring( what ) .. ": " .. tostring( problem ), "\"", "'" ) .. "\"" )
	end

	function pco.soften( options )
		for index = 1, #pco.soft_builders, 1 do
			local name = pco.soft_builders[index]
			local build = options[name]
			if type( build ) == "function" then
				options[name] = function ( menu, first, ... )
					if pco.hidden_profile[first] then
						return nil
					end
					local result = { pcall( build, menu, first, ... ) }
					if not result[1] then
						pco.report( name .. " " .. tostring( first ), result[2] )
						return nil
					end
					return unpack( result, 2 )
				end
			end
		end
	end

	function pco.render_size( percent, full )
		local size = math.floor( full * percent / 100 / 8 + 0.5 ) * 8
		return tostring( math.max( 8, size ) )
	end

	function pco.render_choices()
		local choices = {}
		for index = 1, #pco.RENDER_SCALES, 1 do
			local percent = pco.RENDER_SCALES[index]
			local text = tostring( percent ) .. "% (" .. pco.render_size( percent, pco.RENDER_WIDTH ) .. " x " .. pco.render_size( percent, pco.RENDER_HEIGHT ) .. ")"
			if Engine.MarkLocalized then
				local ok, marked = pcall( Engine.MarkLocalized, text )
				if ok and marked then
					text = marked
				end
			end
			choices[index] = { text = text, value = tostring( percent ) }
		end
		return choices
	end

	function pco.add_video_rows( menu )
		local choices = {}
		for value = pco.FOV_MIN, pco.FOV_MAX, 1 do
			local text = tostring( value )
			if Engine.MarkLocalized then
				local ok, marked = pcall( Engine.MarkLocalized, text )
				if ok and marked then
					text = marked
				end
			end
			choices[#choices + 1] = { text = text, value = tostring( value ) }
		end
		pcall( pco.select_row, menu, "@PLATFORM_FOV", "@PLATFORM_FOV_OPTION_SUB", "cg_fov", choices )
	end

	function pco.merge_video()
		local graphics = LUI.PCGraphicOptions
		local categories = type( graphics ) == "table" and graphics.Categories
		if type( categories ) ~= "table" then
			return
		end
		local kept = {}
		for index = 1, #categories, 1 do
			local category = categories[index]
			if type( category ) == "table" and category.menuType == "advanced_video" then
				category.title = "@LUA_MENU_VIDEO_OPTIONS"
			end
			if not ( type( category ) == "table" and category.menuType == "pc_video" ) then
				kept[#kept + 1] = category
			end
		end
		for index = #categories, 1, -1 do
			categories[index] = nil
		end
		for index = 1, #kept, 1 do
			categories[index] = kept[index]
		end
	end

	function pco.hide_pages()
		local controls = LUI.PCControlOptions
		local categories = type( controls ) == "table" and controls.Categories
		if type( categories ) ~= "table" then
			return
		end
		local kept = {}
		for index = 1, #categories, 1 do
			local category = categories[index]
			if not ( type( category ) == "table" and pco.hidden_pages[category.menuType] ) then
				kept[#kept + 1] = category
			end
		end
		for index = #categories, 1, -1 do
			categories[index] = nil
		end
		for index = 1, #kept, 1 do
			categories[index] = kept[index]
		end
	end

	pco.hidden_dividers = {
		["@PLATFORM_UI_SHADER_PRELOAD"] = true
	}

	pco.hidden_buttons = {
		["@LUA_MENU_COD_ANYWHERE_CAPS"] = true
	}

	function pco.wrap_template()
		local template = LUI.MenuTemplate
		if pco.wrapped.template or type( template ) ~= "table" or type( template.AddButton ) ~= "function" then
			return
		end
		pco.wrapped.template = true
		local add_button = template.AddButton
		template.AddButton = function ( menu, label, ... )
			if pco.hidden_buttons[label] then
				return nil
			end
			return add_button( menu, label, ... )
		end
	end

	function pco.wrap_system_info()
		pcall( require, "LUI.common_menus.SystemInfo" )
		local builder = LUI.MenuBuilder
		local types = builder and rawget( builder, "m_types_build" )
		if pco.wrapped.system or type( types ) ~= "table" or type( types.SystemInfo ) ~= "function" then
			return
		end
		pco.wrapped.system = true
		local build = types.SystemInfo
		types.SystemInfo = function ( ... )
			local console_game = Engine.IsConsoleGame
			Engine.IsConsoleGame = function ()
				return false
			end
			local result = { pcall( build, ... ) }
			Engine.IsConsoleGame = console_game
			if not result[1] then
				error( result[2] )
			end
			return unpack( result, 2 )
		end
	end

	function pco.never_disabled()
		return false
	end

	function pco.kbm_disabled()
		return pco.text( "codx_kbm_active" ) ~= "1"
	end

	function pco.wrap_gamepad( module )
		if type( module ) ~= "table" or pco.wrapped.gamepad then
			return
		end
		pco.wrapped.gamepad = true
		pcall( rawset, module, "GamepadDisabledFunc", pco.never_disabled )
	end

	function pco.wrap_options()
		local options = LUI.Options
		if pco.wrapped.options or type( options ) ~= "table" then
			return
		end
		pco.wrapped.options = true
		pco.soften( options )
		local create = options.CreateOptionButton
		if type( create ) == "function" then
			options.CreateOptionButton = function ( menu, dvar, label, desc, choices, ... )
				if pco.hidden[dvar] then
					return nil
				end
				local custom = pco.custom[dvar]
				if custom then
					return pco.select_row( menu, label, custom.desc or desc, custom.real, custom.build and pco[custom.build]() or custom.choices )
				end
				local button = create( menu, dvar, label, desc, pco.filter_choices( dvar, choices ), ... )
				if dvar == "ui_r_vsync" then
					pco.add_rows( create, menu )
				elseif dvar == "ui_r_dlightForceLimit" then
					pco.add_extra_rows( menu )
				end
				return button
			end
		end
		local helper = options.CreateDVarVideoOptionHelper
		if type( helper ) == "function" then
			options.CreateDVarVideoOptionHelper = function ( menu, dvar, label, choices, settings, ... )
				if dvar == "ui_r_adapter" then
					pcall( pco.add_video_rows, menu )
				end
				if pco.hidden[dvar] then
					return nil
				end
				local custom = pco.custom[dvar]
				if custom then
					local desc = type( settings ) == "table" and settings.button_desc or ""
					return pco.select_row( menu, label, custom.desc or desc, custom.real, custom.build and pco[custom.build]() or custom.choices )
				end
				return helper( menu, dvar, label, choices, settings, ... )
			end
		end
		local variant = options.AddButtonOptionVariant
		if type( variant ) == "function" then
			options.AddButtonOptionVariant = function ( menu, kind, label, ... )
				if pco.hidden_labels[label] then
					return nil
				end
				return variant( menu, kind, label, ... )
			end
		end
	end

	function pco.wrap_pcoptions( module )
		if type( module ) ~= "table" or pco.wrapped.pcoptions then
			return
		end
		pco.wrapped.pcoptions = true
		pcall( rawset, module, "TransferSettingsToUI", pco.to_ui )
		pcall( rawset, module, "TransferSettingsToGame", pco.to_game )
	end

	function pco.wrap_advanced( module )
		if type( module ) ~= "table" or pco.wrapped.advanced then
			return
		end
		pco.wrapped.advanced = true
		pcall( rawset, module, "RefreshAdapterInfo", function () end )
		local divider = rawget( module, "CreateDivider" )
		if type( divider ) == "function" then
			pcall( rawset, module, "CreateDivider", function ( menu, title, ... )
				if pco.hidden_dividers[title] then
					return nil
				end
				return divider( menu, title, ... )
			end )
		end
		pcall( rawset, module, "CreateVideoAdapterInfoElement", function ()
			return LUI.UIElement.new( { leftAnchor = true, topAnchor = true, left = 0, top = 0, width = 1, height = 1 } )
		end )
	end

	function pco.fov()
		local value = tonumber( pco.text( "cg_fov" ) ) or pco.FOV_MIN
		return math.min( pco.FOV_MAX, math.max( pco.FOV_MIN, value ) )
	end

	function pco.set_fov( value )
		value = math.floor( math.min( pco.FOV_MAX, math.max( pco.FOV_MIN, value ) ) + 0.5 )
		pco.run_now( "set cg_fov \"" .. tostring( value ) .. "\"" )
		pco.run_now( "set ui_cg_fov \"" .. tostring( value ) .. "\"" )
		pco.mark_saved( { "cg_fov" } )
	end

	function pco.wrap_pcvideo( module )
		if type( module ) ~= "table" or pco.wrapped.pcvideo then
			return
		end
		pco.wrapped.pcvideo = true
		pcall( rawset, module, "GetFOV", function ()
			return ( pco.fov() - pco.FOV_MIN ) / ( pco.FOV_MAX - pco.FOV_MIN )
		end )
		pcall( rawset, module, "FOVLess", function ()
			pco.set_fov( pco.fov() - 1 )
		end )
		pcall( rawset, module, "FOVMore", function ()
			pco.set_fov( pco.fov() + 1 )
		end )
	end

	function pco.widen_fov()
		local bounds = SliderBounds
		if type( bounds ) == "table" and type( bounds.FOV ) == "table" then
			pcall( function ()
				bounds.FOV.Min = pco.FOV_MIN
				bounds.FOV.Max = pco.FOV_MAX
			end )
		end
	end

	function pco.ready()
		local builder = LUI.MenuBuilder
		local types = builder and rawget( builder, "m_types_build" )
		if type( types ) == "table" and types.pc_controls ~= nil then
			return true
		end
		return type( LUI.PCOptionsMenu ) == "table" and type( LUI.PCOptionsMenu.new ) == "function"
	end

	function pco.wrap_flow()
		local flow = LUI.FlowManager
		if pco.wrapped.flow or type( flow ) ~= "table" or type( flow.RequestAddMenu ) ~= "function" then
			return
		end
		pco.wrapped.flow = true
		local request_add = flow.RequestAddMenu
		flow.RequestAddMenu = function ( element, menu, ... )
			local target = pco.redirects[menu]
			if target and pco.ready() then
				pco.to_ui()
				menu = target
			end
			return request_add( element, menu, ... )
		end
	end

	pco.wrap_engine()
	pco.widen_fov()
	local builder = LUI.MenuBuilder
	local register_popup = builder and builder.registerPopupType
	if type( register_popup ) == "function" then
		builder.registerPopupType = function ( name, ... )
			local popups = rawget( builder, "m_popups" )
			if type( popups ) == "table" and popups[name] ~= nil then
				return
			end
			return register_popup( name, ... )
		end
	end
	for index = 1, #pco.frontend_modules, 1 do
		local ok, problem = pcall( require, pco.frontend_modules[index] )
		if not ok then
			pco.report( pco.frontend_modules[index], problem )
		end
	end
	if type( register_popup ) == "function" then
		builder.registerPopupType = register_popup
	end
	pco.wrap_options()
	pco.wrap_pcoptions( package.loaded["LUI.PCOptions"] )
	pco.wrap_advanced( package.loaded["LUI.AdvancedVideo"] )
	pco.wrap_gamepad( package.loaded["LUI.GamepadControls"] )
	pco.wrap_display( package.loaded["LUI.PCDisplay"] )
	pco.wrap_pcvideo( package.loaded["LUI.PCVideo"] )
	pcall( rawset, package.loaded["LUI.PCOptions"] or {}, "GamepadDisabledFunc", pco.kbm_disabled )
	pco.hide_pages()
	pco.merge_video()
	pco.wrap_template()
	pco.wrap_system_info()
	pco.wrap_flow()
	pcall( pco.save_first )
end
