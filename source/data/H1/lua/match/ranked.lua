do
	local reported = ""
	local function report( label, failure )
		reported = string.sub( reported .. " | " .. tostring( label ) .. ": " .. tostring( failure ), 1, 400 )
		pcall( Engine.Exec, "set codx_lua_error \"match" .. string.gsub( reported, "[\";]", "'" ) .. "\"" )
	end

	local function guarded( fn, label )
		return function ( ... )
			local results = { pcall( fn, ... ) }
			if results[1] then
				return unpack( results, 2 )
			end
			report( label, results[2] )
			error( results[2], 0 )
		end
	end

	local function table_mode_name()
		local name = Engine.TableLookup( GameTypesTable.File, GameTypesTable.Cols.Ref, GameX.GetGameMode(), GameTypesTable.Cols.Name )
		return Engine.Localize( name )
	end

	if type( GetGameModeName ) == "function" then
		local stock_mode_name = GetGameModeName
		GetGameModeName = function ( ... )
			local name = stock_mode_name( ... )
			if name == nil then
				local ok, fallback = pcall( table_mode_name )
				name = ok and fallback or ""
			end
			return name
		end
	else
		report( "GetGameModeName", "not found when the match Lua loaded" )
	end

	if type( AddTeam ) == "function" and not CodxAddTeamWrapped then
		CodxAddTeamWrapped = true
		local stock_add_team = AddTeam
		AddTeam = function ( ... )
			local ok, failure = pcall( stock_add_team, ... )
			if not ok and not string.find( tostring( failure ), "duplicate id", 1, true ) then
				error( failure, 0 )
			end
		end
	end

	local builder = LUI.MenuBuilder
	local types = builder and builder.m_types_build

	if type( types ) == "table" and type( builder.registerType ) == "function" then
		local names = {}
		for name, fn in pairs( types ) do
			if type( fn ) == "function" then
				names[#names + 1] = name
			end
		end
		for index = 1, #names, 1 do
			types[names[index]] = guarded( types[names[index]], names[index] )
		end
		local register = builder.registerType
		builder.registerType = function ( name, fn, ... )
			if type( fn ) == "function" then
				fn = guarded( fn, name )
			end
			return register( name, fn, ... )
		end
	end
end
