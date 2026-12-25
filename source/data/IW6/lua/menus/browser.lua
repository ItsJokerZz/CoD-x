do
	local browser = codx_browser

	local function map_key( map )
		if not map or map == "" then
			return nil
		end
		local key = Engine.TableLookup( "mp/mapNames.csv", 0, map, 1 )
		if not key or key == "" then
			return nil
		end
		return key
	end

	function browser.map_name( map, longname )
		if longname and longname ~= "" then
			if string.sub( longname, 1, 1 ) == "@" then
				return Engine.Localize( longname )
			end
			return Engine.Localize( "@" .. longname )
		end
		if not map or map == "" then
			return "?"
		end
		local key = map_key( map )
		if not key then
			return map
		end
		return Engine.Localize( "@" .. key )
	end

	function browser.map_image( map, image )
		if image and image ~= "" then
			return image
		end
		if map_key( map ) then
			return "loadscreen_" .. map
		end
		return codx_title.browser.empty_image
	end
end
