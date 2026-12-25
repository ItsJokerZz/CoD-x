do
	local browser = codx_browser
	local maps = nil

	local function add_maps()
		local ok, count = pcall( Lobby.GetMapFeederCount )
		if not ok or type( count ) ~= "number" then
			return
		end
		for index = 0, count - 1, 1 do
			local ok_ref, ref = pcall( Lobby.GetMapLoadNameByIndex, index )
			if ok_ref and type( ref ) == "string" and ref ~= "" and not maps[string.lower( ref )] then
				local _, name = pcall( Lobby.GetMapNameByIndex, index )
				local _, image = pcall( Lobby.GetMapImageByIndex, index )
				maps[string.lower( ref )] = {
					name = type( name ) == "string" and name or nil,
					image = type( image ) == "string" and image or nil
				}
			end
		end
	end

	local function load_maps()
		if maps then
			return maps
		end
		maps = {}
		local dlc_shown = Engine.GetDvarBool( "ui_showDLCMaps" )
		Engine.SetDvarBool( "ui_showDLCMaps", false )
		add_maps()
		Engine.SetDvarBool( "ui_showDLCMaps", true )
		add_maps()
		Engine.SetDvarBool( "ui_showDLCMaps", dlc_shown and true or false )
		return maps
	end

	local function map_entry( map )
		if not map or map == "" then
			return nil
		end
		return load_maps()[string.lower( map )]
	end

	local function shown_text( text )
		if type( text ) ~= "string" or text == "" then
			return nil
		end
		if string.sub( text, 1, 1 ) == "@" then
			return Engine.Localize( text )
		end
		return text
	end

	function browser.forget_maps()
		maps = nil
	end

	function browser.map_name( map, longname )
		if not map or map == "" then
			return "?"
		end
		local entry = map_entry( map )
		local name = entry and shown_text( entry.name )
		if name then
			return name
		end
		local ok, text = pcall( Lobby.GetMapName, map )
		name = ok and shown_text( text )
		if name and name ~= map then
			return name
		end
		return map
	end

	function browser.map_image( map, image )
		local entry = map_entry( map )
		if entry and entry.image and entry.image ~= "" then
			return entry.image
		end
		return nil
	end
end
