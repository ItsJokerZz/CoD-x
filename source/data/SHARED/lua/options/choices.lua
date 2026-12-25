function codx_options.mark( text )
	if Engine.MarkLocalized then
		local ok, marked = pcall( Engine.MarkLocalized, text )
		if ok and marked then
			return marked
		end
	end
	return text
end

function codx_options.maxfps_choices()
	local values = { 30, 45, 60, 75, 90, 100, 120, 144, 165, 200, 240, 0 }
	local choices = {}
	for index = 1, #values, 1 do
		local value = tostring( values[index] )
		choices[index] = {
			text = value == "0" and "@LUA_MENU_RULES_UNLIMITED" or codx_options.mark( value ),
			value = value
		}
	end
	return choices
end

function codx_options.weaponfov_choices()
	return {
		{ text = "@CODX_WEAPON_NARROW", value = "1" },
		{ text = "@MENU_DEFAULT", value = "0" },
		{ text = "@CODX_WEAPON_WIDE", value = "2" }
	}
end

function codx_options.off_on( off, on )
	return {
		{ text = "@MENU_OFF", value = off },
		{ text = "@MENU_ON", value = on }
	}
end

function codx_options.number_choices( first, last )
	local choices = {}
	for value = first, last, 1 do
		local text = tostring( value )
		choices[#choices + 1] = { text = codx_options.mark( text ), value = text }
	end
	return choices
end

function codx_options.texture_choices()
	return {
		{ text = "@MENU_EXTRA", value = "0" },
		{ text = "@MENU_HIGH", value = "0.5" },
		{ text = "@MENU_NORMAL", value = "1" },
		{ text = "@MENU_LOW", value = "2" },
		{ text = "@MENU_VERY_LOW", value = "3" }
	}
end

function codx_options.shadow_choices()
	return {
		{ text = "@MENU_HIGH", value = "1" },
		{ text = "@MENU_LOW", value = "0" }
	}
end

function codx_options.model_choices()
	return {
		{ text = "@MENU_AUTO", value = "none" },
		{ text = "@MENU_HIGH", value = "high" },
		{ text = "@MENU_NORMAL", value = "medium" },
		{ text = "@MENU_LOW", value = "low" },
		{ text = "@MENU_VERY_LOW", value = "lowest" }
	}
end

function codx_options.fxaa_choices()
	local values = { "0", "0.25", "0.33", "0.5", "0.75", "1" }
	local choices = {}
	for index = 1, #values, 1 do
		local percent = math.floor( tonumber( values[index] ) * 100 + 0.5 )
		choices[index] = { text = codx_options.mark( tostring( percent ) .. "%" ), value = values[index] }
	end
	return choices
end

function codx_options.enum_choices( real )
	local choices = {}
	if codx_options.is_enum( real ) then
		local ok, list = pcall( Engine.GetDvarEnumList, real )
		if ok and type( list ) == "table" then
			for index = 1, #list, 1 do
				local entry = tostring( list[index] )
				local shown = string.match( entry, "^%d+_(.+)$" ) or entry
				choices[#choices + 1] = { text = codx_options.mark( shown ), value = entry }
			end
		end
	end
	return choices
end

function codx_options.render_size( percent, full )
	local size = math.floor( full * percent / 100 / 8 + 0.5 ) * 8
	return tostring( math.max( 8, size ) )
end

function codx_options.render_choices()
	local scales = codx_options.RENDER_SCALES
	local choices = {}
	for index = 1, #scales, 1 do
		local width = codx_options.render_size( scales[index], codx_options.RENDER_WIDTH )
		local height = codx_options.render_size( scales[index], codx_options.RENDER_HEIGHT )
		local text = tostring( scales[index] ) .. "% (" .. width .. " x " .. height .. ")"
		choices[index] = { text = codx_options.mark( text ), value = tostring( scales[index] ) }
	end
	return choices
end

function codx_options.keep_choices( choices, keep )
	if type( choices ) ~= "table" then
		return choices
	end
	local kept = {}
	for index = 1, #choices, 1 do
		if type( choices[index] ) == "table" and keep( choices[index].value ) then
			kept[#kept + 1] = choices[index]
		end
	end
	return kept
end

function codx_options.antialiasing_modes()
	local ok, list = pcall( Engine.GetDvarEnumList, "r_postAA" )
	if not ok or type( list ) ~= "table" or #list == 0 then
		return { None = true, FXAA = true }
	end
	local modes = {}
	for index = 1, #list, 1 do
		modes[tostring( list[index] )] = true
	end
	return modes
end

function codx_options.filter_choices( dvar, choices )
	local allowed = codx_options.allowed[dvar]
	if dvar == "ui_r_postAA" then
		allowed = codx_options.antialiasing_modes()
	end
	if not allowed then
		return choices
	end
	return codx_options.keep_choices( choices, function ( value )
		return allowed[tostring( value )]
	end )
end
