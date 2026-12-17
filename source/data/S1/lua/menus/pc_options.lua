do
	local pco = {}

	pco.frontend_modules = {
		"LUI.GroupedOptionsBase",
		"LUI.PCOptions",
		"LUI.AdvancedVideo",
		"LUI.MovementControls",
		"LUI.ActionsControls",
		"LUI.ChatControls",
		"LUI.GamepadControls",
		"LUI.LookControls"
	}

	pco.redirects = {
		controls = "pc_controls"
	}

	pco.pairs = {
		{ ui = "ui_r_vsync", real = "r_vsync", on = "1", off = "0" },
		{ ui = "ui_com_maxfps", real = "com_maxfps" },
		{ ui = "ui_cg_fov", real = "cg_fov", step = 1 },
		{ ui = "ui_r_texFilterAnisoMin", real = "r_texFilterAnisoMin" },
		{ ui = "ui_sm_enable", real = "sm_enable", on = "true", off = "false" },
		{ ui = "ui_sm_cacheSunShadow", real = "sm_cacheSunShadow", on = "Enabled", off = "Disabled" },
		{ ui = "ui_sm_cacheSpotShadows", real = "sm_cacheSpotShadows", on = "Enabled", off = "Disabled" },
		{ ui = "ui_r_dof_limit", real = "r_dof_enable", on = "2", off = "0" },
		{ ui = "ui_r_ssaoLimit", real = "r_ssao", on = "1", off = "0" },
		{ ui = "ui_r_mdaoLimit", real = "r_mdao", on = "2", off = "0" },
		{ ui = "ui_r_depthPrepass", real = "r_depthPrepass", on = "All", off = "None" },
		{ ui = "ui_r_postAA", real = "r_postAA", on = "FXAA", off = "None" },
		{ ui = "ui_fx_marks", real = "fx_marks", on = "true", off = "false" },
		{ ui = "ui_r_dlightForceLimit", real = "r_dlightLimit" },
		{ ui = "ui_cg_drawFPS", real = "cg_drawFPS", on = "On", off = "Off", keep = true },
		{ ui = "ui_codx_weaponfov", real = "codx_weaponfov", default = "0" }
	}

	pco.hidden = {
		ui_r_adapter = true,
		ui_r_displayMode = true,
		ui_r_monitor = true,
		ui_r_refreshRate = true,
		ui_r_aspectRatio = true,
		ui_r_mode = true,
		ui_r_imageQuality = true,
		ui_r_picmip = true,
		ui_r_picmip_bump = true,
		ui_r_picmip_spec = true,
		ui_r_fill_texture_memory = true,
		ui_sm_tileResolution = true,
		ui_r_mbLimit = true,
		ui_r_sssLimit = true,
		ui_r_ssaaSamples = true,
		ui_r_preloadShaders = true,
		ui_r_preloadShadersAfterCinematic = true,
		snd_battleChatterDisabled = true
	}

	pco.allowed = {
		ui_r_ssaoLimit = { ["0"] = true, ["1"] = true }
	}

	pco.swallowed = { "vid_sync", "vid_reconfig", "vid_restart", "r_applyPicmip" }
	pco.hidden_categories = { ["@LUA_MENU_VOICE_OPTIONS"] = true }
	pco.wrapped = {}
	pco.exec = Engine.Exec
	pco.exec_now = Engine.ExecNow or Engine.Exec
	pco.FOV_MIN = 65
	pco.FOV_MAX = 120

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

	function pco.is_bool( name )
		local types = DvarTypeTable
		return type( types ) == "table" and pco.kind( name ) == types.DvarBool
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
		for index = 1, #pco.pairs, 1 do
			local pair = pco.pairs[index]
			if not pair.keep and pco.kind( pair.real ) ~= nil then
				if pair.default then
					pco.run_now( "set " .. pair.real .. " \"" .. pair.default .. "\"" )
				else
					pco.run_now( "reset " .. pair.real )
				end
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
	end

	function pco.marker( dvar )
		return { type = "UIElement", id = "option_" .. tostring( dvar ), codxHidden = true }
	end

	function pco.filter_choices( dvar, choices )
		local allowed = pco.allowed[dvar]
		if dvar == "ui_r_postAA" and type( choices ) == "table" then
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
		if not allowed or type( choices ) ~= "table" then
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

	function pco.clean_list( list )
		local kept = {}
		for index = 1, #list, 1 do
			local item = list[index]
			if type( item ) == "table" and not item.codxHidden then
				kept[#kept + 1] = item
			end
		end
		local cleaned = {}
		for index = 1, #kept, 1 do
			local item = kept[index]
			local keep = true
			if item.codxDivider then
				local ahead = index + 1
				while kept[ahead] ~= nil and kept[ahead].codxSpace do
					ahead = ahead + 1
				end
				keep = kept[ahead] ~= nil and not kept[ahead].codxDivider
			elseif item.codxSpace then
				local last = cleaned[#cleaned]
				keep = last ~= nil and not last.codxSpace
			end
			if keep then
				cleaned[#cleaned + 1] = item
			end
		end
		while cleaned[#cleaned] ~= nil and cleaned[#cleaned].codxSpace do
			cleaned[#cleaned] = nil
		end
		return cleaned
	end

	function pco.never_disabled()
		return false
	end

	function pco.kbm_disabled()
		return pco.text( "codx_kbm_active" ) ~= "1"
	end

	function pco.set( module, name, value )
		pcall( rawset, module, name, value )
	end

	function pco.fps_row( module )
		return module.OptionFactory( "ui_cg_drawFPS", "@CODX_GFX_FPS", nil, {
			{ text = "@LUA_MENU_DISABLED", value = "Off" },
			{ text = "@LUA_MENU_ENABLED", value = "On" }
		}, nil, true, false )
	end

	function pco.current_fov()
		local value = tonumber( pco.text( "ui_cg_fov" ) ) or tonumber( pco.text( "cg_fov" ) ) or pco.FOV_MIN
		value = math.floor( value + 0.5 )
		if value < pco.FOV_MIN then
			value = pco.FOV_MIN
		elseif value > pco.FOV_MAX then
			value = pco.FOV_MAX
		end
		return tostring( value )
	end

	function pco.weaponfov_row( factory )
		local ok, row = pcall( factory, {
			title = "@CODX_WEAPON_FOV",
			dvar = "ui_codx_weaponfov",
			style = "cycle",
			optionList = {
				{ text = "@CODX_WEAPON_NARROW", value = "1" },
				{ text = "@CODX_WEAPON_DEFAULT", value = "0" },
				{ text = "@CODX_WEAPON_WIDE", value = "2" }
			},
			updateValueFunc = function () end
		} )
		if ok then
			return row
		end
		return nil
	end

	function pco.wrap_gamepad( module )
		if type( module ) ~= "table" or pco.wrapped.gamepad then
			return
		end
		pco.wrapped.gamepad = true
		pco.set( module, "GamepadDisabledFunc", pco.never_disabled )
		local option = rawget( module, "OptionFactoryProfileData" )
		if type( option ) == "function" then
			pco.set( module, "OptionFactoryProfileData", function ( name, ... )
				if name == "gpadEnabled" then
					return pco.marker( name )
				end
				return option( name, ... )
			end )
		end
		local feeder = rawget( module, "OptionsFeeder" )
		if type( feeder ) == "function" then
			pco.set( module, "OptionsFeeder", function ( ... )
				return pco.clean_list( feeder( ... ) )
			end )
		end
	end

	function pco.wrap_pcoptions( module )
		if type( module ) ~= "table" or pco.wrapped.pcoptions then
			return
		end
		pco.wrapped.pcoptions = true
		pco.set( module, "TransferSettingsToUI", pco.to_ui )
		pco.set( module, "TransferSettingsToGame", pco.to_game )
		pco.set( module, "GamepadDisabledFunc", pco.kbm_disabled )
		local option = rawget( module, "OptionFactory" )
		if type( option ) == "function" then
			pco.set( module, "OptionFactory", function ( dvar, label, desc, choices, ... )
				if pco.hidden[dvar] then
					return pco.marker( dvar )
				end
				return option( dvar, label, desc, pco.filter_choices( dvar, choices ), ... )
			end )
		end
		local video = rawget( module, "VideoOptionsFeeder" )
		if type( video ) == "function" then
			pco.set( module, "VideoOptionsFeeder", function ( ... )
				local list = pco.clean_list( video( ... ) )
				local ok, row = pcall( pco.fps_row, module )
				if ok and type( row ) == "table" then
					table.insert( list, math.max( #list, 1 ), row )
				end
				return list
			end )
		end
		local audio = rawget( module, "AudioOptionsFeeder" )
		if type( audio ) == "function" then
			pco.set( module, "AudioOptionsFeeder", function ( ... )
				return pco.clean_list( audio( ... ) )
			end )
		end
		local menu = LUI.PCOptionsMenu
		if type( menu ) == "table" and type( menu.AddCategory ) == "function" then
			local add_category = menu.AddCategory
			menu.AddCategory = function ( self, category, label, ... )
				if pco.hidden_categories[label] then
					return { registerEventHandler = function () end }
				end
				return add_category( self, category, label, ... )
			end
		end
	end

	function pco.wrap_advanced( module )
		if type( module ) ~= "table" or pco.wrapped.advanced then
			return
		end
		pco.wrapped.advanced = true
		local divider_build = rawget( module, "GetDivider" )
		if type( divider_build ) == "function" then
			pco.set( module, "GetDivider", function ( title, ... )
				if title == "@PLATFORM_UI_SHADER_PRELOAD" then
					return pco.marker( "divider_shader_preload" )
				end
				local item = divider_build( title, ... )
				if type( item ) == "table" then
					item.codxDivider = true
				end
				return item
			end )
		end
		local space_build = rawget( module, "CreateExtraSpace" )
		if type( space_build ) == "function" then
			pco.set( module, "CreateExtraSpace", function ( ... )
				local item = space_build( ... )
				if type( item ) == "table" then
					item.codxSpace = true
				end
				return item
			end )
		end
		pco.set( module, "GetVideoAdapterInfoElement", function ()
			return { type = "UIElement", id = "videoAdapterInfoContainer" }
		end )
		pco.stub_engine()
		local factory = rawget( module, "VideoOptionFactory" )
		if type( factory ) == "function" then
			pco.set( module, "VideoOptionFactory", function ( options, ... )
				if type( options ) == "table" then
					if pco.hidden[options.dvar] then
						return pco.marker( options.dvar )
					end
					if options.dvar == "ui_r_vsync" then
						local vsync = factory( options, ... )
						if type( vsync ) == "table" then
							vsync.codxFollow = pco.maxfps_row( factory )
						end
						return vsync
					end
					if options.optionList then
						options.optionList = pco.filter_choices( options.dvar, options.optionList )
					end
					if options.dvar == "ui_cg_fov" then
						options.getCurrentValueFunc = pco.current_fov
						local fov = factory( options, ... )
						if type( fov ) == "table" then
							fov.codxFollow = pco.weaponfov_row( factory )
						end
						return fov
					end
				end
				return factory( options, ... )
			end )
		end
		local feeder = rawget( module, "AdvancedVideoOptionsFeeder" )
		if type( feeder ) == "function" then
			pco.set( module, "AdvancedVideoOptionsFeeder", function ( ... )
				local list = pco.clean_list( feeder( ... ) )
				local grown = {}
				for index = 1, #list, 1 do
					grown[#grown + 1] = list[index]
					if type( list[index].codxFollow ) == "table" then
						grown[#grown + 1] = list[index].codxFollow
					end
				end
				return grown
			end )
		end
	end

	function pco.stub_engine()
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
			GetDisplayHeight = function () return 1080 end
		}
		for name, stub in pairs( stubs ) do
			if rawget( Engine, name ) == nil then
				pco.set( Engine, name, stub )
			end
		end
	end

	function pco.maxfps_row( factory )
		local values = { 30, 45, 60, 75, 90, 100, 120, 144, 165, 200, 240, 0 }
		local choices = {}
		for index = 1, #values, 1 do
			choices[index] = {
				text = values[index] == 0 and "@CODX_UNLIMITED" or Engine.MarkLocalized( tostring( values[index] ) ),
				value = tostring( values[index] )
			}
		end
		local ok, row = pcall( factory, {
			title = "@CODX_MAX_FPS",
			dvar = "ui_com_maxfps",
			style = "cycle",
			optionList = choices,
			updateValueFunc = function () end
		} )
		if ok then
			return row
		end
		return nil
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

	function pco.load_modules()
		pco.widen_fov()
		for index = 1, #pco.frontend_modules, 1 do
			pcall( require, pco.frontend_modules[index] )
		end
		pco.wrap_pcoptions( package.loaded["LUI.PCOptions"] )
		pco.wrap_advanced( package.loaded["LUI.AdvancedVideo"] )
		pco.wrap_gamepad( package.loaded["LUI.GamepadControls"] )
		if pco.kind( "codx_weaponfov" ) == nil then
			pco.run_now( "set codx_weaponfov \"0\"" )
		end
	end

	function pco.ready()
		local builder = LUI.MenuBuilder
		if type( builder ) == "table" and type( builder.isDefRegistered ) == "function" then
			local ok, registered = pcall( builder.isDefRegistered, "pc_controls" )
			if ok and registered then
				return true
			end
		end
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
				menu = target
			end
			return request_add( element, menu, ... )
		end
	end

	pco.wrap_engine()
	pco.wrap_flow()

	pco.load_modules()
	pcall( pco.save_first )
end
