do
	local pco = codx_options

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
		{ ui = "ui_codx_weaponfov", real = "codx_weaponfov", default = "0" },
		{ ui = "ui_codx_texture", real = "r_texFilterMipBias", choices = pco.texture_choices() },
		{ ui = "ui_codx_normal_map", real = "r_normalMap" },
		{ ui = "ui_codx_specular_map", real = "r_specularMap" },
		{ ui = "ui_codx_shadow_quality", real = "sm_qualitySpotShadow" },
		{ ui = "ui_codx_shadow_lights", real = "sm_maxLightsWithShadows" },
		{ ui = "ui_codx_sss", real = "r_sssPreset" },
		{ ui = "ui_codx_volumetric", real = "r_volumeLightScatterUseTweaks" },
		{ ui = "ui_codx_distortion", real = "r_distortion" },
		{ ui = "ui_codx_tonemap", real = "r_tonemap" },
		{ ui = "ui_codx_fxaa", real = "r_fxaaSubpixel", choices = pco.fxaa_choices() },
		{ ui = "ui_codx_model", real = "r_forceLod" },
		{ ui = "ui_codx_tessellation", real = "r_tessellation" },
		{ ui = "ui_codx_render", real = "codx_render_scale", default = "100" }
	}

	pco.replaced = {
		ui_r_imageQuality = { dvar = "ui_codx_render", desc = "@CODX_RENDER_SCALE_DESC", choices = pco.render_choices() },
		ui_r_picmip = { dvar = "ui_codx_texture", choices = pco.texture_choices() },
		ui_r_picmip_bump = { dvar = "ui_codx_normal_map", choices = pco.off_on( "Flat", "Unchanged" ) },
		ui_r_picmip_spec = { dvar = "ui_codx_specular_map", choices = pco.off_on( "Black", "Unchanged" ) },
		ui_sm_tileResolution = { dvar = "ui_codx_shadow_quality", choices = pco.shadow_choices() },
		ui_r_sssLimit = { dvar = "ui_codx_sss", choices = {
			{ text = "@MENU_LOW", value = "Low" },
			{ text = "@MENU_NORMAL", value = "Med" },
			{ text = "@MENU_HIGH", value = "High" }
		} }
	}

	pco.followers = {
		ui_r_vsync = {
			{ title = "@CODX_MAX_FPS", dvar = "ui_com_maxfps", choices = pco.maxfps_choices() }
		},
		ui_cg_fov = {
			{ title = "@CODX_WEAPON_FOV", dvar = "ui_codx_weaponfov", choices = pco.weaponfov_choices() }
		},
		ui_sm_tileResolution = {
			{ title = "@CODX_SHADOWED_LIGHTS", desc = "@CODX_SHADOWED_LIGHTS_DESC", dvar = "ui_codx_shadow_lights", choices = pco.number_choices( 0, 4 ) }
		},
		ui_r_depthPrepass = {
			{ title = "@CODX_VOLUMETRIC", desc = "@CODX_VOLUMETRIC_DESC", dvar = "ui_codx_volumetric", choices = pco.off_on( "1", "0" ) },
			{ title = "@CODX_DISTORTION", desc = "@CODX_DISTORTION_DESC", dvar = "ui_codx_distortion", choices = pco.off_on( "0", "1" ) },
			{ title = "@CODX_TONEMAP", desc = "@CODX_TONEMAP_DESC", dvar = "ui_codx_tonemap", real = "r_tonemap" }
		},
		ui_r_postAA = {
			{ title = "@CODX_FXAA_SHARPNESS", desc = "@CODX_FXAA_SHARPNESS_DESC", dvar = "ui_codx_fxaa", choices = pco.fxaa_choices() }
		},
		ui_r_dlightForceLimit = {
			{ title = "@CODX_MODEL_DETAIL", desc = "@CODX_MODEL_DETAIL_DESC", dvar = "ui_codx_model", choices = pco.model_choices() },
			{ title = "@CODX_TESSELLATION", desc = "@CODX_TESSELLATION_DESC", dvar = "ui_codx_tessellation", choices = {
				{ text = "@MENU_OFF", value = "Off" },
				{ text = "@MENU_NORMAL", value = "Near" },
				{ text = "@MENU_EXTRA", value = "All" }
			} }
		}
	}

	pco.hidden = {
		ui_r_adapter = true,
		ui_r_displayMode = true,
		ui_r_monitor = true,
		ui_r_refreshRate = true,
		ui_r_aspectRatio = true,
		ui_r_mode = true,
		ui_r_fill_texture_memory = true,
		ui_r_mbLimit = true,
		ui_r_ssaaSamples = true,
		ui_r_preloadShaders = true,
		ui_r_preloadShadersAfterCinematic = true,
		snd_battleChatterDisabled = true
	}

	pco.allowed = {
		ui_r_ssaoLimit = { ["0"] = true, ["1"] = true }
	}

	pco.hidden_categories = { ["@LUA_MENU_VOICE_OPTIONS"] = true }

	function pco.marker( dvar )
		return { type = "UIElement", id = "option_" .. tostring( dvar ), codxHidden = true }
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

	function pco.patch( module, name, value )
		pcall( rawset, module, name, value )
	end

	function pco.fps_row( module )
		return module.OptionFactory( "ui_cg_drawFPS", "@CODX_GFX_FPS", nil, {
			{ text = "@LUA_MENU_DISABLED", value = "Off" },
			{ text = "@LUA_MENU_ENABLED", value = "On" }
		}, nil, true, false )
	end

	function pco.current_fov()
		local value = tonumber( codx_dvar( "ui_cg_fov" ) ) or tonumber( codx_dvar( "cg_fov" ) ) or pco.FOV_MIN
		value = math.floor( value + 0.5 )
		if value < pco.FOV_MIN then
			value = pco.FOV_MIN
		elseif value > pco.FOV_MAX then
			value = pco.FOV_MAX
		end
		return tostring( value )
	end

	function pco.cycle_row( factory, title, dvar, choices, desc )
		local ok, row = pcall( factory, {
			title = title,
			desc = desc,
			dvar = dvar,
			style = "cycle",
			optionList = choices,
			updateValueFunc = function () end
		} )
		if ok then
			return row
		end
		return nil
	end

	function pco.follow_rows( factory, dvar )
		local rows = {}
		local followers = pco.followers[dvar] or {}
		for index = 1, #followers, 1 do
			local entry = followers[index]
			local choices = entry.choices or pco.enum_choices( entry.real )
			if #choices > 1 then
				local row = pco.cycle_row( factory, entry.title, entry.dvar, choices, entry.desc )
				if type( row ) == "table" then
					rows[#rows + 1] = row
				end
			end
		end
		return rows
	end

	function pco.replaced_row( factory, options )
		local entry = pco.replaced[options.dvar]
		return pco.cycle_row( factory, options.title, entry.dvar, entry.choices, entry.desc or options.desc )
	end

	function pco.wrap_gamepad( module )
		if type( module ) ~= "table" or pco.wrapped.gamepad then
			return
		end
		pco.wrapped.gamepad = true
		pco.patch( module, "GamepadDisabledFunc", pco.never_disabled )
		local option = rawget( module, "OptionFactoryProfileData" )
		if type( option ) == "function" then
			pco.patch( module, "OptionFactoryProfileData", function ( name, ... )
				if name == "gpadEnabled" then
					return pco.marker( name )
				end
				return option( name, ... )
			end )
		end
		local feeder = rawget( module, "OptionsFeeder" )
		if type( feeder ) == "function" then
			pco.patch( module, "OptionsFeeder", function ( ... )
				return pco.clean_list( feeder( ... ) )
			end )
		end
	end

	function pco.wrap_pcoptions( module )
		if type( module ) ~= "table" or pco.wrapped.pcoptions then
			return
		end
		pco.wrapped.pcoptions = true
		pco.patch( module, "TransferSettingsToUI", pco.to_ui )
		pco.patch( module, "TransferSettingsToGame", pco.to_game )
		pco.patch( module, "GamepadDisabledFunc", pco.kbm_disabled )
		local option = rawget( module, "OptionFactory" )
		if type( option ) == "function" then
			pco.patch( module, "OptionFactory", function ( dvar, label, desc, choices, ... )
				if pco.hidden[dvar] then
					return pco.marker( dvar )
				end
				return option( dvar, label, desc, pco.filter_choices( dvar, choices ), ... )
			end )
		end
		local video = rawget( module, "VideoOptionsFeeder" )
		if type( video ) == "function" then
			pco.patch( module, "VideoOptionsFeeder", function ( ... )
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
			pco.patch( module, "AudioOptionsFeeder", function ( ... )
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
			pco.patch( module, "GetDivider", function ( title, ... )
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
			pco.patch( module, "CreateExtraSpace", function ( ... )
				local item = space_build( ... )
				if type( item ) == "table" then
					item.codxSpace = true
				end
				return item
			end )
		end
		pco.patch( module, "GetVideoAdapterInfoElement", function ()
			return { type = "UIElement", id = "videoAdapterInfoContainer" }
		end )
		pco.stub_engine()
		local factory = rawget( module, "VideoOptionFactory" )
		if type( factory ) == "function" then
			pco.patch( module, "VideoOptionFactory", function ( options, ... )
				if type( options ) == "table" then
					if pco.hidden[options.dvar] then
						return pco.marker( options.dvar )
					end
					local dvar = options.dvar
					local row = nil
					if pco.replaced[dvar] then
						row = pco.replaced_row( factory, options ) or pco.marker( dvar )
					end
					if row == nil and options.optionList then
						options.optionList = pco.filter_choices( options.dvar, options.optionList )
					end
					if options.dvar == "ui_cg_fov" then
						options.getCurrentValueFunc = pco.current_fov
					end
					row = row or factory( options, ... )
					if type( row ) == "table" then
						row.codxFollow = pco.follow_rows( factory, dvar )
					end
					return row
				end
				return factory( options, ... )
			end )
		end
		local feeder = rawget( module, "AdvancedVideoOptionsFeeder" )
		if type( feeder ) == "function" then
			pco.patch( module, "AdvancedVideoOptionsFeeder", function ( ... )
				local list = pco.clean_list( feeder( ... ) )
				local grown = {}
				for index = 1, #list, 1 do
					grown[#grown + 1] = list[index]
					if type( list[index].codxFollow ) == "table" then
						for extra = 1, #list[index].codxFollow, 1 do
							grown[#grown + 1] = list[index].codxFollow[extra]
						end
					end
				end
				return grown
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

	pco.wrap_exec( pco.swallow )
	pco.wrap_flow( pco.redirects )

	pco.load_modules()
	pcall( pco.save_first )
end
