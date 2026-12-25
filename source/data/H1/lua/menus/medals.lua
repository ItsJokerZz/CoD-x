do

	local function award( controller, ref )
		local ok, value = pcall( Engine.GetPlayerData, controller, CoD.StatsGroup.Common, "awards", ref )
		return ok and tonumber( value ) or 0
	end

	local function medal_refs()
		local refs = {}
		if type( AwardsTable ) ~= "table" or type( AAR ) ~= "table" then
			return refs
		end
		local row = 0
		while true do
			local ok, ref = pcall( Engine.TableLookupByRow, AwardsTable.File, row, AwardsTable.Cols.Ref )
			if not ok or not ref or ref == "" then
				break
			end
			local medal_ok, medal = pcall( AAR.GetAwardIsMedal, ref )
			if medal_ok and medal then
				refs[#refs + 1] = ref
			end
			row = row + 1
		end
		return refs
	end

	local function parse_base( value )
		local base = {}
		for ref, count in string.gmatch( value, "([^=;]+)=(%d+)" ) do
			base[ref] = tonumber( count )
		end
		return base
	end

	local function match_key( controller, medals )
		local parts = {}
		local ok, map = pcall( AAR.GetMapRefName, controller )
		parts[1] = ok and tostring( map ) or ""
		local duration_ok, duration = pcall( AAR.GetGameDuration, controller )
		parts[2] = duration_ok and tostring( duration ) or ""
		for index = 1, #medals, 1 do
			parts[#parts + 1] = tostring( medals[index].id ) .. tostring( medals[index].count )
		end
		return table.concat( parts, "," )
	end

	local function keep_medals()
		local controller = Engine.GetFirstActiveController()
		if controller == nil or type( AAR ) ~= "table" or type( AAR.GetLastMatchMedals ) ~= "function" then
			return
		end
		local base_text = ( codx_dvar( "codx_medals_base" ) or "" )
		local ok, medals = pcall( AAR.GetLastMatchMedals, controller )
		if ok and type( medals ) == "table" and #medals > 0 and base_text ~= "" then
			local key = match_key( controller, medals )
			if key ~= ( codx_dvar( "codx_medals_match" ) or "" ) then
				local base = parse_base( base_text )
				local set = Engine.SetPlayerDataEx or Engine.SetPlayerData
				for index = 1, #medals, 1 do
					local ref = medals[index].id
					local wanted = ( base[ref] or 0 ) + ( tonumber( medals[index].count ) or 0 )
					if award( controller, ref ) < wanted then
						pcall( set, controller, CoD.StatsGroup.Common, "awards", ref, wanted )
					end
				end
				pcall( Engine.Exec, "set codx_medals_match \"" .. string.gsub( key, "\"", "" ) .. "\"" )
			end
		end
		local parts = {}
		local refs = medal_refs()
		for index = 1, #refs, 1 do
			local count = award( controller, refs[index] )
			if count > 0 then
				parts[#parts + 1] = refs[index] .. "=" .. math.floor( count )
			end
		end
		parts[#parts + 1] = "codx=" .. #refs
		pcall( Engine.Exec, "set codx_medals_base \"" .. table.concat( parts, ";" ) .. "\"" )
	end

	local function run()
		local ok, problem = pcall( keep_medals )
		if not ok then
			codx_report( "medals", problem )
		end
	end

	local root = Engine.GetLuiRoot()
	if root then
		local host = LUI.UIElement.new()
		host.id = "codx_medals_host"
		host:registerEventHandler( "codx_medals_run", function ( element )
			run()
			element:close()
		end )
		host:addElement( LUI.UITimer.new( 2000, "codx_medals_run", nil, true, host ) )
		root:addElement( host )
	else
		run()
	end
end
