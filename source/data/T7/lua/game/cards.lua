do
  function Game.cards_flag(controller, tag)
    local name = "cg_unlockall_calling_cards_" .. tag
    if type(controller) == "number" and controller > 0 then
      name = name .. "_p" .. tostring(controller)
    end
    local ok, value = pcall(engine.DvarInt, nil, name)
    return ok and value ~= nil and value ~= 0
  end

  local function cards_tag(mode)
    local modes = rawget(_G, "Enum") and Enum.eModes
    if type(modes) ~= "table" or mode == nil then
      return nil
    end
    if mode == modes.MODE_CAMPAIGN then
      return "cp"
    end
    if mode == modes.MODE_MULTIPLAYER then
      return "mp"
    end
    if mode == modes.MODE_ZOMBIES then
      return "zm"
    end
    return nil
  end

  local function loot_flag(controller)
    local name = "cg_unlockall_loot_mp"
    if type(controller) == "number" and controller > 0 then
      name = name .. "_p" .. tostring(controller)
    end
    local ok, value = pcall(engine.DvarInt, nil, name)
    return ok and value ~= nil and value ~= 0
  end

  function Game.cards_unlocked(controller, mode)
    local tag = cards_tag(mode)
    if tag == nil then
      local ok, current = pcall(engine.CurrentSessionMode)
      if ok then
        tag = cards_tag(current)
      end
    end
    if tag ~= nil then
      return Game.cards_flag(controller, tag)
    end
    return false
  end

  function Game.lock_is_set(value)
    return value == true or (type(value) == "number" and value ~= 0)
  end

  local card_ids_max = 800
  local card_sets = rawget(_G, "CoDxCardSets")
  if card_sets == nil then
    card_sets = { cp = {}, mp = {}, zm = {} }
    rawset(_G, "CoDxCardSets", card_sets)
  end
  local card_nibbles = "0123456789ABCDEF"
  local card_weights = { 1, 2, 4, 8 }

  local function cards_publish(tag)
    local set = card_sets[tag]
    local digits = {}
    for nibble = 0, card_ids_max / 4 - 1 do
      local value = 0
      for bit = 1, 4 do
        if set[nibble * 4 + bit - 1] then
          value = value + card_weights[bit]
        end
      end
      digits[#digits + 1] = string.sub(card_nibbles, value + 1, value + 1)
    end
    engine.SetDvar("codx_cards_" .. tag, table.concat(digits))
  end

  local function cards_collect(tag, info)
    if tag == nil or type(info) ~= "table" then
      return
    end
    local set = card_sets[tag]
    local added = false
    for _, entry in ipairs(info) do
      if type(entry) == "table" then
        local id = entry.imageID or entry.backgroundID or entry.backgroundId
        if type(id) == "number" and id >= 0 and id < card_ids_max and not set[id] then
          set[id] = true
          added = true
        end
      end
    end
    if added then
      cards_publish(tag)
    end
  end

  local function cards_clear(info)
    if type(info) ~= "table" then
      return
    end
    local function visit(entry)
      if type(entry) == "table" and Game.lock_is_set(entry.isLocked) then
        entry.isLocked = type(entry.isLocked) == "number" and 0 or false
      end
    end
    visit(info)
    for _, entry in ipairs(info) do
      visit(entry)
    end
  end

  function Game.cards_install()
    if rawget(_G, "CoDxCards") ~= nil then
      return
    end
    rawset(_G, "CoDxCards", true)
    for _, name in ipairs({ "GetChallengeInfoForImages", "GetChallengeInfoByEmblemOrBackingId", "GetChallengeInfoByBackingId" }) do
      local original = engine[name]
      if type(original) == "function" then
        rawset(engine, name, function(controller, ...)
          local info = original(controller, ...)
          local mode_known = nil
          if name == "GetChallengeInfoForImages" then
            mode_known = select(2, ...)
          end
          if name == "GetChallengeInfoForImages" and rawget(_G, "CoDxBMContext") ~= true then
            local tag = cards_tag(mode_known)
            if tag == nil then
              local ok, current = pcall(engine.CurrentSessionMode)
              if ok then
                tag = cards_tag(current)
              end
            end
            pcall(cards_collect, tag, info)
          end
          if Game.cards_unlocked(controller, mode_known) and (rawget(_G, "CoDxBMContext") ~= true or loot_flag(controller)) then
            pcall(cards_clear, info)
          end
          return info
        end)
      end
    end
  end

  local function own_card(controller)
    local name = "codx_card"
    if type(controller) == "number" and controller > 0 then
      name = name .. "_p" .. tostring(controller)
    end
    local ok, value = pcall(engine.DvarInt, nil, name)
    if ok and type(value) == "number" and value >= 0 then
      return value
    end
    return nil
  end

  local function local_player_of(xuid)
    if xuid == nil then
      return nil
    end
    local wanted = tostring(xuid)
    for player = 0, 1 do
      local ok, own = pcall(engine.GetXUID64, player)
      if ok and own ~= nil and tostring(own) == wanted then
        return player
      end
    end
    return nil
  end

  function Game.own_card_install()
    local original = rawget(_G, "GetPlayerBackground")
    if type(original) ~= "function" or rawget(_G, "CoDxOwnCard") == original then
      return
    end
    local wrapped = function(controller, xuid, ...)
      local player = local_player_of(xuid)
      if player == nil then
        player = controller
      end
      local card = own_card(player)
      local validate = rawget(_G, "ValidateEmblemBackground")
      if card ~= nil and type(validate) == "function" then
        return validate(player, card)
      end
      return original(controller, xuid, ...)
    end
    rawset(_G, "GetPlayerBackground", wrapped)
    rawset(_G, "CoDxOwnCard", wrapped)
  end

  function Game.cards_prime()
    local state = rawget(_G, "CoDxCardPrime")
    if state == nil then
      state = { runs = 0, done = false }
      rawset(_G, "CoDxCardPrime", state)
    end
    if state.done then
      return
    end
    state.runs = state.runs + 1
    if state.runs % 20 ~= 1 then
      return
    end
    local modes = rawget(_G, "Enum") and Enum.eModes
    if type(modes) ~= "table" or engine.GetCurrentMap() ~= "core_frontend" then
      return
    end
    local all = true
    for _, pair in ipairs({ { "cp", modes.MODE_CAMPAIGN }, { "mp", modes.MODE_MULTIPLAYER }, { "zm", modes.MODE_ZOMBIES } }) do
      if next(card_sets[pair[1]]) == nil then
        pcall(engine.GetChallengeInfoForImages, 0, nil, pair[2])
      end
      if next(card_sets[pair[1]]) == nil then
        all = false
      end
    end
    state.done = all
  end

  local function special_card_item(item)
    local cod = rawget(_G, "CoD")
    local utility = type(cod) == "table" and cod.BlackMarketUtility or nil
    local cards = type(utility) == "table" and utility.SpecialCallingCards or nil
    if type(cards) ~= "table" then
      return false
    end
    for _, card in ipairs(cards) do
      if type(card) == "table" and card.itemId == item then
        return true
      end
    end
    return false
  end

  function Game.inventory_install()
    if rawget(_G, "CoDxInventory") ~= nil then
      return
    end
    local original = engine.GetInventoryItemQuantity
    if type(original) ~= "function" then
      return
    end
    rawset(_G, "CoDxInventory", true)
    rawset(engine, "GetInventoryItemQuantity", function(controller, item, ...)
      local quantity = original(controller, item, ...)
      if rawget(_G, "CoDxDefaultTab") == true and (quantity == nil or quantity == 0) then
        local ok, special = pcall(special_card_item, item)
        if ok and special then
          return 1
        end
      end
      return quantity
    end)
  end

  function Game.default_emblems_install()
    local function wrap_default_emblems()
      if type(rawget(_G, "CoD")) ~= "table" or type(CoD.CraftUtility) ~= "table" then
        return
      end
      local craft = CoD.CraftUtility
      local emblems = type(craft) == "table" and craft.Emblems or nil
      if type(emblems) ~= "table" or type(emblems.GetTotalAllowedEmblems) ~= "function" or emblems.codxDefault == true then
        return
      end
      emblems.codxDefault = true
      local total_of = emblems.GetTotalAllowedEmblems
      emblems.GetTotalAllowedEmblems = function(controller, storage, ...)
        local total = total_of(controller, storage, ...)
        if type(total) ~= "number" or Enum == nil or Enum.StorageFileType == nil or storage ~= Enum.StorageFileType.STORAGE_DEFAULT_EMBLEMS then
          return total
        end
        local slot = Engine.DvarInt(nil, "codx_default_emblem_slot")
        local stock = Engine.DvarInt(nil, "codx_default_emblem_stock")
        if type(slot) ~= "number" or slot <= 0 or slot ~= stock or total ~= stock then
          return total
        end
        local ok, err = pcall(function()
          local entry = craft.GetDDLRoot(controller, storage).emblemList[slot]
          entry.isUsed:set(1)
          entry.readOnly:set(1)
          entry.emblemName:set("CODX")
          local list = craft.GetDDLRoot(controller, storage).emblemList
          local highest = nil
          for index = 0, stock - 1 do
            local value = list[index].sortIndex:get()
            if type(value) == "number" and (highest == nil or value > highest) then
              highest = value
            end
          end
          if highest ~= nil then
            entry.sortIndex:set(highest + 1)
          end
        end)
        if not ok then
          warn_once("default emblem " .. tostring(err), "emblems: the CoD-x emblem could not be listed: " .. tostring(err))
          return total
        end
        return total + 1
      end
    end
    local ok, err = pcall(wrap_default_emblems)
    if not ok then
      warn_once("default emblem wrap " .. tostring(err), "emblems: the Default emblem list could not be wrapped: " .. tostring(err))
    end
  end
end
