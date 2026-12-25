do
  local TrueStats = Stats.TrueStats

  local WEAPON_ITEMS_MAX = 400

  function Stats.ResetWeaponXP(controller)
    local opened, buffer = pcall(function()
      local types = Enum.StorageFileType
      local storage = types.STORAGE_MP_STATS_ONLINE
      if Stats.IsMode("MODE_ZOMBIES") then
        storage = types.STORAGE_ZM_STATS_ONLINE
      elseif Stats.IsMode("MODE_CAMPAIGN") then
        storage = types.STORAGE_CP_STATS_ONLINE
      end
      return Engine.StorageGetBuffer(controller, storage)
    end)
    if not opened or not buffer then
      Stats.Report("weapon xp", "the stats cannot be read")
      return
    end
    local cleared = 0
    for item = 1, WEAPON_ITEMS_MAX do
      local known, group = pcall(Engine.GetItemGroup, item)
      if known and type(group) == "string" and string.sub(group, 1, 6) == "weapon" then
        local done = pcall(function()
          local entry = buffer.ItemStats[item].xp
          if entry:get() ~= 0 then
            TrueStats.mark(controller, "item:" .. tostring(item), entry:get(), 0)
            entry:set(0)
            cleared = cleared + 1
          end
        end)
        if not done then
          break
        end
      end
    end
    if cleared > 0 then
      Stats.SaveStats(controller)
    end
  end

  Stats.WEAPON_PRESTIGE_MAX = 2

  function Stats.SetWeaponPrestige(controller, value)
    if not Stats.IsMode("MODE_MULTIPLAYER") then
      return
    end
    local buffer = TrueStats.buffer(controller, Enum.eModes.MODE_MULTIPLAYER)
    if not buffer then
      Stats.Report("weapon prestige", "the stats cannot be read")
      return
    end
    local changed = 0
    local failure = nil
    for item = 1, WEAPON_ITEMS_MAX do
      local known, group = pcall(Engine.GetItemGroup, item)
      if known and type(group) == "string" and string.sub(group, 1, 6) == "weapon" then
        local done, problem = pcall(function()
          local entry = buffer.ItemStats[item].plevel
          local now = entry:get()
          if now ~= value then
            TrueStats.mark(controller, "wpl:" .. tostring(item), now, value)
            entry:set(value)
            changed = changed + 1
          end
        end)
        if not done then
          failure = problem
          break
        end
      end
    end
    if changed > 0 then
      Stats.SaveStats(controller)
    end
    if failure ~= nil then
      Stats.Report("weapon prestige", failure)
    end
  end

  local LOADOUT_ROOTS = { "cacLoadouts", "customMatchCacLoadouts", "leagueCacLoadouts" }
  local LOADOUT_CLASSES = 10
  local LOADOUT_ATTACHMENTS = 6

  local function AttachmentLevels(controller, weapon, attachment)
    local mode = Enum.eModes.MODE_MULTIPLAYER
    if Stats.IsMode("MODE_ZOMBIES") then
      mode = Enum.eModes.MODE_ZOMBIES
    elseif Stats.IsMode("MODE_CAMPAIGN") then
      mode = Enum.eModes.MODE_CAMPAIGN
    end
    local got_need, need = pcall(Engine.GetItemAttachmentRank, weapon, attachment, mode)
    local got_rank, rank = pcall(Engine.GetGunCurrentRank, controller, weapon, mode)
    return got_need and need or nil, got_rank and rank or nil
  end

  local function AttachmentLocked(controller, weapon, attachment, forced_rank)
    local need, rank = AttachmentLevels(controller, weapon, attachment)
    rank = forced_rank or rank
    return type(need) == "number" and type(rank) == "number" and need > rank + 1
  end

  function Stats.StripLockedAttachments(controller, forced_rank)
    local types = Enum.StorageFileType
    local mode = Stats.ModeTag()
    local sources = {}
    local function add_buffer(kind, roots, sets)
      if kind == nil then
        return
      end
      local opened, buffer = pcall(Engine.StorageGetBuffer, controller, kind)
      if not opened or buffer == nil then
        return
      end
      for _, root in ipairs(roots) do
        for set = 0, sets do
          local found, classes = pcall(function()
            local node = buffer[root]
            if sets > 0 then
              node = node[set]
            end
            return node.customclass
          end)
          if found and classes ~= nil then
            sources[#sources + 1] = classes
          elseif sets > 0 then
            break
          end
        end
      end
    end
    pcall(function()
      local root = CoD.perController[controller].cacRoot
      if root ~= nil and root.customclass ~= nil then
        sources[#sources + 1] = root.customclass
      end
    end)
    if mode == "zm" then
      add_buffer(types.STORAGE_ZM_LOADOUTS, { "cacLoadouts" }, 0)
      add_buffer(types.STORAGE_ZM_LOADOUTS_OFFLINE, { "cacLoadouts" }, 0)
    elseif mode == "cp" then
      add_buffer(types.STORAGE_CP_LOADOUTS, { "cacLoadouts" }, 0)
      add_buffer(types.STORAGE_CP_LOADOUTS_OFFLINE, { "cacLoadouts" }, 0)
    else
      add_buffer(types.STORAGE_MP_LOADOUTS, LOADOUT_ROOTS, 0)
      add_buffer(types.STORAGE_MP_LOADOUTS_OFFLINE, LOADOUT_ROOTS, 0)
      add_buffer(types.STORAGE_MP_CLASS_SETS, { "publicMatchClassSets", "customMatchClassSets", "leagueMatchClassSets" }, 9)
    end
    local stripped = 0
    for _, classes in ipairs(sources) do
      for class = 0, LOADOUT_CLASSES - 1 do
        for _, slot in ipairs({ "primary", "secondary" }) do
          pcall(function()
            local loadout = classes[class]
            local weapon = loadout[slot]:get()
            if type(weapon) ~= "number" or weapon <= 0 then
              return
            end
            for index = 1, LOADOUT_ATTACHMENTS do
              local entry = loadout[slot .. "attachment" .. index]
              if entry == nil then
                break
              end
              local attachment = entry:get()
              if type(attachment) == "number" and attachment > 0 then
                if AttachmentLocked(controller, weapon, attachment, forced_rank) then
                  entry:set(0)
                  stripped = stripped + 1
                end
              end
            end
          end)
        end
      end
    end
    if stripped > 0 then
      pcall(Engine.Exec, controller, "saveLoadout")
    end
  end
end
