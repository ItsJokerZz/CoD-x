do
	local pco = codx_options
	local MOTION_BLUR_ON = "On, all but script-disabled ents"

	pco.frontend_modules = {
		"LUI.PCOptions",
		"LUI.AdvancedVideo",
		"LUI.MovementControls",
		"LUI.ActionsControls",
		"LUI.ChatControls",
		"LUI.GamepadControls",
		"LUI.LookControls"
	}

	pco.game_modules = {
		"LUI.mp_hud.inGamePCOptions",
		"LUI.mp_hud.inGameAdvancedVideo",
		"LUI.mp_hud.inGameMovementControls",
		"LUI.mp_hud.inGameActionsControls",
		"LUI.mp_hud.inGameChatControls",
		"LUI.mp_hud.inGameGamepadControls",
		"LUI.mp_hud.inGameLookControls"
	}

	pco.redirects = {
		controls = "pc_controls",
		mp_in_game_controls_menu = "pc_controls"
	}

	pco.pairs = {
		{ ui = "ui_r_vsync", real = "r_vsync" },
		{ ui = "ui_com_maxfps", real = "com_maxfps" },
		{ ui = "ui_cg_fov", real = "cg_fov", step = 5 },
		{ ui = "ui_r_dof_enable", real = "r_dof_enable" },
		{ ui = "ui_r_ssao", real = "r_ssao" },
		{ ui = "ui_r_tessellation", real = "r_tessellation" },
		{ ui = "ui_r_texFilterAnisoMin", real = "r_texFilterAnisoMin" },
		{ ui = "ui_r_mbEnableA", real = "r_mbEnableA", blur = "r_mbEnable" },
		{ ui = "ui_r_distortion", real = "r_distortion" },
		{ ui = "ui_r_aaMode", real = "r_postAA", to_ui = { None = "Off" }, to_real = { Off = "None" } },
		{ ui = "ui_sm_enable", real = "sm_enable" },
		{ ui = "ui_codx_weaponfov", real = "codx_weaponfov", default = "0" },
		{ ui = "ui_codx_render", real = "codx_render_scale", default = "100" },
		{ ui = "ui_codx_model", real = "r_forceLod" },
		{ ui = "ui_codx_texture", real = "r_texFilterMipBias", choices = pco.texture_choices() },
		{ ui = "ui_codx_normal_map", real = "r_normalMap" },
		{ ui = "ui_codx_specular_map", real = "r_specularMap" },
		{ ui = "ui_codx_volumetric", real = "r_volumeLightScatterUseTweaks" },
		{ ui = "ui_codx_fxaa", real = "r_fxaaSubpixel", choices = pco.fxaa_choices() },
		{ ui = "ui_codx_shadow_quality", real = "sm_qualitySpotShadow" },
		{ ui = "ui_codx_shadow_lights", real = "sm_maxLightsWithShadows" },
		{ ui = "ui_codx_dlights", real = "r_dlightLimit" },
		{ ui = "ui_codx_marks", real = "fx_marks" }
	}

	pco.extra_rows = {
		{ after = "option_ui_com_maxfps", label = "@PLATFORM_UI_IMAGE_QUALITY", dvar = "ui_codx_render", choices = pco.render_choices() },
		{ after = "option_ui_r_tessellation", label = "@CODX_MODEL_DETAIL", dvar = "ui_codx_model", choices = pco.model_choices() },
		{ after = "option_ui_r_texFilterAnisoMin", label = "@MENU_TEXTURE_RESOLUTION", dvar = "ui_codx_texture", choices = pco.texture_choices() },
		{ after = "option_ui_codx_texture", label = "@MENU_NORMAL_MAP_RESOLUTION", dvar = "ui_codx_normal_map", choices = pco.off_on( "Flat", "Unchanged" ) },
		{ after = "option_ui_codx_normal_map", label = "@MENU_SPECULAR_MAP_RESOLUTION", dvar = "ui_codx_specular_map", choices = pco.off_on( "Black", "Unchanged" ) },
		{ after = "option_ui_r_distortion", label = "@CODX_VOLUMETRIC", dvar = "ui_codx_volumetric", choices = pco.off_on( "1", "0" ) },
		{ after = "option_ui_r_aaMode", label = "@CODX_FXAA_SHARPNESS", dvar = "ui_codx_fxaa", choices = pco.fxaa_choices() },
		{ after = "option_ui_sm_enable", label = "@PLATFORM_UI_SHADOW_MAP_RESOLUTION", dvar = "ui_codx_shadow_quality", choices = pco.shadow_choices() },
		{ after = "option_ui_codx_shadow_quality", label = "@CODX_SHADOWED_LIGHTS", dvar = "ui_codx_shadow_lights", choices = pco.number_choices( 0, 4 ) },
		{ after = "option_ui_codx_shadow_lights", label = "@PLATFORM_UI_DLIGHT_FORCE_LIMIT", dvar = "ui_codx_dlights", choices = pco.number_choices( 0, 4 ) },
		{ after = "option_ui_codx_dlights", label = "@MENU_BULLET_IMPACTS", dvar = "ui_codx_marks", choices = pco.off_on( "0", "1" ) }
	}

	pco.allowed = {
		ui_r_aaMode = { Off = true, FXAA = true },
		ui_r_ssao = { ["0_Off"] = true, ["1_Low"] = true, ["2_High"] = true }
	}

	pco.hidden = {
		ui_r_mode = true,
		ui_r_displayMode = true,
		ui_r_aspectratio = true,
		ui_r_displayRefresh = true,
		ui_r_imageQuality = true,
		ui_r_picmip_manual = true,
		ui_r_picmip = true,
		ui_r_picmip_bump = true,
		ui_r_picmip_spec = true,
		ui_r_picmip_water = true,
		ui_r_fur_shader = true,
		ui_r_apex_turbulence = true,
		gpadEnabled = true,
		useDevKeyboard = true
	}

	pco.apply_popups = {
		apply_settings_popmenu = true,
		apply_settings_restart_popmenu = true
	}

	pco.title_keys = {
		"LUA_MENU_ADVANCED_VIDEO",
		"LUA_MENU_ACTIONS",
		"LUA_MENU_MOVEMENT",
		"LUA_MENU_LOOK",
		"LUA_MENU_CHAT",
		"LUA_MENU_GAMEPAD"
	}

	function pco.ui_value( pair )
		local value = codx_dvar( pair.real ) or pair.default
		if not value then
			return nil
		end
		if pair.blur and codx_dvar( pair.blur ) == "Off" then
			value = "0"
		end
		if pair.to_ui and pair.to_ui[value] then
			value = pair.to_ui[value]
		end
		return pco.rounded( pair, value )
	end

	function pco.to_game()
		local saved = {}
		pco.unlock_fps()
		for index = 1, #pco.pairs, 1 do
			local pair = pco.pairs[index]
			local value = codx_dvar( pair.ui )
			if value and value ~= "" then
				if pair.to_real and pair.to_real[value] then
					value = pair.to_real[value]
				end
				pco.set( pair.real, value )
				saved[#saved + 1] = pair.real
				if pair.blur then
					pco.set( pair.blur, value == "1" and MOTION_BLUR_ON or "Off" )
					saved[#saved + 1] = pair.blur
				end
			end
		end
		pco.mark_saved( saved )
	end

	function pco.restore_defaults()
		local saved = {}
		for index = 1, #pco.pairs, 1 do
			local pair = pco.pairs[index]
			if pair.default then
				pco.set( pair.real, pair.default )
			else
				pco.run_now( "reset " .. pair.real )
			end
			saved[#saved + 1] = pair.real
			if pair.blur then
				pco.run_now( "reset " .. pair.blur )
				saved[#saved + 1] = pair.blur
			end
		end
		pco.mark_saved( saved )
		pco.to_ui()
	end

	function pco.catch_exec( text )
		if type( text ) ~= "string" then
			return false
		end
		if string.find( text, "options_graphics_set.cfg", 1, true ) then
			pco.to_game()
			return true
		end
		if string.find( text, "options_graphics.cfg", 1, true ) then
			pco.to_ui()
			return true
		end
		return false
	end

	function pco.wrap_dvars()
		local enum_list = Engine.GetDvarEnumList
		if type( enum_list ) == "function" then
			Engine.GetDvarEnumList = function ( name, ... )
				local ok, list = pcall( enum_list, name, ... )
				if ok and type( list ) == "table" then
					return list
				end
				return {}
			end
		end
		local set_string = Engine.SetDvarString
		Engine.SetDvarString = function ( name, ... )
			local result = set_string( name, ... )
			if name == "cg_drawFPS" then
				pco.mark_saved( { name } )
			end
			return result
		end
	end

	function pco.wrap_module( name )
		local module = package and package.loaded and package.loaded[name]
		if type( module ) ~= "table" or pco.wrapped[name] then
			return
		end
		pco.wrapped[name] = true
		if type( rawget( module, "InGameDisabledFunc" ) ) == "function" then
			rawset( module, "InGameDisabledFunc", function ()
				return not Engine.InFrontend()
			end )
		end
		local factory = rawget( module, "OptionFactory" )
		if type( factory ) == "function" then
			module.OptionFactory = function ( dvar, label, choices, ... )
				if pco.hidden[dvar] then
					return {
						type = "UIElement",
						id = "option_" .. tostring( dvar )
					}
				end
				local allowed = pco.allowed[dvar]
				if allowed then
					choices = pco.keep_choices( choices, function ( value )
						return allowed[value]
					end )
				end
				if dvar == "ui_cg_fov" then
					choices = pco.keep_choices( choices, function ( value )
						local number = tonumber( value )
						return number and number % 5 == 0
					end )
				end
				return factory( dvar, label, choices, ... )
			end
		end
		if type( rawget( module, "GamepadDisabledFunc" ) ) == "function" then
			module.GamepadDisabledFunc = pco.never_disabled
		end
	end

	function pco.load_modules()
		local modules = Engine.InFrontend() and pco.frontend_modules or pco.game_modules
		for index = 1, #modules, 1 do
			if pcall( require, modules[index] ) then
				pco.wrap_module( modules[index] )
			end
		end
		pco.widen_fov()
	end

	function pco.ready()
		local definitions = LUI.MenuBuilder and LUI.MenuBuilder.m_definitions
		return type( definitions ) == "table" and definitions.pc_controls ~= nil
	end

	function pco.title_caps( def )
		if type( def ) ~= "table" or def.type ~= "generic_menu_title" or type( def.properties ) ~= "table" then
			return
		end
		local title = def.properties.menu_title
		if type( title ) ~= "string" then
			return
		end
		for index = 1, #pco.title_keys, 1 do
			local key = pco.title_keys[index]
			if title == Engine.Localize( "@" .. key ) then
				def.properties.menu_title = Engine.Localize( "@" .. key .. "_CAPS" )
				return
			end
		end
	end

	function pco.wrap_titles()
		local builder = LUI.MenuBuilder
		if pco.wrapped.titles or type( builder ) ~= "table" or type( builder.buildItems ) ~= "function" then
			return
		end
		pco.wrapped.titles = true
		local build = builder.buildItems
		builder.buildItems = function ( def, ... )
			pco.title_caps( def )
			return build( def, ... )
		end
	end

	function pco.changed()
		for index = 1, #pco.pairs, 1 do
			local pair = pco.pairs[index]
			local current = codx_dvar( pair.ui )
			local stored = pco.ui_value( pair )
			if current and current ~= "" and stored and not pco.same( current, stored ) then
				return true
			end
		end
		return false
	end

	function pco.wrap_popups()
		local flow = LUI.FlowManager
		if pco.wrapped.popups or type( flow ) ~= "table" or type( flow.RequestPopupMenu ) ~= "function" then
			return
		end
		pco.wrapped.popups = true
		local request_popup = flow.RequestPopupMenu
		flow.RequestPopupMenu = function ( element, menu, ... )
			if pco.apply_popups[menu] and not pco.changed() then
				return nil
			end
			return request_popup( element, menu, ... )
		end
	end

	function pco.option( dvar, label, choices )
		local module = package.loaded[Engine.InFrontend() and "LUI.AdvancedVideo" or "LUI.mp_hud.inGameAdvancedVideo"]
		if type( module ) ~= "table" or type( module.OptionFactory ) ~= "function" then
			return nil
		end
		return module.OptionFactory( dvar, label, choices )
	end

	function pco.fps_option()
		return pco.option( "cg_drawFPS", "@CODX_GFX_FPS", {
			{ text = "@LUA_MENU_NO", value = "Off" },
			{ text = "@LUA_MENU_YES", value = "On" }
		} )
	end

	function pco.maxfps_option()
		return pco.option( "ui_com_maxfps", "@CODX_MAX_FPS", pco.maxfps_choices() )
	end

	function pco.weaponfov_option()
		return pco.option( "ui_codx_weaponfov", "@CODX_WEAPON_FOV", pco.weaponfov_choices() )
	end

	function pco.extra_option( entry )
		return pco.option( entry.dvar, entry.label, entry.choices )
	end

	pco.wrap_exec( pco.catch_exec )
	pco.wrap_dvars()
	pco.wrap_flow( pco.redirects )
	pco.wrap_titles()
	pco.wrap_popups()
	pco.load_modules()
	pco.save_first()
end
