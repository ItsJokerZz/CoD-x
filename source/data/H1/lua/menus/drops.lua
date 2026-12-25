do
	local items_per_drop = 3
	local rarity_weights = {
		70,
		22,
		6,
		2
	}
	local rare_weights = {
		0,
		75,
		20,
		5
	}
	local salvage = {
		{
			1,
			75
		},
		{
			75,
			155
		},
		{
			155,
			260
		},
		{
			260,
			550
		}
	}

	local function loot_rarity( guid )
		return tonumber( codx_depot.lookup( LootTable.Cols.GUID, guid, LootTable.Cols.Rarity ) ) or 0
	end

	local function weighted_rarity( weights )
		local total = 0
		for index = 1, #weights, 1 do
			total = total + weights[index]
		end
		local roll = math.random() * total
		for index = 1, #weights, 1 do
			roll = roll - weights[index]
			if roll <= 0 then
				return index - 1
			end
		end
		return 0
	end

	local function drop_pool( controller, crate_type )
		local depot = LUI.MPDepot
		local stream = depot and depot.SuppyDropLootStream and depot.SuppyDropLootStream[crate_type]
		local data = stream and depot.LootDropsData and depot.LootDropsData[stream]
		if not data or not LUI.MPLootDropsBase or type( LUI.MPLootDropsBase.GetGenericItemList ) ~= "function" then
			return nil
		end
		local ok, list = pcall( LUI.MPLootDropsBase.GetGenericItemList, nil, data.lootTableColName )
		if not ok or type( list ) ~= "table" then
			return nil
		end
		local loot_type = Cac and Cac.InventoryItemType and Cac.InventoryItemType.Loot
		local pool = {}
		for index = 1, #list, 1 do
			local item = list[index]
			if item and item.guid and ( loot_type == nil or item.inventoryItemType == nil or item.inventoryItemType == loot_type ) then
				local rarity = loot_rarity( item.guid )
				pool[rarity] = pool[rarity] or {}
				table.insert( pool[rarity], item.guid )
			end
		end
		return pool
	end

	local function pick( pool, rarity )
		for step = 0, 3, 1 do
			for _, wanted in ipairs( {
				rarity - step,
				rarity + step
			} ) do
				local bucket = pool[wanted]
				if bucket and #bucket > 0 then
					return bucket[math.random( #bucket )]
				end
			end
		end
		return nil
	end

	local function open_drop( controller, crate_type, transaction )
		if not LUI.MPDepot or type( LUI.MPDepot.GetSupplyDropPrice ) ~= "function" then
			return nil
		end
		local price = LUI.MPDepot.GetSupplyDropPrice( crate_type )
		local cost = price and tonumber( price.amount ) or 0
		if codx_depot.credits() < cost then
			return nil
		end
		local pool = drop_pool( controller, crate_type )
		if not pool then
			return nil
		end
		local crate = LUI.MPDepot.crateData and LUI.MPDepot.crateData[crate_type]
		local common = Cac and Cac.InventoryItemRarity and Cac.InventoryItemRarity.Common
		local rare_crate = crate and crate.rarity ~= nil and common ~= nil and crate.rarity ~= common
		local result = {
			transaction = transaction,
			duplicateRefund = false,
			items = {},
			currencies = {},
			replacements = {},
			cards = {}
		}
		local seen = {}
		for index = 1, items_per_drop, 1 do
			local weights = ( rare_crate and index == 1 ) and rare_weights or rarity_weights
			local guid = pick( pool, weighted_rarity( weights ) )
			if guid then
				table.insert( result.items, guid )
				local key = codx_depot.key( guid )
				if codx_depot.owns( guid ) or seen[key] then
					local range = salvage[loot_rarity( guid ) + 1] or salvage[1]
					local amount = math.random( range[1], range[2] )
					table.insert( result.replacements, {
						item_index = #result.items,
						currency = {
							amount = amount
						}
					} )
					codx_depot.queue( "p" .. amount )
				else
					seen[key] = true
					codx_depot.own( guid )
				end
			end
		end
		if #result.items == 0 then
			return nil
		end
		codx_depot.queue( "c" .. -cost )
		return result
	end

	local function hook_supply_drops()
		local stock = Engine.Loot_GetUnviewedSupplyDrop
		if type( stock ) ~= "function" then
			return
		end
		Engine.Loot_GetUnviewedSupplyDrop = function ( controller, crate_type, transaction, ... )
			local ok, result = pcall( open_drop, controller, crate_type, transaction )
			if ok and result then
				return result
			end
			if not ok then
				codx_report( "supply drop", result )
			end
			return stock( controller, crate_type, transaction, ... )
		end
	end

	hook_supply_drops()
end
