local codx_browser = {
	list_left = 40,
	list_right = 820,
	detail_left = 850,
	detail_right = 1240,
	top = 150,
	bottom = codx_title.browser.bottom,
	row_height = 26,
	tab = 1,
	tabs = { "CODX_TAB_SERVERS", "CODX_TAB_LAN", "CODX_TAB_FAVORITES", "CODX_TAB_RECENT" },
	look = nil,
	focused = nil
}

function codx_browser.size( height )
	return math.floor( height * (codx_title.browser.text_scale or 1) + 0.5 )
end

codx_browser.text_height = codx_browser.size( 14 )

function codx_browser.id( name )
	return codx_title.prefix .. "_sl_" .. name
end

function codx_browser.value( name )
	return Engine.GetDvarString( codx_browser.id( name ) )
end

function codx_browser.set( name, value )
	Engine.Exec( "set " .. codx_browser.id( name ) .. " " .. value )
end

function codx_browser.tell( element, name, values )
	local event = { name = codx_browser.id( name ) }
	for key, value in pairs( values ) do
		event[key] = value
	end
	event.dispatchChildren = true
	MBh.EmitEventToRoot( event )( element, {} )
end

do
	local browser = codx_browser
	local max_rows = 64

	function browser.record_count()
		return math.min( max_rows, tonumber( browser.value( "count" ) ) or 0 )
	end

	function browser.record( index )
		return browser.value( string.format( "%02d", index ) )
	end

	function browser.split( text )
		local fields = {}
		local start = 1
		while start <= string.len( text ) + 1 do
			local bar = string.find( text, "|", start, true )
			if not bar then
				fields[#fields + 1] = string.sub( text, start )
				return fields
			end
			fields[#fields + 1] = string.sub( text, start, bar - 1 )
			start = bar + 1
		end
		return fields
	end

	local function address_order( name )
		local order = {}
		local position = 0
		local text = browser.value( name ) or ""
		local start = 1
		while true do
			local first, last = string.find( text, "%S+", start )
			if not first then
				return order
			end
			position = position + 1
			order[string.sub( text, first, last )] = position
			start = last + 1
		end
	end

	function browser.is_favorite( address )
		return address_order( "fav" )[address] ~= nil
	end

	local function row_from( index, fields )
		return {
			idx = index,
			host = fields[1],
			map = fields[2],
			gametype = fields[3],
			clients = fields[4],
			maxClients = fields[5],
			bots = fields[6],
			address = fields[7],
			ping = tonumber( fields[8] ) or -1,
			mod = fields[10] or "",
			hardcore = fields[11] == "1",
			locked = fields[12] == "1",
			lan = fields[13] == "1",
			longname = fields[14] or "",
			image = fields[15] or "",
			hmw = fields[16] == "other"
		}
	end

	local function fits_mode( fields, coop )
		if (fields[3] == codx_title.browser.coop_gametype) ~= coop then
			return false
		end
		return not codx_title.browser.known_maps_only or browser.map_name( fields[2], "" ) ~= fields[2]
	end

	function browser.rows()
		local rows = {}
		local coop = codx_title.browser.coop()
		for index = 0, browser.record_count() - 1, 1 do
			local record = browser.record( index )
			if record and record ~= "" then
				local fields = browser.split( record )
				if 8 <= #fields and fits_mode( fields, coop ) then
					rows[#rows + 1] = row_from( index, fields )
				end
			end
		end
		local kept = {}
		if browser.tab == 1 or browser.tab == 2 then
			for number = 1, #rows, 1 do
				if rows[number].lan == (browser.tab == 2) then
					kept[#kept + 1] = rows[number]
				end
			end
			return kept
		end
		local order = address_order( browser.tab == 3 and "fav" or "recent" )
		for number = 1, #rows, 1 do
			local position = order[rows[number].address]
			if position then
				rows[number].order = position
				kept[#kept + 1] = rows[number]
			end
		end
		table.sort( kept, function ( a, b )
			return a.order < b.order
		end )
		return kept
	end

	function browser.signature()
		local text = browser.tab .. "\n" .. (browser.value( "state" ) or "")
		if browser.tab == 3 then
			text = text .. "\n" .. (browser.value( "fav" ) or "")
		elseif browser.tab == 4 then
			text = text .. "\n" .. (browser.value( "recent" ) or "")
		end
		for index = 0, browser.record_count() - 1, 1 do
			text = text .. "\n" .. (browser.record( index ) or "")
		end
		return text
	end
end
