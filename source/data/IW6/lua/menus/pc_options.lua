local pc_frontend_modules = {
	"LUI.PCOptions",
	"LUI.AdvancedVideo",
	"LUI.MovementControls",
	"LUI.ActionsControls",
	"LUI.ChatControls",
	"LUI.GamepadControls",
	"LUI.LookControls"
}

local pc_game_modules = {
	"LUI.mp_hud.inGamePCOptions",
	"LUI.mp_hud.inGameAdvancedVideo",
	"LUI.mp_hud.inGameMovementControls",
	"LUI.mp_hud.inGameActionsControls",
	"LUI.mp_hud.inGameChatControls",
	"LUI.mp_hud.inGameGamepadControls",
	"LUI.mp_hud.inGameLookControls"
}

local pc_menu_redirects = {
	controls = "pc_controls",
	mp_in_game_controls_menu = "pc_controls"
}

local PC_MOTION_BLUR_ON = "On, all but script-disabled ents"

local pc_video_dvars = {
	{ ui = "ui_r_vsync", real = "r_vsync" },
	{ ui = "ui_cg_fov", real = "cg_fov", step = 5 },
	{ ui = "ui_r_dof_enable", real = "r_dof_enable" },
	{ ui = "ui_r_ssao", real = "r_ssao" },
	{ ui = "ui_r_tessellation", real = "r_tessellation" },
	{ ui = "ui_r_texFilterAnisoMin", real = "r_texFilterAnisoMin" },
	{ ui = "ui_r_mbEnableA", real = "r_mbEnableA", blur = "r_mbEnable" },
	{ ui = "ui_r_distortion", real = "r_distortion" },
	{ ui = "ui_r_aaMode", real = "r_postAA", to_ui = { None = "Off" }, to_real = { Off = "None" } },
	{ ui = "ui_sm_enable", real = "sm_enable" },
	{ ui = "ui_codx_weaponfov", real = "codx_weaponfov", default = "0" }
}


local pc_allowed_choices = {
	ui_r_aaMode = { Off = true, FXAA = true },
	ui_r_ssao = { ["0_Off"] = true, ["1_Low"] = true, ["2_High"] = true }
}

local pc_saved_dvars = {
	cg_drawFPS = true
}

local pc_absent_dvars = {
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

local pc_wrapped = {}
local pc_engine_exec = Engine.Exec
local pc_engine_exec_now = Engine.ExecNow or Engine.Exec
local PC_FOV_MIN = 65
local PC_FOV_MAX = 120
local PC_FOV_STEP = 5

local pc_choice_steps = {
	ui_cg_fov = PC_FOV_STEP
}

local function pc_run_now( text )
	local ok = pcall( pc_engine_exec_now, text )
	if not ok then
		pcall( pc_engine_exec, text )
	end
end

local function pc_dvar_text( name )
	local types = DvarTypeTable
	local ok, kind = pcall( Engine.GetDvarType, name )
	if not ok or kind == nil or type( types ) ~= "table" then
		return nil
	end
	local value = nil
	if kind == types.DvarString or kind == types.DvarEnum then
		ok, value = pcall( Engine.GetDvarString, name )
	elseif kind == types.DvarBool then
		ok, value = pcall( Engine.GetDvarBool, name )
		value = ok and ( value and "1" or "0" ) or nil
	elseif kind == types.DvarInt then
		ok, value = pcall( Engine.GetDvarInt, name )
	elseif kind == types.DvarFloat then
		ok, value = pcall( Engine.GetDvarFloat, name )
	else
		return nil
	end
	if not ok or value == nil then
		return nil
	end
	return tostring( value )
end

local function pc_mark_saved( names )
	if #names == 0 then
		return
	end
	local pending = pc_dvar_text( "codx_graphics_save" ) or ""
	for index = 1, #names, 1 do
		if not string.find( " " .. pending .. " ", " " .. names[index] .. " ", 1, true ) then
			pending = pending == "" and names[index] or pending .. " " .. names[index]
		end
	end
	pcall( pc_engine_exec, "set codx_graphics_save \"" .. pending .. "\"" )
end

local function pc_load_ui()
	for index = 1, #pc_video_dvars, 1 do
		local pair = pc_video_dvars[index]
		local value = pc_dvar_text( pair.real ) or pair.default
		if value then
			if pair.blur and pc_dvar_text( pair.blur ) == "Off" then
				value = "0"
			end
			if pair.to_ui and pair.to_ui[value] then
				value = pair.to_ui[value]
			end
			if pair.step and tonumber( value ) then
				value = tostring( math.floor( tonumber( value ) / pair.step + 0.5 ) * pair.step )
			end
			pc_run_now( "set " .. pair.ui .. " \"" .. value .. "\"" )
		end
	end
end

local function pc_apply_ui()
	local saved = {}
	for index = 1, #pc_video_dvars, 1 do
		local pair = pc_video_dvars[index]
		local value = pc_dvar_text( pair.ui )
		if value and value ~= "" then
			if pair.to_real and pair.to_real[value] then
				value = pair.to_real[value]
			end
			pc_run_now( "set " .. pair.real .. " \"" .. value .. "\"" )
			saved[#saved + 1] = pair.real
			if pair.blur then
				pc_run_now( "set " .. pair.blur .. " \"" .. ( value == "1" and PC_MOTION_BLUR_ON or "Off" ) .. "\"" )
				saved[#saved + 1] = pair.blur
			end
		end
	end
	pc_mark_saved( saved )
end

local function pc_restore_defaults()
	local saved = {}
	for index = 1, #pc_video_dvars, 1 do
		local pair = pc_video_dvars[index]
		if pair.default then
			pc_run_now( "set " .. pair.real .. " \"" .. pair.default .. "\"" )
		else
			pc_run_now( "reset " .. pair.real )
		end
		saved[#saved + 1] = pair.real
		if pair.blur then
			pc_run_now( "reset " .. pair.blur )
			saved[#saved + 1] = pair.blur
		end
	end
	pc_mark_saved( saved )
	pc_load_ui()
end

local function pc_catch_exec( text )
	if type( text ) ~= "string" then
		return false
	end
	if string.find( text, "options_graphics_set.cfg", 1, true ) then
		pc_apply_ui()
		return true
	end
	if string.find( text, "options_graphics.cfg", 1, true ) then
		pc_load_ui()
		return true
	end
	return false
end

local function pc_wrap_engine()
	if pc_wrapped.engine then
		return
	end
	pc_wrapped.engine = true
	Engine.Exec = function ( text, ... )
		if pc_catch_exec( text ) then
			return
		end
		return pc_engine_exec( text, ... )
	end
	if Engine.ExecNow then
		Engine.ExecNow = function ( text, ... )
			if pc_catch_exec( text ) then
				return
			end
			return pc_engine_exec_now( text, ... )
		end
	end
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
	Engine.SetRecommended = function ( ... )
		pc_restore_defaults()
	end
	local set_string = Engine.SetDvarString
	Engine.SetDvarString = function ( name, ... )
		local result = set_string( name, ... )
		if pc_saved_dvars[name] then
			pc_mark_saved( { name } )
		end
		return result
	end
end

local function pc_never_disabled()
	return false
end

local function pc_wrap_module( name )
	local module = package and package.loaded and package.loaded[name]
	if type( module ) ~= "table" or pc_wrapped[name] then
		return
	end
	pc_wrapped[name] = true
	local factory = rawget( module, "OptionFactory" )
	if type( factory ) == "function" then
		module.OptionFactory = function ( dvar, label, choices, ... )
			if pc_absent_dvars[dvar] then
				return {
					type = "UIElement",
					id = "option_" .. tostring( dvar )
				}
			end
			local allowed = pc_allowed_choices[dvar]
			if allowed and type( choices ) == "table" then
				local kept = {}
				for index = 1, #choices, 1 do
					if type( choices[index] ) == "table" and allowed[choices[index].value] then
						kept[#kept + 1] = choices[index]
					end
				end
				choices = kept
			end
			local step = pc_choice_steps[dvar]
			if step and type( choices ) == "table" then
				local kept = {}
				for index = 1, #choices, 1 do
					local number = type( choices[index] ) == "table" and tonumber( choices[index].value )
					if number and number % step == 0 then
						kept[#kept + 1] = choices[index]
					end
				end
				choices = kept
			end
			return factory( dvar, label, choices, ... )
		end
	end
	if type( rawget( module, "GamepadDisabledFunc" ) ) == "function" then
		module.GamepadDisabledFunc = pc_never_disabled
	end
end

local function pc_widen_fov()
	local bounds = SliderBounds
	if type( bounds ) == "table" and type( bounds.FOV ) == "table" then
		pcall( function ()
			bounds.FOV.Min = PC_FOV_MIN
			bounds.FOV.Max = PC_FOV_MAX
		end )
	end
end

local function pc_load_modules()
	local modules = Engine.InFrontend() and pc_frontend_modules or pc_game_modules
	local loaded = 0
	for index = 1, #modules, 1 do
		local ok = pcall( require, modules[index] )
		if ok then
			pc_wrap_module( modules[index] )
			loaded = loaded + 1
		end
	end
	pc_widen_fov()
	return loaded
end

local function pc_options_ready()
	local definitions = LUI.MenuBuilder and LUI.MenuBuilder.m_definitions
	return type( definitions ) == "table" and definitions.pc_controls ~= nil
end

local function pc_wrap_flow()
	local flow = LUI.FlowManager
	if pc_wrapped.flow or type( flow ) ~= "table" or type( flow.RequestAddMenu ) ~= "function" then
		return
	end
	pc_wrapped.flow = true
	local request_add = flow.RequestAddMenu
	flow.RequestAddMenu = function ( element, menu, ... )
		local target = pc_menu_redirects[menu]
		if target and pc_options_ready() then
			menu = target
		end
		return request_add( element, menu, ... )
	end
end

local function pc_advanced_module()
	if Engine.InFrontend() then
		return package.loaded["LUI.AdvancedVideo"]
	end
	return package.loaded["LUI.mp_hud.inGameAdvancedVideo"]
end

local function pc_fps_option( anchor )
	local module = pc_advanced_module()
	if type( module ) ~= "table" or type( module.OptionFactory ) ~= "function" then
		return nil
	end
	return module.OptionFactory( "cg_drawFPS", "@CODX_GFX_FPS", {
		{ text = "@LUA_MENU_NO", value = "Off" },
		{ text = "@LUA_MENU_YES", value = "On" }
	} )
end

local function pc_weaponfov_option( anchor )
	local module = pc_advanced_module()
	if type( module ) ~= "table" or type( module.OptionFactory ) ~= "function" then
		return nil
	end
	return module.OptionFactory( "ui_codx_weaponfov", "@CODX_WEAPON_FOV", {
		{ text = "@CODX_WEAPON_NARROW", value = "1" },
		{ text = "@CODX_WEAPON_DEFAULT", value = "0" },
		{ text = "@CODX_WEAPON_WIDE", value = "2" }
	} )
end

pc_wrap_engine()
pc_wrap_flow()

local pc_loaded = pc_load_modules()

Engine.Exec( "set codx_lua_pc_options \"" .. pc_loaded .. " PC option modules, " .. ( pc_options_ready() and "pc_controls ready" or "pc_controls missing" ) .. "\"" )
