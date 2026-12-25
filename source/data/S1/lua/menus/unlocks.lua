do
	local sources = {
		{ dvar = "cg_unlockall_emblems", file = "mp/emblemsOrBackings.csv", column = 12 },
		{ dvar = "cg_unlockall_cards", file = "mp/unlockTable.csv", column = 3, type_column = 1, type = "title" }
	}

	local function read( source )
		local links = {}
		if type( Engine.TableLookupByRow ) ~= "function" then
			return links
		end
		for row = 0, 8000, 1 do
			local ok_id, id = pcall( Engine.TableLookupByRow, source.file, row, 0 )
			if not ok_id or id == nil or id == "" then
				break
			end
			local wanted = true
			if source.type then
				local ok_type, kind = pcall( Engine.TableLookupByRow, source.file, row, source.type_column )
				wanted = ok_type and kind == source.type
			end
			if wanted then
				local ok, name = pcall( Engine.TableLookupByRow, source.file, row, source.column )
				if ok and type( name ) == "string" and name ~= "" then
					local base, tier = string.match( name, "^(.+)_(%d)$" )
					if not base then
						base = name
						tier = 0
					end
					tier = tonumber( tier )
					if tier > ( links[base] or -1 ) then
						links[base] = tier
					end
				end
			end
		end
		return links
	end

	function codx_stats.needed_tier( ref )
		if type( ref ) ~= "string" then
			return nil
		end
		local best = nil
		for index = 1, #sources, 1 do
			local source = sources[index]
			if Engine.GetDvarBool( source.dvar ) == true then
				if source.links == nil then
					source.links = read( source )
				end
				local tier = source.links[ref]
				if tier and ( best == nil or tier > best ) then
					best = tier
				end
			end
		end
		return best
	end
end

do
	local function classes_on()
		return Engine.GetDvarBool( "cg_unlockall_classes" ) == true
	end

	local function custom_location( location )
		return location == "customClasses" or location == "privateMatchCustomClasses"
	end

	local function hook_classes()
		if type( Cac ) ~= "table" or type( Cac.GetCustomClassCount ) ~= "function" or type( Cac.IsCustomClassLocked ) ~= "function" or type( Cac.IsCustomClassDlcLocked ) ~= "function" then
			return
		end
		local stock_count = Cac.GetCustomClassCount
		local stock_locked = Cac.IsCustomClassLocked
		local stock_dlc = Cac.IsCustomClassDlcLocked
		Cac.GetCustomClassCount = function ( location, ... )
			if classes_on() and custom_location( location ) and Cac.Settings and Cac.Settings.DataLoc and Cac.Settings.DataLoc[location] then
				return Cac.Settings.DataLoc[location].maxClassSlots
			end
			return stock_count( location, ... )
		end
		Cac.IsCustomClassLocked = function ( controller, location, slot, ... )
			if classes_on() and custom_location( location ) then
				return false
			end
			return stock_locked( controller, location, slot, ... )
		end
		Cac.IsCustomClassDlcLocked = function ( controller, location, slot, ... )
			if classes_on() and custom_location( location ) then
				return false
			end
			return stock_dlc( controller, location, slot, ... )
		end
		if type( Engine.HasExtendedLoadouts ) == "function" then
			local stock_extended = Engine.HasExtendedLoadouts
			Engine.HasExtendedLoadouts = function ( ... )
				if classes_on() then
					return true
				end
				return stock_extended( ... )
			end
		end
	end

	hook_classes()
end

do
	local dlc_patterns = {
		"^FPSKU",
		"entitlement",
		"^em_",
		"^camo%d",
		"^retdlc",
		"dlc",
		"^sentinel$"
	}

	local function dlc_item( ref, pack )
		if pack ~= "" then
			return true
		end
		for index = 1, #dlc_patterns, 1 do
			if string.find( ref, dlc_patterns[index] ) then
				return true
			end
		end
		return false
	end

	local function send_dlc_guids()
		if type( Engine.TableLookupByRow ) ~= "function" or type( Engine.GetItemGUIDFromReference ) ~= "function" then
			return
		end
		local file = "mp/unlockTable.csv"
		local parts = {}
		local part = ""
		local empty = 0
		local row = 0
		while empty < 32 and row < 8192 do
			local ref = Engine.TableLookupByRow( file, row, 0 ) or ""
			if ref == "" then
				empty = empty + 1
			else
				empty = 0
				if Engine.TableLookupByRow( file, row, 1 ) == "loot" and dlc_item( ref, Engine.TableLookupByRow( file, row, 9 ) or "" ) then
					local ok, guid = pcall( Engine.GetItemGUIDFromReference, ref )
					guid = ok and tonumber( guid )
					if guid and guid > 0 then
						local text = string.format( "%x", guid )
						if string.len( part ) + string.len( text ) + 1 > 600 then
							parts[#parts + 1] = part
							part = ""
						end
						part = part == "" and text or part .. " " .. text
					end
				end
			end
			row = row + 1
		end
		if part ~= "" then
			parts[#parts + 1] = part
		end
		for index = 1, #parts, 1 do
			Engine.Exec( "set codx_dlc_guids_" .. ( index - 1 ) .. " \"" .. parts[index] .. "\"" )
		end
		Engine.Exec( "set codx_dlc_guids_count " .. #parts )
	end

	pcall( send_dlc_guids )
end
