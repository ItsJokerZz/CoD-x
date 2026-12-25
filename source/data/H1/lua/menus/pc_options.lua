do
	local pco = codx_options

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

	pco.soft_builders = {
		"CreateOptionButton",
		"CreateDVarVideoOptionHelper",
		"AddButtonOptionVariant",
		"CreateControlProfileDataButton",
		"ProfileMenuOption",
		"ProfileDataMenuOption",
		"AddOptionTextInfo"
	}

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
			pcall( pco.add_display_rows, menu )
			if not result[1] then
				error( result[2] )
			end
			return unpack( result, 2 )
		end )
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
						return nil
					end
					return unpack( result, 2 )
				end
			end
		end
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
		local value = tonumber( codx_dvar( "cg_fov" ) ) or pco.FOV_MIN
		return math.min( pco.FOV_MAX, math.max( pco.FOV_MIN, value ) )
	end

	function pco.set_fov( value )
		value = math.floor( math.min( pco.FOV_MAX, math.max( pco.FOV_MIN, value ) ) + 0.5 )
		pco.set( "cg_fov", tostring( value ) )
		pco.set( "ui_cg_fov", tostring( value ) )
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

	function pco.ready()
		local builder = LUI.MenuBuilder
		local types = builder and rawget( builder, "m_types_build" )
		if type( types ) == "table" and types.pc_controls ~= nil then
			return true
		end
		return type( LUI.PCOptionsMenu ) == "table" and type( LUI.PCOptionsMenu.new ) == "function"
	end

	pco.wrap_exec( pco.swallow )
	pco.stub_engine()
	pco.add_missing( {
		GetVSyncControlDisable = function () return false end,
		GetRenderResolutionOptions = function () return {} end,
		ShaderUploadFrontendOptionsAreAvailable = function () return false end,
		ShaderUploadFrontendSystemIsAvailable = function () return false end,
		SetDvarFromString = function ( name, value )
			pco.set( tostring( name ), tostring( value ) )
		end
	} )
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
		pcall( require, pco.frontend_modules[index] )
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
	pco.merge_video()
	pco.wrap_template()
	pco.wrap_system_info()
	pco.wrap_flow( pco.redirects, pco.to_ui )
	pcall( pco.save_first )
end
