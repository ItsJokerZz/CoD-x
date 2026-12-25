local codx_loot = {}

do
	local loot_origin_regular = 2
	local loot_origin_advanced = 4
	local loot_spid_regular = 1000
	local loot_spid_advanced = 2000
	local loot_advanced_guid = "0x100022c"
	local loot_regular_guid = "0x100019d"
	local loot_items_per_drop = 3
	local loot_stats_file = "mp/StatsTable.csv"
	local loot_regular_weights = {
		55,
		30,
		12,
		2.5,
		0.5
	}
	local loot_advanced_weights = {
		15,
		40,
		32,
		10,
		3
	}
	local loot_elite_weights = {
		0,
		0,
		75,
		20,
		5
	}

	local function loot_key( guid )
		if guid == nil then
			return nil
		end
		local hex = string.gsub( string.lower( tostring( guid ) ), "^0x", "" )
		hex = string.gsub( hex, "^0+", "" )
		if not string.match( hex, "^%x+$" ) then
			return nil
		end
		if string.len( hex ) == 8 then
			local top = tonumber( string.sub( hex, 1, 1 ), 16 ) or 0
			if top >= 4 and top < 8 then
				hex = string.gsub( string.format( "%x", top - 4 ) .. string.sub( hex, 2 ), "^0+", "" )
			end
		end
		return "0x" .. hex
	end

	local function loot_owned_set()
		local set = {}
		local chunk = 0
		while true do
			local text = codx_dvar( "codx_loot_owned_" .. chunk ) or ""
			if text == "" then
				break
			end
			for hex in string.gmatch( text, "%x+" ) do
				set["0x" .. hex] = true
			end
			chunk = chunk + 1
		end
		local redeemed = codx_loot.redeemed or {}
		for guid, value in pairs( redeemed ) do
			if set[guid] then
				set[guid] = nil
			else
				redeemed[guid] = nil
			end
		end
		return set
	end

	local function loot_owned_items()
		local items = {}
		local chunk = 0
		local owned = loot_owned_set()
		while true do
			local text = codx_dvar( "codx_loot_owned_" .. chunk ) or ""
			if text == "" then
				break
			end
			for hex in string.gmatch( text, "%x+" ) do
				local guid = "0x" .. hex
				if owned[guid] then
					local ok, item_type = pcall( Engine.Inventory_GetItemTypeByGuid, guid )
					items[#items + 1] = {
						guid = guid,
						quantity = 1,
						expirationType = 0,
						type = ok and item_type or nil
					}
				end
			end
			chunk = chunk + 1
		end
		return items
	end

	local function loot_armory_items( original, controller, count, offset )
		local all = {}
		local seen = {}
		local page = 100
		local start = 0
		while true do
			local real = original( controller, page, start ) or {}
			for index = 1, #real, 1 do
				all[#all + 1] = real[index]
				if real[index].guid then
					seen[string.lower( real[index].guid )] = true
				end
			end
			start = start + #real
			if #real < page then
				break
			end
		end
		local owned = loot_owned_items()
		for index = 1, #owned, 1 do
			if not seen[owned[index].guid] then
				seen[owned[index].guid] = true
				all[#all + 1] = owned[index]
			end
		end
		local result = {}
		local first = ( offset or 0 ) + 1
		local last = ( offset or 0 ) + ( count or #all )
		for index = first, math.min( last, #all ), 1 do
			result[#result + 1] = all[index]
		end
		return result
	end

	local function loot_dvar_counts()
		local regular, advanced = string.match( codx_dvar( "codx_loot_counts" ) or "", "^(%d+) (%d+)$" )
		return {
			tonumber( regular ) or 0,
			tonumber( advanced ) or 0
		}
	end

	local function loot_counts()
		local stored = loot_dvar_counts()
		local pending = codx_loot.pending
		if pending then
			if stored[1] == pending[1] and stored[2] == pending[2] then
				codx_loot.pending = nil
			else
				return pending
			end
		end
		return stored
	end

	local function loot_write( counts )
		codx_loot.pending = {
			counts[1],
			counts[2]
		}
	end

	local function loot_seed()
		if codx_loot.seeded then
			return
		end
		codx_loot.seeded = true
		local seed = tonumber( codx_dvar( "codx_loot_next" ) or "" ) or 0
		if type( Engine.GetMilliseconds ) == "function" then
			local ok, now = pcall( Engine.GetMilliseconds )
			if ok and tonumber( now ) then
				seed = seed + tonumber( now )
			end
		end
		math.randomseed( seed )
		math.random()
	end

	local function loot_pool()
		if codx_loot.pool then
			return codx_loot.pool
		end
		local pool = {
			{},
			{},
			{},
			{},
			{}
		}
		local rarities = {}
		local empty = 0
		local row = 0
		while empty < 32 and row < 8192 do
			local guid = Engine.TableLookupByRow( loot_stats_file, row, 49 ) or ""
			if guid == "" then
				empty = empty + 1
			else
				empty = 0
				local ref = Engine.TableLookupByRow( loot_stats_file, row, 4 ) or ""
				local lower = string.lower( guid )
				if Engine.TableLookupByRow( loot_stats_file, row, 52 ) == "loot" then
					local key = loot_key( lower )
					if key then
						rarities[key] = math.max( 0, math.min( 4, tonumber( Engine.TableLookupByRow( loot_stats_file, row, 60 ) ) or 0 ) )
					end
				end
				if Engine.TableLookupByRow( loot_stats_file, row, 52 ) == "loot" and Engine.TableLookupByRow( loot_stats_file, row, 61 ) == "1" and lower ~= loot_advanced_guid and lower ~= loot_regular_guid and not string.find( ref, "^reinforcement" ) then
					local rarity = math.max( 0, math.min( 4, tonumber( Engine.TableLookupByRow( loot_stats_file, row, 60 ) ) or 0 ) )
					local bucket = pool[rarity + 1]
					bucket[#bucket + 1] = guid
				end
			end
			row = row + 1
		end
		codx_loot.pool = pool
		codx_loot.rarities = rarities
		return pool
	end

	local function loot_rarity( guid )
		local key = loot_key( guid )
		if not key then
			return nil
		end
		loot_pool()
		return codx_loot.rarities and codx_loot.rarities[key]
	end

	local function loot_redeem_value( rarity )
		local values = {}
		for number in string.gmatch( codx_dvar( "lootConfig_redeem_xp" ) or "", "%d+" ) do
			values[#values + 1] = tonumber( number )
		end
		return values[( tonumber( rarity ) or 0 ) + 1] or 0
	end

	local function loot_redeem_xp( controller, key )
		local value = loot_redeem_value( loot_rarity( key ) or 0 )
		local group = CoD.StatsGroup.Ranked
		local xp = tonumber( Engine.GetPlayerDataMPXP( controller, group, "experience" ) ) or 0
		local top = tonumber( Rank.GetRankMaxXP( Rank.GetMaxRank() ) ) or xp + value
		local gain = math.max( 0, math.min( value, top - xp ) )
		if gain > 0 then
			local stored = tonumber( Engine.GetPlayerDataEx( controller, group, "experience" ) ) or 0
			Engine.SetPlayerDataEx( controller, group, "experience", stored + gain )
		end
		codx_loot.redeemed = codx_loot.redeemed or {}
		codx_loot.redeemed[key] = true
		Engine.Exec( "set codx_loot_redeem " .. string.sub( key, 3 ) )
		local root = Engine.GetLuiRoot()
		if root and LUI.UITimer then
			local timer = LUI.UITimer.new( 100, {
				name = "inventory",
				success = true,
				dispatchChildren = true,
				inventoryEventType = LUI.InventoryEventType and LUI.InventoryEventType.TaskCompleted or 4,
				inventoryTaskType = LUI.InventoryTaskType and LUI.InventoryTaskType.PawnItems or 14
			}, nil, true, root )
			timer.id = "codx_loot_redeem_timer"
			root:addElement( timer )
		end
	end

	local function loot_pick_rarity( weights, pool )
		local total = 0
		for index = 1, #weights, 1 do
			if #pool[index] > 0 then
				total = total + weights[index]
			end
		end
		if total <= 0 then
			return nil
		end
		local roll = math.random() * total
		for index = 1, #weights, 1 do
			if #pool[index] > 0 then
				roll = roll - weights[index]
				if roll <= 0 then
					return index
				end
			end
		end
		return nil
	end

	local function loot_roll( origin )
		loot_seed()
		local pool = loot_pool()
		local items = {}
		local taken = {}
		for slot = 1, loot_items_per_drop, 1 do
			local weights = loot_regular_weights
			if origin == loot_origin_advanced then
				weights = slot == loot_items_per_drop and loot_elite_weights or loot_advanced_weights
			end
			for attempt = 1, 8, 1 do
				local rarity = loot_pick_rarity( weights, pool ) or loot_pick_rarity( loot_regular_weights, pool )
				if not rarity then
					break
				end
				local bucket = pool[rarity]
				local guid = bucket[math.random( 1, #bucket )]
				if not taken[guid] then
					taken[guid] = true
					items[#items + 1] = {
						guid = guid
					}
					break
				end
			end
		end
		return items
	end

	local function loot_unlimited( kind )
		return Engine.GetDvarBool( kind == 2 and "cg_unlimited_advanced_drops" or "cg_unlimited_supply_drops" ) == true
	end

	local function loot_shown()
		local counts = loot_counts()
		return {
			loot_unlimited( 1 ) and 1 or counts[1],
			loot_unlimited( 2 ) and math.max( 1, counts[2] ) or counts[2]
		}
	end

	local function loot_packages()
		local counts = loot_shown()
		local packages = {}
		for index = 1, counts[1], 1 do
			packages[#packages + 1] = {
				spid = loot_spid_regular + index,
				origin = loot_origin_regular
			}
		end
		for index = 1, counts[2], 1 do
			packages[#packages + 1] = {
				spid = loot_spid_advanced + index,
				origin = loot_origin_advanced
			}
		end
		return packages
	end

	local function loot_open( spid, origin )
		codx_loot.rolls = codx_loot.rolls or {}
		local items = codx_loot.rolls[spid] or loot_roll( origin )
		codx_loot.rolls[spid] = nil
		local counts = loot_counts()
		local kind = origin == loot_origin_advanced and 2 or 1
		local keep = loot_unlimited( kind )
		if not keep then
			local next_counts = {
				counts[1],
				counts[2]
			}
			next_counts[kind] = math.max( 0, next_counts[kind] - 1 )
			loot_write( next_counts )
		end
		local text = tostring( origin == loot_origin_advanced and loot_origin_advanced or loot_origin_regular ) .. ( keep and " 1" or " 0" )
		for index = 1, #items, 1 do
			text = text .. " " .. string.gsub( string.lower( items[index].guid ), "^0x", "" )
		end
		Engine.Exec( "set codx_loot_open \"" .. text .. "\"" )
	end

	local function loot_hook_list()
		if codx_loot.list_hooked or type( LUI.MPNewItemsList ) ~= "table" or type( LUI.MPNewItemsList.ConsumeSupplyDrop ) ~= "function" then
			return
		end
		codx_loot.list_hooked = true
		local stock_consume = LUI.MPNewItemsList.ConsumeSupplyDrop
		LUI.MPNewItemsList.ConsumeSupplyDrop = function ( card, controller, spid, origin, ... )
			stock_consume( card, controller, spid, origin, ... )
			card.opening = nil
			if card.list and LUI.MPNewItemsList.CardOpenDelayState then
				card.list.currentOpenDelayState = LUI.MPNewItemsList.CardOpenDelayState.Reveal
			end
		end
	end

	local function loot_hook_engine()
		if codx_loot.engine_hooked then
			return
		end
		codx_loot.engine_hooked = true
		Engine.Loot_GetUnopenedSupplyPackages = function ( controller )
			loot_hook_list()
			return loot_packages()
		end
		Engine.Loot_GetUnopenedMTXSupplyPackageCount = function ( controller )
			return loot_shown()[2]
		end
		Engine.Loot_IsSupplyPackageReadyToBeOpen = function ( controller, spid, origin )
			return spid ~= nil
		end
		Engine.Loot_GetSupplyPackageContent = function ( controller, spid, origin )
			codx_loot.rolls = codx_loot.rolls or {}
			if not codx_loot.rolls[spid] then
				codx_loot.rolls[spid] = loot_roll( origin )
			end
			return codx_loot.rolls[spid]
		end
		Engine.Loot_OpenSupplyPackage = function ( controller, spid, origin )
			loot_open( spid, origin )
		end
		local stock_rarity = Engine.Inventory_GetItemRarity
		if stock_rarity then
			Engine.Inventory_GetItemRarity = function ( guid, ... )
				local ok, value = pcall( stock_rarity, guid, ... )
				if ok and tonumber( value ) and tonumber( value ) >= 0 then
					return value
				end
				local mine = loot_rarity( guid )
				if mine then
					return mine
				end
				if ok then
					return value
				end
				return -1
			end
		end
		local stock_value = Engine.LootConfig_GetCurrencyValueForRarity
		if stock_value then
			Engine.LootConfig_GetCurrencyValueForRarity = function ( rarity, currency, ... )
				local ok, value = pcall( stock_value, rarity, currency, ... )
				if ok and tonumber( value ) and tonumber( value ) > 0 then
					return value
				end
				if LUI.InventoryCurrency and currency == LUI.InventoryCurrency.XP then
					return loot_redeem_value( rarity )
				end
				if ok then
					return value
				end
				return 0
			end
		end
		local stock_convert = Engine.Inventory_ConvertItemToXP
		Engine.Inventory_ConvertItemToXP = function ( controller, guid, quantity, ... )
			local key = loot_key( guid )
			if key and loot_owned_set()[key] then
				local ok, err = pcall( loot_redeem_xp, controller, key )
				if not ok then
					codx_report( "redeem for XP", err )
				end
				return ok
			end
			if stock_convert then
				return stock_convert( controller, guid, quantity, ... )
			end
			return false
		end
		local armory_items = Engine.Inventory_GetArmoryItems
		if armory_items then
			Engine.Inventory_GetArmoryItems = function ( controller, count, offset )
				local ok, items = pcall( loot_armory_items, armory_items, controller, count, offset )
				if ok then
					return items
				end
				return armory_items( controller, count, offset )
			end
		end
		loot_hook_list()
	end

	pcall( loot_hook_engine )
end
