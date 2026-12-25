do
  local function mode_kind()
    local mode = engine.CurrentSessionMode()
    if mode == Enum.eModes.MODE_MULTIPLAYER then
      return "mp", mode
    elseif mode == Enum.eModes.MODE_ZOMBIES then
      return "zm", mode
    end
    return nil, mode
  end

  local function stats_storage(mode)
    local types = Enum.StorageFileType
    local modes = Enum.eModes
    if mode == modes.MODE_ZOMBIES then
      return types.STORAGE_ZM_STATS_ONLINE
    end
    if mode == modes.MODE_CAMPAIGN then
      return types.STORAGE_CP_STATS_ONLINE
    end
    return types.STORAGE_MP_STATS_ONLINE
  end

  local function rank_apply(kind, mode, reported)
    local plevel = Game.read_stat(0, "PLEVEL")
    local rank = Game.read_stat(0, "RANK")
    local xp = Game.read_stat(0, "RANKXP")
    if type(rank) ~= "number" or type(xp) ~= "number" or type(reported) ~= "number" then
      return
    end
    if plevel == 11 or rank >= Game.rank_cap[kind] then
      return
    end
    local target = reported
    if reported - 1 > rank then
      target = reported - 1
    end
    if target <= rank then
      return
    end
    if target > Game.rank_cap[kind] then
      target = Game.rank_cap[kind]
    end
    local start = Game.rank_xp(kind, target, 2)
    if start == nil then
      return
    end
    local new_xp = math.max(xp, start)
    Game.stat_set("rank", target)
    Game.stat_set("rankxp", new_xp)
    if kind == "mp" then
      Game.token_add(0, target - rank)
    end
    engine.Exec(0, "saveStats " .. tostring(mode))
  end

  local function gun_index(controller, item)
    local utility = CoD.CACUtility
    local tries = {
      function() return utility.GetGunLevelWeaponIndex(item) end,
      function() return utility.GetGunLevelWeaponIndex(item, controller) end,
      function() return utility.GetGunLevelWeaponIndex(controller, item) end
    }
    for _, attempt in ipairs(tries) do
      local ok, value = pcall(attempt)
      if ok and type(value) == "number" and value ~= utility.EmptyItemIndex then
        return value
      end
    end
    return item
  end

  local function gun_apply(controller, mode, item)
    if type(item) ~= "number" then
      return
    end
    local gun = gun_index(controller, item)
    local ok, buffer = pcall(function()
      return engine.StorageGetBuffer(controller, stats_storage(mode))
    end)
    if not ok or not buffer then
      return
    end
    local entry = buffer.ItemStats[gun].xp
    local before = entry:get()
    local level = engine.GetGunCurrentRank(controller, gun, mode)
    if type(before) ~= "number" or type(level) ~= "number" then
      return
    end
    local target = level + 1
    local function level_at(xp)
      entry:set(xp)
      return engine.GetGunCurrentRank(controller, gun, mode)
    end
    local high = math.max(before, 1) * 2 + 1000
    local doubled = 0
    while level_at(high) < target and doubled < 40 do
      high = high * 2
      doubled = doubled + 1
    end
    if level_at(high) < target then
      entry:set(before)
      return
    end
    local low = before
    while low < high do
      local mid = math.floor((low + high) / 2)
      if level_at(mid) >= target then
        high = mid
      else
        low = mid + 1
      end
    end
    entry:set(high)
    engine.Exec(0, "saveStats " .. tostring(mode))
  end

  local function on_notify(controller, model)
    local ok, err = pcall(function()
      local name = engine.GetModelValue(model)
      local data = CoD.GetScriptNotifyData(model)
      local kind, mode = mode_kind()
      if name == "show_outcome" and controller == 0 then
        engine.SetDvar("codx_ended", "1")
      end
      if kind == nil or controller ~= 0 or type(data) ~= "table" or Game.dvar_number("codx_patched") > 0 then
        return
      end
      if name == "rank_up" then
        rank_apply(kind, mode, tonumber(data[1]))
      elseif name == "gun_level_complete" then
        gun_apply(controller, mode, tonumber(data[2]))
      end
    end)
    if not ok then
      warn("notify failed: " .. tostring(err))
    end
  end

  function Game.notify_install()
    if rawget(_G, "CoDxNotify") ~= nil then
      return
    end
    local lui = rawget(_G, "LUI")
    if type(lui) ~= "table" or type(lui.UIElement) ~= "table" or type(lui.UIElement.new) ~= "function" then
      return
    end
    local ok, element = pcall(lui.UIElement.new)
    if not ok or element == nil then
      rawset(_G, "CoDxNotify", false)
      warn("notify: the listener element could not be created: " .. tostring(element))
      return
    end
    rawset(_G, "CoDxNotify", { element = element })
    for controller = 0, 1 do
      local linked, problem = pcall(function()
        element:subscribeToGlobalModel(controller, "PerController", "scriptNotify", function(model)
          on_notify(controller, model)
        end)
      end)
      if not linked then
        warn("notify: the listener for controller " .. tostring(controller) .. " failed: " .. tostring(problem))
      end
    end
  end
end
