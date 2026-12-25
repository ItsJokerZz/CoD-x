codx_options.swallowed = { "vid_sync", "vid_reconfig", "vid_restart", "r_applyPicmip" }

function codx_options.swallow( text )
	if type( text ) ~= "string" then
		return false
	end
	for index = 1, #codx_options.swallowed, 1 do
		if string.find( text, codx_options.swallowed[index], 1, true ) then
			return true
		end
	end
	return false
end

function codx_options.wrap_exec( catch )
	Engine.Exec = function ( text, ... )
		if catch( text ) then
			return
		end
		return codx_options.exec( text, ... )
	end
	if Engine.ExecNow then
		Engine.ExecNow = function ( text, ... )
			if catch( text ) then
				return
			end
			return codx_options.exec_now( text, ... )
		end
	end
	Engine.SetRecommended = function ( ... )
		codx_options.restore_defaults()
	end
end

function codx_options.add_missing( functions )
	for name, stub in pairs( functions ) do
		if rawget( Engine, name ) == nil then
			pcall( rawset, Engine, name, stub )
		end
	end
end

function codx_options.stub_engine()
	codx_options.add_missing( {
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
	} )
end

function codx_options.second_player( controller )
	local second = tonumber( codx_dvar( "codx_second_controller" ) or "" )
	return second ~= nil and second >= 0 and tonumber( controller ) == second
end

function codx_options.graphics_menu( menu )
	return type( menu ) == "string" and ( string.find( menu, "video", 1, true ) or string.find( menu, "graphic", 1, true ) ) ~= nil
end

function codx_options.wrap_flow( redirects, before )
	local flow = LUI.FlowManager
	if codx_options.wrapped.flow or type( flow ) ~= "table" or type( flow.RequestAddMenu ) ~= "function" then
		return
	end
	codx_options.wrapped.flow = true
	local request_add = flow.RequestAddMenu
	flow.RequestAddMenu = function ( element, menu, ... )
		local _, controller = ...
		if codx_options.graphics_menu( menu ) and codx_options.second_player( controller ) then
			return nil
		end
		local target = redirects[menu]
		if target and codx_options.ready() then
			if before then
				before()
			end
			menu = target
		end
		return request_add( element, menu, ... )
	end
end

function codx_options.widen_fov()
	local bounds = SliderBounds
	if type( bounds ) == "table" and type( bounds.FOV ) == "table" then
		pcall( function ()
			bounds.FOV.Min = codx_options.FOV_MIN
			bounds.FOV.Max = codx_options.FOV_MAX
		end )
	end
end

function codx_options.never_disabled()
	return false
end

function codx_options.kbm_disabled()
	return codx_dvar( "codx_kbm_active" ) ~= "1"
end
