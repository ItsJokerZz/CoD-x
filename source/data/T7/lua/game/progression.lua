do
  Game.credit_every = 150
  Game.credit_min_seconds = 20
  Game.xp_per_score = { mp = 1.0, zm = 0.1 }
  local rank_tables = { mp = "gamedata/tables/mp/mp_ranktable.csv", zm = "gamedata/tables/zm/zm_ranktable.csv" }
  Game.rank_cap = { mp = 54, zm = 34 }

  function Game.rank_xp(kind, rank, column)
    return tonumber(engine.TableLookup(0, rank_tables[kind], 0, rank, column))
  end

  function Game.token_count(controller, category)
    local ok, value = pcall(engine.GetCurrentTokens, controller, category or "weapon_smg", Enum.eModes.MODE_MULTIPLAYER)
    if ok and type(value) == "number" then
      return value
    end
    return nil
  end

  local function token_buffer(controller)
    local ok, buffer = pcall(function()
      return engine.StorageGetBuffer(controller, CoD.CraftUtility.Gunsmith.GetStatsStorageType(Enum.eModes.MODE_MULTIPLAYER))
    end)
    if ok then
      return buffer
    end
    return nil
  end

  function Game.token_add(controller, count)
    if type(count) ~= "number" or count <= 0 then
      return
    end
    local buffer = token_buffer(controller)
    local before = Game.token_count(controller)
    if not buffer or before == nil then
      return
    end
    local first, last = 0, 15
    local known = rawget(_G, "CoDxTokenSlot")
    if known ~= nil then
      first, last = known, known
    end
    for index = first, last do
      local entry = nil
      pcall(function()
        entry = buffer.unlocks[index]
      end)
      local old = nil
      if entry ~= nil then
        pcall(function()
          old = entry:get()
        end)
      end
      if type(old) == "number" then
        pcall(function()
          entry:set(old + count)
        end)
        local after = Game.token_count(controller)
        if after ~= nil and after > before then
          rawset(_G, "CoDxTokenSlot", index)
          return
        end
        pcall(function()
          entry:set(old)
        end)
      end
    end
  end

  local function token_slots(buffer)
    local slots = {}
    for index = 0, 15 do
      local entry = nil
      local value = nil
      pcall(function()
        entry = buffer.unlocks[index]
        value = entry:get()
      end)
      if type(value) == "number" then
        slots[#slots + 1] = { entry = entry, value = value }
      end
    end
    return slots
  end

  local function token_set_total(controller, total)
    local buffer = token_buffer(controller)
    local available = Game.token_count(controller)
    if not buffer or available == nil then
      return
    end
    local slots = token_slots(buffer)
    if #slots == 0 then
      return
    end
    local sum = 0
    for _, slot in ipairs(slots) do
      sum = sum + slot.value
    end
    local spent = math.max(sum - available, 0)
    local wanted = math.max(total, spent)
    if wanted == sum then
      return
    end
    if wanted > sum then
      Game.token_add(controller, wanted - sum)
      return
    end
    local excess = sum - wanted
    for position = #slots, 1, -1 do
      local slot = slots[position]
      local take = math.min(slot.value, excess)
      if take > 0 then
        pcall(function()
          slot.entry:set(slot.value - take)
        end)
        excess = excess - take
      end
      if excess <= 0 then
        break
      end
    end
  end

  rawset(_G, "CoDxTokens", { add = Game.token_add, set = token_set_total })

  local cac_unlock_rank = 3

  local function cac_locked(controller)
    if engine.CurrentSessionMode() ~= Enum.eModes.MODE_MULTIPLAYER then
      return false
    end
    local progression = rawget(_G, "IsProgressionEnabled")
    if type(progression) ~= "function" then
      return false
    end
    local counted, enabled = pcall(progression, controller)
    if not counted or enabled ~= true then
      return false
    end
    local ok, locked = pcall(function()
      local stats = CoD.GetPlayerStats(controller).PlayerStatsList
      local prestige = stats.PLEVEL.StatValue:get()
      local rank = stats.RANK.StatValue:get()
      return type(prestige) == "number" and type(rank) == "number" and prestige == 0 and rank < cac_unlock_rank
    end)
    return ok and locked == true
  end

  rawset(_G, "CoDxCacLocked", cac_locked)

  function Game.cac_wrap()
    local original = rawget(_G, "CustomClassesEnabled")
    if type(original) ~= "function" or original == rawget(_G, "CoDxCustomClassWrapped") then
      return
    end
    local wrapped = function(controller, ...)
      if cac_locked(controller or 0) then
        return false
      end
      return original(controller, ...)
    end
    rawset(_G, "CoDxCustomClassWrapped", wrapped)
    rawset(_G, "CustomClassesEnabled", wrapped)
  end
end
