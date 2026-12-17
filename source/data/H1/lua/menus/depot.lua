local codx_depot = {}

do

	local depot_request = "codx_depot_request"
	local depot_items_per_drop = 3
	local depot_rarity_weights = {
		70,
		22,
		6,
		2
	}
	local depot_rare_weights = {
		0,
		75,
		20,
		5
	}
	local depot_salvage = {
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

	local function depot_dvar( name )
		local ok, value = pcall( Engine.GetDvarString, name )
		if ok and type( value ) == "string" then
			return value
		end
		return ""
	end

	local function depot_key( guid )
		if guid == nil then
			return nil
		end
		if type( guid ) == "number" then
			return string.format( "%x", guid )
		end
		local hex = string.gsub( string.lower( tostring( guid ) ), "^0x", "" )
		hex = string.gsub( hex, "^0+", "" )
		if hex == "" or not string.match( hex, "^%x+$" ) then
			return nil
		end
		return hex
	end

	local function depot_pending()
		return depot_dvar( depot_request )
	end

	local function depot_queue( token )
		local text = depot_pending()
		local value = text == "" and token or text .. " " .. token
		pcall( Engine.SetDvarString, depot_request, value )
		if depot_pending() ~= value then
			Engine.Exec( "set " .. depot_request .. " \"" .. value .. "\"" )
		end
	end

	local function depot_amount( name, add, set )
		local value = tonumber( depot_dvar( name ) ) or 0
		for kind, number in string.gmatch( depot_pending(), "(%a)(%-?%d+)" ) do
			if kind == add then
				value = value + tonumber( number )
			elseif kind == set then
				value = tonumber( number )
			end
		end
		return math.max( 0, value )
	end

	function codx_depot.credits()
		return depot_amount( "codx_depot_credits", "c", "C" )
	end

	function codx_depot.parts()
		return depot_amount( "codx_depot_parts", "p", "P" )
	end

	function codx_depot.set_credits( value )
		depot_queue( "C" .. math.max( 0, math.floor( value ) ) )
	end

	function codx_depot.set_parts( value )
		depot_queue( "P" .. math.max( 0, math.floor( value ) ) )
	end

	local function credit_progress()
		local left, total = string.match( depot_dvar( "codx_depot_next" ), "^(%d+) (%d+)$" )
		left = tonumber( left )
		total = tonumber( total )
		if not left or not total or total <= 0 then
			return 0
		end
		return math.min( math.max( ( total - left ) / total, 0 ), 0.99 )
	end

	local owned_revision = nil
	local owned_set = {}
	local owned_order = {}

	local function refresh_owned()
		local revision = depot_dvar( "codx_depot_rev" )
		if revision == owned_revision then
			return
		end
		owned_revision = revision
		owned_set = {}
		owned_order = {}
		local chunk = 0
		while chunk < 200 do
			local text = depot_dvar( "codx_depot_owned_" .. chunk )
			if text == "" then
				break
			end
			for hex in string.gmatch( text, "%x+" ) do
				if not owned_set[hex] then
					owned_set[hex] = true
					table.insert( owned_order, hex )
				end
			end
			chunk = chunk + 1
		end
	end

	local function depot_owns( guid )
		local key = depot_key( guid )
		if not key then
			return false
		end
		refresh_owned()
		if owned_set[key] then
			return true
		end
		return string.find( " " .. depot_pending() .. " ", " o" .. key .. " ", 1, true ) ~= nil
	end

	local function owned_newest_first()
		refresh_owned()
		local list = {}
		for hex in string.gmatch( depot_pending(), "o(%x+)" ) do
			if not owned_set[hex] then
				table.insert( list, 1, hex )
			end
		end
		for index = #owned_order, 1, -1 do
			table.insert( list, owned_order[index] )
		end
		return list
	end

	codx_depot.owns = depot_owns

	local function depot_own( guid )
		local key = depot_key( guid )
		if key and not depot_owns( guid ) then
			depot_queue( "o" .. key )
		end
	end

	local function loot_lookup( from_column, value, to_column )
		if type( LootTable ) ~= "table" or type( LootTable.Cols ) ~= "table" or value == nil then
			return nil
		end
		local ok, result = pcall( Engine.TableLookup, LootTable.File, from_column, value, to_column )
		if ok and result ~= nil and result ~= "" then
			return result
		end
		return nil
	end

	local function loot_rarity( guid )
		return tonumber( loot_lookup( LootTable.Cols.GUID, guid, LootTable.Cols.Rarity ) ) or 0
	end

	local function currency_type( name )
		return type( InventoryCurrencyType ) == "table" and InventoryCurrencyType[name] or nil
	end

	local function credit_rate()
		local rate = CoD and tonumber( CoD.currencyCreditConversionRate )
		if not rate or rate <= 0 then
			return 1
		end
		return rate
	end

	local function balance_hook( stock )
		return function ( controller, kind, ... )
			if kind == currency_type( "Credits" ) then
				return ( codx_depot.credits() + credit_progress() ) / credit_rate()
			elseif kind == currency_type( "Parts" ) then
				return codx_depot.parts()
			elseif kind == currency_type( "CoDPoints" ) then
				return 0
			end
			if type( stock ) == "function" then
				return stock( controller, kind, ... )
			end
			return 0
		end
	end

	local function hook_balance()
		if type( Depot ) == "table" then
			pcall( function ()
				Depot.Inventory_GetCurrencyBalance = balance_hook( Depot.Inventory_GetCurrencyBalance )
			end )
		end
		if type( Engine.Inventory_GetCurrencyBalance ) == "function" then
			Engine.Inventory_GetCurrencyBalance = balance_hook( Engine.Inventory_GetCurrencyBalance )
		end
	end

	local function hook_ownership()
		local stock_quantity = Engine.Inventory_GetItemQuantity
		if type( stock_quantity ) == "function" then
			Engine.Inventory_GetItemQuantity = function ( controller, guid, ... )
				local quantity = stock_quantity( controller, guid, ... )
				if depot_owns( guid ) then
					return math.max( tonumber( quantity ) or 0, 1 )
				end
				return quantity
			end
		end
		local stock_state = Engine.GetItemLockState
		if type( stock_state ) == "function" then
			Engine.GetItemLockState = function ( controller, guid, ... )
				if depot_owns( guid ) then
					return "Unlocked", 0, ""
				end
				return stock_state( controller, guid, ... )
			end
		end
		local stock_by_ref = Engine.GetItemLockStateByItemRef
		if type( stock_by_ref ) == "function" then
			Engine.GetItemLockStateByItemRef = function ( controller, ref, ... )
				local guid = type( LootTable ) == "table" and type( LootTable.Cols ) == "table" and loot_lookup( LootTable.Cols.Ref, ref, LootTable.Cols.GUID )
				if guid and depot_owns( guid ) then
					return "Unlocked", 0, ""
				end
				return stock_by_ref( controller, ref, ... )
			end
		end
	end

	local depot_recent_types = {
		weapon = 1,
		furniturekit = 2,
		attachkit = 3,
		weaponcamo = 4,
		reticle = 5,
		costume = 6,
		charactercamo = 7,
		callingcard = 8,
		emblem = 9
	}

	local function hook_recent()
		local stock = Engine.GetPlayerDataRecentUnlocks
		if type( stock ) ~= "function" then
			return
		end
		Engine.GetPlayerDataRecentUnlocks = function ( controller, group, types_key, type_index, items_key, index, ... )
			if types_key ~= "recentInventoryTypes" then
				return stock( controller, group, types_key, type_index, items_key, index, ... )
			end
			local wanted = tonumber( type_index ) or 0
			local position = ( tonumber( index ) or 0 ) + 1
			local found = 0
			for _, hex in ipairs( owned_newest_first() ) do
				local guid = "0x" .. string.upper( hex )
				local matches = wanted == 0
				if not matches and Cac and type( Cac.GetItemType ) == "function" then
					local ok, item_type = pcall( Cac.GetItemType, guid )
					matches = ok and depot_recent_types[item_type] == wanted
				end
				if matches then
					found = found + 1
					if found == position then
						return guid
					end
				end
			end
			return nil
		end
	end

	local function finish_craft( root, tries )
		local utils = LUI.InventoryUtils
		local event = {
			name = "inventory",
			inventoryTaskType = utils.TaskType and utils.TaskType.INV_TASK_PURCHASE_ITEM,
			inventoryEventType = utils.EventType and utils.EventType.ELUIInventoryEvent_TaskCompleted,
			success = codx_depot.event_success == true,
			controller = codx_depot.event_controller
		}
		local popup = root.getFirstDescendentById and root:getFirstDescendentById( "popup_fabricating_item_id" )
		if popup then
			popup:processEvent( event )
			return
		end
		if tries >= 10 then
			event.dispatchChildren = true
			root:processEvent( event )
			return
		end
		if tries < 25 then
			codx_depot.craft_tries = tries + 1
			root:addElement( LUI.UITimer.new( 200, "codx_depot_inventory", nil, true ) )
		end
	end

	local function send_inventory_event( success, controller )
		local root = Engine.GetLuiRoot()
		if not root or not LUI.InventoryUtils then
			return
		end
		codx_depot.event_success = success
		codx_depot.event_controller = controller
		codx_depot.craft_tries = 0
		if not root.codxDepotEvent then
			root.codxDepotEvent = true
			root:registerEventHandler( "codx_depot_inventory", function ( element, event )
				finish_craft( element, codx_depot.craft_tries or 0 )
			end )
		end
		root:addElement( LUI.UITimer.new( 400, "codx_depot_inventory", nil, true ) )
	end

	local function hook_crafting()
		local stock = Engine.Inventory_PurchaseItem
		if type( stock ) ~= "function" then
			return
		end
		Engine.Inventory_PurchaseItem = function ( controller, purchase, quantity, ... )
			local guid = type( LootTable ) == "table" and type( LootTable.Cols ) == "table" and loot_lookup( LootTable.Cols.Purchase, purchase, LootTable.Cols.GUID )
			if not guid then
				return stock( controller, purchase, quantity, ... )
			end
			local cost = tonumber( loot_lookup( LootTable.Cols.GUID, guid, LootTable.Cols.Value ) ) or 0
			local success = false
			if depot_owns( guid ) then
				success = true
			elseif codx_depot.parts() >= cost then
				depot_queue( "p" .. -cost )
				depot_own( guid )
				success = true
			end
			send_inventory_event( success, controller )
			return success
		end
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

	local function drop_fail( reason )
		Engine.Exec( "set codx_depot_debug \"" .. string.gsub( tostring( reason ), "[\";]", " " ) .. "\"" )
		return nil
	end

	local function drop_pool( controller, crate_type )
		local depot = LUI.MPDepot
		local stream = depot and depot.SuppyDropLootStream and depot.SuppyDropLootStream[crate_type]
		local data = stream and depot.LootDropsData and depot.LootDropsData[stream]
		if not data or not LUI.MPLootDropsBase or type( LUI.MPLootDropsBase.GetGenericItemList ) ~= "function" then
			return drop_fail( "no loot stream for crate " .. tostring( crate_type ) .. ", base " .. tostring( LUI.MPLootDropsBase ) )
		end
		local ok, list = pcall( LUI.MPLootDropsBase.GetGenericItemList, nil, data.lootTableColName )
		if not ok or type( list ) ~= "table" then
			return drop_fail( "item list failed: " .. tostring( list ) )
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
			return drop_fail( "no GetSupplyDropPrice" )
		end
		local price = LUI.MPDepot.GetSupplyDropPrice( crate_type )
		local cost = price and tonumber( price.amount ) or 0
		if codx_depot.credits() < cost then
			return drop_fail( "not enough credits for " .. tostring( cost ) )
		end
		local pool = drop_pool( controller, crate_type )
		if not pool then
			return drop_fail( "no item pool" )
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
		for index = 1, depot_items_per_drop, 1 do
			local weights = ( rare_crate and index == 1 ) and depot_rare_weights or depot_rarity_weights
			local guid = pick( pool, weighted_rarity( weights ) )
			if guid then
				table.insert( result.items, guid )
				local key = depot_key( guid )
				if depot_owns( guid ) or seen[key] then
					local range = depot_salvage[loot_rarity( guid ) + 1] or depot_salvage[1]
					local amount = math.random( range[1], range[2] )
					table.insert( result.replacements, {
						item_index = #result.items,
						currency = {
							amount = amount
						}
					} )
					depot_queue( "p" .. amount )
				else
					seen[key] = true
					depot_own( guid )
				end
			end
		end
		if #result.items == 0 then
			return drop_fail( "no items picked" )
		end
		depot_queue( "c" .. -cost )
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
				Engine.Exec( "set codx_lua_error \"depot drop: " .. string.gsub( tostring( result ), "[\";]", " " ) .. "\"" )
			end
			return stock( controller, crate_type, transaction, ... )
		end
	end

	local function hook_help_popup()
		local module = package and package.loaded and package.loaded["LUI.mp_menus.OnboardingPopups"]
		if type( module ) ~= "table" then
			return false
		end
		local stock = rawget( module, "AddOnboardingDataChunk" )
		if type( stock ) ~= "function" or rawget( module, "codxNoCodPoints" ) ~= nil then
			return true
		end
		rawset( module, "AddOnboardingDataChunk", function ( container, params, ... )
			if params and params.data and params.data.imageKey == "depot_currency_cp" then
				return
			end
			return stock( container, params, ... )
		end )
		pcall( rawset, module, "codxNoCodPoints", true )
		return true
	end

	math.randomseed( Engine.GetTimeUTC and tonumber( Engine.GetTimeUTC() ) or 1 )
	hook_balance()
	hook_ownership()
	hook_crafting()
	hook_recent()
	hook_supply_drops()

	if not hook_help_popup() then
		local root = Engine.GetLuiRoot()
		if root and not root.codxDepotHelp then
			root.codxDepotHelp = true
			root:registerEventHandler( "codx_depot_help_poll", function ( element, event )
				if hook_help_popup() and element.codxDepotHelpTimer then
					element.codxDepotHelpTimer:close()
					element.codxDepotHelpTimer = nil
				end
			end )
			local timer = LUI.UITimer.new( 500, "codx_depot_help_poll" )
			timer.id = "codx_depot_help_timer"
			root.codxDepotHelpTimer = timer
			root:addElement( timer )
		end
	end

end
