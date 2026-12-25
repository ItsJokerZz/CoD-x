do
	if Playlist and type( Playlist.GetPlaylistName ) == "function" then
		local original = Playlist.GetPlaylistName
		Playlist.GetPlaylistName = function ( ... )
			if Engine.GetDvarBool( "force_ranking" ) and GameTypesTable then
				local ok, name = pcall( function ()
					return Engine.Localize( Engine.TableLookup( GameTypesTable.File, GameTypesTable.Cols.Ref, GameX.GetGameMode(), GameTypesTable.Cols.Name ) )
				end )
				if ok and type( name ) == "string" and name ~= "" then
					return name
				end
			end
			return original( ... )
		end
	end
end

do
	if CoD and type( CoD.GetStatsGroupForGameMode ) == "function" and CoD.StatsGroup and CoD.StatsGroup.Ranked ~= nil then
		local original = CoD.GetStatsGroupForGameMode
		CoD.GetStatsGroupForGameMode = function ( ... )
			if Engine.GetDvarBool( "force_ranking" ) then
				return CoD.StatsGroup.Ranked
			end
			return original( ... )
		end
	end
end

do
	local last_icon = nil
	local fills = {
		objective = 0,
		rank = 0,
		division = 0,
		ping = 0,
		name = ""
	}

	local function fill_score_info( info )
		if type( info ) ~= "table" then
			return info
		end
		for key, value in pairs( fills ) do
			if info[key] == nil then
				info[key] = value
			end
		end
		if info.rankIcon == nil then
			info.rankIcon = last_icon or RegisterMaterial( "white" )
		else
			last_icon = info.rankIcon
		end
		return info
	end

	if GameX and type( GameX.GetPlayerScoreInfoAtRankForGameMode ) == "function" then
		local original = GameX.GetPlayerScoreInfoAtRankForGameMode
		GameX.GetPlayerScoreInfoAtRankForGameMode = function ( ... )
			return fill_score_info( original( ... ) )
		end
	end
end

do
	local function ping_numbers()
		for name, module in pairs( package.loaded ) do
			if type( name ) == "string" and string.lower( name ) == "lui.mp_hud.scoreboard" and type( module ) == "table" then
				local columns = rawget( module, "scoreColumns" )
				local ping = type( columns ) == "table" and columns.ping or nil
				if type( ping ) ~= "table" then
					return false
				end
				if ping.factory then
					ping.factory = nil
					ping.update = nil
					ping.getter = function ( info )
						return tostring( type( info ) == "table" and info.ping or 0 )
					end
				end
				return true
			end
		end
		return false
	end

	if not ping_numbers() and LUI.MenuBuilder and type( LUI.MenuBuilder.registerType ) == "function" then
		local register = LUI.MenuBuilder.registerType
		local done = false
		LUI.MenuBuilder.registerType = function ( ... )
			local result = register( ... )
			if not done then
				done = ping_numbers()
			end
			return result
		end
	end
end
