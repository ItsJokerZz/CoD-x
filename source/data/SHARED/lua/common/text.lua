local function codx_text( key, ... )
	local text = Engine.Localize( "@" .. key )
	if type( text ) ~= "string" or text == "" or text == key or text == "@" .. key then
		text = key
	end
	text = string.gsub( text, "\\n", "\n" )
	local values = { ... }
	for index = 1, #values, 1 do
		local value = tostring( values[index] )
		text = string.gsub( text, "&&" .. index, function ()
			return value
		end )
	end
	return text
end

local function codx_dvar( name )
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
	end
	if not ok or value == nil then
		return nil
	end
	return tostring( value )
end
