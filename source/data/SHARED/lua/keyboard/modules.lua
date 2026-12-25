codx_kbm.pc_engine = setmetatable( {
	IsConsoleGame = function ()
		return not codx_kbm.active()
	end
}, {
	__index = function ( proxy, key )
		return Engine[key]
	end
} )

function codx_kbm.find_module( name )
	local loaded = package and package.loaded and package.loaded[name]
	if type( loaded ) == "table" then
		return loaded
	end
	local node = _G
	local at = 1
	while type( node ) == "table" and at <= #name do
		local stop = string.find( name, ".", at, true ) or #name + 1
		node = rawget( node, string.sub( name, at, stop - 1 ) )
		at = stop + 1
	end
	if type( node ) == "table" then
		return node
	end
	return nil
end

function codx_kbm.use_pc_modules()
	for index = 1, #codx_kbm.pc_modules, 1 do
		local name = codx_kbm.pc_modules[index]
		if not codx_kbm.pc_done[name] then
			local module_table = codx_kbm.find_module( name )
			if module_table then
				rawset( module_table, "Engine", codx_kbm.pc_engine )
				codx_kbm.pc_done[name] = true
			end
		end
	end
end
