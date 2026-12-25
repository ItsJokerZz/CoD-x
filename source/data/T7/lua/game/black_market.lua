do
  local CHAMPIONS_CARD = 711

  local function backgrounds_extend(controller, list)
    local seen = {}
    local index = 1
    local champions = engine.Localize("EM_BACK_CWL_DEFAULT")
    local cloverdrive = engine.Localize("EM_BACK_MP_CLOVER_4")
    local function champion(entry)
      return type(entry) == "table" and type(entry.description) == "string" and (entry.description == "EM_BACK_CWL_DEFAULT" or engine.Localize(entry.description) == champions)
    end
    local function repeated(entry)
      return type(entry) == "table" and type(entry.description) == "string" and (entry.description == "EM_BACK_MP_CLOVER_4" or engine.Localize(entry.description) == cloverdrive)
    end
    while index <= #list do
      local entry = list[index]
      if repeated(entry) or (champion(entry) and entry.id ~= CHAMPIONS_CARD) then
        table.remove(list, index)
      else
        if type(entry) == "table" then
          if entry.id ~= nil then
            seen[entry.id] = true
          end
          if Game.lock_is_set(entry.isBGLocked) then
            entry.isBGLocked = false
          end
        end
        index = index + 1
      end
    end
    if not seen[0] then
      table.insert(list, 1, { id = 0, description = "EM_BG_DEFAULT", isContractBg = false, isBGLocked = false })
    end
    rawset(_G, "CoDxDefaultTab", true)
  end

  function Game.black_market_install()
    local bm = type(rawget(_G, "CoD")) == "table" and rawget(_G, "CoD").BlackMarketUtility or nil
    local overrides = type(bm) == "table" and bm.LootItemImageOverride or nil
    if type(overrides) == "table" and overrides.mtl_t7_camo_summertime_wpn == nil then
      overrides.mtl_t7_camo_summertime_wpn = "t7_icon_blackmarket_promo_watermelon_small"
    end
    if rawget(_G, "CoDxBlackMarketSets") ~= nil then
      return
    end
    local cod = rawget(_G, "CoD")
    local utility = type(cod) == "table" and cod.BlackMarketUtility or nil
    local original = type(utility) == "table" and utility.BuildCallingCardSets or nil
    if type(original) ~= "function" then
      return
    end
    local installed = pcall(rawset, utility, "BuildCallingCardSets", function(...)
      rawset(_G, "CoDxBMContext", true)
      local ok, first, second = pcall(original, ...)
      rawset(_G, "CoDxBMContext", false)
      if not ok then
        error(first, 0)
      end
      return first, second
    end)
    if installed then
      rawset(_G, "CoDxBlackMarketSets", true)
    end
  end

  function Game.backgrounds_install()
    if rawget(_G, "CoDxBackgrounds") ~= nil then
      return
    end
    local original = engine.GetBackgroundsForCategoryName
    if type(original) ~= "function" then
      return
    end
    rawset(_G, "CoDxBackgrounds", true)
    rawset(engine, "GetBackgroundsForCategoryName", function(controller, name, ...)
      local list = original(controller, name, ...)
      if type(name) == "string" and string.lower(name) == "default" and type(list) == "table" then
        local ok, err = pcall(backgrounds_extend, controller, list)
        if not ok then
          warn("calling cards: opening the Default tab failed: " .. tostring(err))
        end
      end
      return list
    end)
  end
end
