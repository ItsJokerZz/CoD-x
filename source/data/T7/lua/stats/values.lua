do
  function Stats.CurrentPrestige(controller)
    local ok, value = pcall(CoD.PrestigeUtility.GetCurrentPLevel, controller, Stats.CurrentMode())
    if ok and type(value) == "number" then
      return value
    end
    return 0
  end

  function Stats.CurrentRank(controller)
    local ok, value = pcall(CoD.BlackMarketUtility.GetCurrentRank, controller)
    if ok and type(value) == "number" then
      return value
    end
    return 0
  end

  function Stats.CurrentParagon(controller)
    local ok, value = pcall(function()
      return CoD.GetPlayerStats(controller).PlayerStatsList.PARAGON_RANK.StatValue:get()
    end)
    if ok and type(value) == "number" then
      return value
    end
    return 0
  end

  local function Published(controller, name)
    local ok, value = pcall(Engine.DvarInt, nil, Stats.NameFor(controller, name))
    if ok and type(value) == "number" and value >= 0 then
      return math.floor(value)
    end
    return nil
  end

  function Stats.CurrentKeys(controller)
    local saved = Published(controller, "codx_keys_now")
    if saved ~= nil then
      return saved
    end
    local ok, value = pcall(CoD.BlackMarketUtility.GetCryptoKeyCount, controller)
    if ok and type(value) == "number" then
      return math.floor(value)
    end
    return 0
  end

  function Stats.CurrentDistills(controller)
    local saved = Published(controller, "codx_distills_now")
    if saved ~= nil then
      return saved
    end
    return 0
  end

  function Stats.CurrentVials(controller)
    local saved = Published(controller, "codx_vials_now")
    if saved ~= nil then
      return saved
    end
    local ok, value = pcall(Engine.GetZMVials, controller)
    if ok and type(value) == "number" then
      return math.floor(value)
    end
    return 0
  end
end
