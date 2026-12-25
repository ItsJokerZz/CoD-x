local codx_options = {
	wrapped = {},
	pairs = {},
	direct = {},
	exec = Engine.Exec,
	exec_now = Engine.ExecNow or Engine.Exec,
	FOV_MIN = 65,
	FOV_MAX = 120,
	RENDER_SCALES = { 25, 30, 40, 50, 60, 67, 70, 75, 80, 85, 90, 95, 100, 110, 120, 125, 133, 140, 150, 167, 175, 200 },
	RENDER_WIDTH = 1920,
	RENDER_HEIGHT = 1080
}

function codx_options.run_now( text )
	local ok = pcall( codx_options.exec_now, text )
	if not ok then
		pcall( codx_options.exec, text )
	end
end

function codx_options.set( name, value )
	codx_options.run_now( "set " .. name .. " \"" .. value .. "\"" )
end

function codx_options.kind( name )
	local ok, kind = pcall( Engine.GetDvarType, name )
	if not ok then
		return nil
	end
	return kind
end

function codx_options.is_enum( name )
	local types = DvarTypeTable
	return type( types ) == "table" and codx_options.kind( name ) == types.DvarEnum
end

function codx_options.is_bool( name )
	local types = DvarTypeTable
	return type( types ) == "table" and codx_options.kind( name ) == types.DvarBool
end

function codx_options.enum_from_number( name, value )
	if not codx_options.is_enum( name ) or not string.find( value, "^%d+$" ) then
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

function codx_options.mark_saved( names )
	if #names == 0 then
		return
	end
	local pending = codx_dvar( "codx_graphics_save" ) or ""
	for index = 1, #names, 1 do
		if not string.find( " " .. pending .. " ", " " .. names[index] .. " ", 1, true ) then
			pending = pending == "" and names[index] or pending .. " " .. names[index]
		end
	end
	pcall( codx_options.exec, "set codx_graphics_save \"" .. pending .. "\"" )
end

function codx_options.save_first()
	if codx_dvar( "codx_graphics_new" ) ~= "1" then
		return
	end
	pcall( codx_options.exec, "set codx_graphics_new 0" )
	local saved = {}
	for index = 1, #codx_options.direct, 1 do
		if codx_options.kind( codx_options.direct[index] ) ~= nil then
			saved[#saved + 1] = codx_options.direct[index]
		end
	end
	for index = 1, #codx_options.pairs, 1 do
		local pair = codx_options.pairs[index]
		if codx_options.kind( pair.real ) ~= nil then
			saved[#saved + 1] = pair.real
			if pair.blur then
				saved[#saved + 1] = pair.blur
			end
		end
	end
	codx_options.mark_saved( saved )
end

function codx_options.same( left, right )
	if left == right then
		return true
	end
	local a, b = tonumber( left ), tonumber( right )
	return a ~= nil and b ~= nil and math.abs( a - b ) < 0.001
end

function codx_options.rounded( pair, value )
	if pair.step and tonumber( value ) then
		return tostring( math.floor( tonumber( value ) / pair.step + 0.5 ) * pair.step )
	end
	if pair.choices then
		for index = 1, #pair.choices, 1 do
			if codx_options.same( pair.choices[index].value, value ) then
				return pair.choices[index].value
			end
		end
	end
	return value
end

function codx_options.ui_value( pair )
	local value = codx_dvar( pair.real )
	if value == nil then
		return nil
	end
	if pair.on and codx_options.is_bool( pair.real ) then
		value = value == "1" and pair.on or pair.off
	end
	if codx_options.is_enum( pair.real ) then
		value = string.match( value, "^(%d+)_" ) or value
	end
	return codx_options.rounded( pair, value )
end

function codx_options.to_ui()
	for index = 1, #codx_options.pairs, 1 do
		local pair = codx_options.pairs[index]
		local value = codx_options.ui_value( pair )
		if value then
			codx_options.set( pair.ui, value )
		end
	end
end

function codx_options.unlock_fps()
	if codx_dvar( "ui_r_vsync" ) == "0" and codx_dvar( "r_vsync" ) == "1" then
		codx_options.set( "ui_com_maxfps", "0" )
	end
end

function codx_options.to_game()
	local saved = {}
	codx_options.unlock_fps()
	for index = 1, #codx_options.pairs, 1 do
		local pair = codx_options.pairs[index]
		local value = codx_dvar( pair.ui )
		if value and value ~= "" and codx_options.kind( pair.real ) ~= nil then
			if pair.on and codx_options.is_bool( pair.real ) then
				value = ( value == pair.on or value == "true" or value == "1" ) and "1" or "0"
			end
			value = codx_options.enum_from_number( pair.real, value )
			if value ~= codx_dvar( pair.real ) then
				codx_options.set( pair.real, value )
			end
			saved[#saved + 1] = pair.real
		end
	end
	codx_options.mark_saved( saved )
end

function codx_options.restore_defaults()
	local saved = {}
	for index = 1, #codx_options.direct, 1 do
		local name = codx_options.direct[index]
		if codx_options.kind( name ) ~= nil then
			codx_options.run_now( "reset " .. name )
			saved[#saved + 1] = name
		end
	end
	for index = 1, #codx_options.pairs, 1 do
		local pair = codx_options.pairs[index]
		if not pair.keep and codx_options.kind( pair.real ) ~= nil then
			if pair.default then
				codx_options.set( pair.real, pair.default )
			else
				codx_options.run_now( "reset " .. pair.real )
			end
			saved[#saved + 1] = pair.real
		end
	end
	codx_options.mark_saved( saved )
	codx_options.to_ui()
end
