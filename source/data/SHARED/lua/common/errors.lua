local function codx_report( where, problem )
	local quote = string.char( 34 )
	local unsafe = "[" .. string.char( 34, 92, 59, 10, 13 ) .. "]"
	local text = string.gsub( where .. ": " .. tostring( problem ), unsafe, " " )
	Engine.Exec( "set codx_lua_error " .. quote .. string.sub( text, 1, 200 ) .. quote )
end

local function codx_guard( where, func )
	return function ( ... )
		local ok, first, second = pcall( func, ... )
		if not ok then
			codx_report( where, first )
			return nil
		end
		return first, second
	end
end
