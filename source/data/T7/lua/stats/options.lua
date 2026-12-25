do
  local StatsClock = Stats.StatsClock
  local TrueStats = Stats.TrueStats

  local function BuildOptions(controller)
    local optionsTable = {}

    local tag = Stats.ModeTag()
    local function Suffixed(base)
      return "cg_unlockall_" .. base .. "_" .. tag
    end

    local snap = StatsClock.snaps[controller]
    if snap == nil then
      snap = { prestige = Stats.CurrentPrestige(controller), rank = Stats.CurrentRank(controller), paragon = Stats.CurrentParagon(controller) }
      StatsClock.snaps[controller] = snap
    end
    local function refreshSnap(target)
      snap.prestige = Stats.CurrentPrestige(target)
      snap.rank = Stats.CurrentRank(target)
      snap.paragon = Stats.CurrentParagon(target)
    end

    if Stats.IsMode("MODE_MULTIPLAYER") then
      table.insert(optionsTable, Stats.Toggle(controller, CoDxText("CODX_STATS_UNLOCK_LOOT_MP"),
        CoDxText("CODX_STATS_UNLOCK_LOOT_MP_DESC"),
        "CoDxStats_unlock_loot_mp", Suffixed("loot")))
      table.insert(optionsTable, Stats.Toggle(controller, CoDxText("CODX_STATS_UNLOCK_PURCHASES"),
        CoDxText("CODX_STATS_UNLOCK_PURCHASES_DESC"),
        "CoDxStats_purchase_all", "cg_unlockall_purchases"))
      if Stats.CurrentPrestige(controller) >= 11 then
        local locked = CoD.OptionsUtility.CreateDvarSettings(controller, CoDxText("CODX_STATS_UNLOCK_CAC_SLOTS"),
          CoDxText("CODX_STATS_UNLOCK_CAC_SLOTS_DESC"), Stats.NameFor(controller, "CoDxStats_unlockall_cac_slots"),
          Stats.DvarFor(controller, "cg_unlockall_cac_slots"), { { option = "MENU_ENABLED", value = 1, default = true } }, nil, function() end)
        if type(locked) == "table" then
          locked.models = locked.models or {}
          locked.models.disabled = true
          locked.properties = locked.properties or {}
          locked.properties.revert = function() end
          table.insert(optionsTable, locked)
        end
      else
        table.insert(optionsTable, Stats.Toggle(controller, CoDxText("CODX_STATS_UNLOCK_CAC_SLOTS"),
          CoDxText("CODX_STATS_UNLOCK_CAC_SLOTS_DESC"),
          "CoDxStats_unlockall_cac_slots", "cg_unlockall_cac_slots"))
      end
    end

    if Stats.IsMode("MODE_ZOMBIES") then
      table.insert(optionsTable, Stats.Toggle(controller, CoDxText("CODX_STATS_UNLOCK_GUMS"),
        CoDxText("CODX_STATS_UNLOCK_GUMS_DESC"),
        "CoDxStats_unlock_loot_zm", Suffixed("loot")))
    end

    table.insert(optionsTable, Stats.Toggle(controller, CoDxText("CODX_STATS_MAX_WEAPONS"),
      CoDxText("CODX_STATS_MAX_WEAPONS_DESC"),
      "CoDxStats_max_weapons_" .. tag, Suffixed("attachments")))
    table.insert(optionsTable, Stats.Toggle(controller, CoDxText("CODX_STATS_UNLOCK_CAMOS"),
      CoDxText("CODX_STATS_UNLOCK_CAMOS_DESC"),
      "CoDxStats_unlockall_camos_" .. tag, Suffixed("camos")))
    table.insert(optionsTable, Stats.Toggle(controller, CoDxText("CODX_STATS_UNLOCK_RETICLES"),
      CoDxText("CODX_STATS_UNLOCK_RETICLES_DESC"),
      "CoDxStats_unlockall_reticles_" .. tag, Suffixed("reticles")))
    table.insert(optionsTable, Stats.Toggle(controller, CoDxText("CODX_STATS_UNLOCK_CARDS"),
      CoDxText("CODX_STATS_UNLOCK_CARDS_DESC"),
      "CoDxStats_unlockall_calling_cards_" .. tag, Suffixed("calling_cards")))

    if Stats.IsMode("MODE_MULTIPLAYER") then
      table.insert(optionsTable, Stats.Toggle(controller, CoDxText("CODX_STATS_UNLOCK_OUTFITS"),
        CoDxText("CODX_STATS_UNLOCK_OUTFITS_DESC"),
        "CoDxStats_unlockall_specialists_outfits", "cg_unlockall_specialists_outfits"))
    end

    if Stats.IsMode("MODE_MULTIPLAYER") then
      table.insert(optionsTable, {
        models = {
          name = CoDxText("MPUI_BM_CRYPTOKEYS"),
          desc = CoDxText("CODX_STATS_CRYPTOKEYS_DESC"),
          image = nil,
          optionsDatasource = Stats.CreateCurrencyDatasource(controller, "CoDxStats_cryptokeys", CoDxText("MPUI_BM_CRYPTOKEYS"),
            { "0", "10", "100", "1000", "10000", "99999" }, Stats.CurrentKeys, "codx_set_keys"),
        },
        properties = {
          revert = function() end,
        },
      })
    end

    if Stats.IsMode("MODE_ZOMBIES") then
      pcall(function()
        local stats = CoD.GetPlayerStats(controller).PlayerStatsList
        local done = true
        for _, stat in ipairs(Stats.EasterEggStats) do
          local value = stats[string.upper(stat)].StatValue:get()
          done = done and type(value) == "number" and value > 0
        end
        Engine.SetDvar("all_ee_completed", done and 1 or 0)
      end)
      table.insert(optionsTable, Stats.Toggle(controller, CoDxText("CODX_STATS_EASTER_EGGS"),
        CoDxText("CODX_STATS_EASTER_EGGS_DESC"),
        "CoDxStats_complete_ee", "all_ee_completed"))

      table.insert(optionsTable, {
        models = {
          name = CoDxText("ZMUI_BGB_TOKEN_AWARD_NOTIFICATION_TITLE"),
          desc = CoDxText("CODX_STATS_LIQUID_DIVINIUM_DESC"),
          image = nil,
          optionsDatasource = Stats.CreateCurrencyDatasource(controller, "CoDxStats_liquid_divinium", CoDxText("ZMUI_BGB_TOKEN_AWARD_NOTIFICATION_TITLE"),
            { "0", "100", "1000", "10000", "99999" }, Stats.CurrentVials, "codx_set_vials"),
        },
        properties = {
          revert = function() end,
        },
      })

      table.insert(optionsTable, {
        models = {
          name = CoDxText("CODX_STATS_DISTILLS"),
          desc = CoDxText("CODX_STATS_DISTILLS_DESC"),
          image = nil,
          optionsDatasource = Stats.CreateCurrencyDatasource(controller, "CoDxStats_distills", CoDxText("CODX_STATS_DISTILLS"),
            { "0", "100", "1000", "10000", "99999" }, Stats.CurrentDistills, "codx_set_distills"),
        },
        properties = {
          revert = function() end,
        },
      })
    end

    local rankSetup = { base = 55, extra = 55600, normal = "gamedata/tables/mp/mp_ranktable.csv", paragon = "gamedata/tables/mp/mp_paragonranktable.csv" }
    if Stats.IsMode("MODE_ZOMBIES") then
      rankSetup = { base = 35, extra = 54244, normal = "gamedata/tables/zm/zm_ranktable.csv", paragon = "gamedata/tables/zm/zm_paragonranktable.csv" }
    elseif Stats.IsMode("MODE_CAMPAIGN") then
      rankSetup = { base = 20, extra = 0, normal = "gamedata/tables/cp/cp_ranktable.csv", paragon = nil }
    elseif not Stats.IsMode("MODE_MULTIPLAYER") then
      return optionsTable
    end
    rankSetup.steps = {}
    for level = 1, rankSetup.base do
      table.insert(rankSetup.steps, level)
    end
    if rankSetup.paragon ~= nil then
      for level = 100, 1000, 100 do
        table.insert(rankSetup.steps, level)
      end
    end

    local function shownLevel()
      if rankSetup.paragon ~= nil and snap.prestige == 11 then
        return snap.paragon + rankSetup.base + 1
      end
      return snap.rank + 1
    end

    local function rankList()
      local current = shownLevel()
      local levels = {}
      local listed = false
      for _, level in ipairs(rankSetup.steps) do
        table.insert(levels, level)
        listed = listed or level == current
      end
      if not listed then
        table.insert(levels, current)
        table.sort(levels)
      end
      local objs = {}
      for _, level in ipairs(levels) do
        table.insert(objs, {
          name = level,
          value = level - 1,
          default = level == current,
          title = CoDxText("CODX_STATS_RANK_LEVEL"),
          desc = level ~= current and "" or CoDxText("CODX_STATS_CURRENT_RANK"),
        })
      end
      return objs, current - 1
    end

    local function prestigeList()
      local current = snap.prestige
      local values = {}
      local top = 15
      local campaign = Stats.IsMode("MODE_CAMPAIGN")
      if campaign then
        top = 16
      elseif Stats.IsMode("MODE_ZOMBIES") or Stats.IsMode("MODE_MULTIPLAYER") then
        top = 12
      end
      for value = 0, top do
        table.insert(values, value)
      end
      local listed = false
      for _, value in ipairs(values) do
        listed = listed or value == current
      end
      if not listed and current >= 0 and current <= values[#values] then
        table.insert(values, current)
        table.sort(values)
      end
      local objs = {}
      for _, i in ipairs(values) do
        table.insert(objs, {
          name = i == 0 and CoDxText("MENU_NONE") or i == 11 and CoDxText("CODX_STATS_MASTER") or i,
          value = i,
          default = i == current,
          title = CoDxText("CODX_STATS_PRESTIGE"),
          desc = "",
        })
      end
      return objs, current
    end

    local function setPrestige(target, newPrestige)
      if newPrestige >= 11 and not Stats.IsMode("MODE_CAMPAIGN") then
        Engine.ExecNow(target, "PrestigeStatsMaster " .. tostring(Stats.CurrentMode()))
      end
      Engine.ExecNow(target, "statSetByName plevel " .. newPrestige)
      Engine.ExecNow(target, "statSetByName hasprestiged " .. (newPrestige > 0 and 1 or 0))
      Stats.Tell("prestige set to " .. tostring(newPrestige))
    end

    local function setNormalRank(target, level)
      local xp = tonumber(Engine.TableLookupGetColumnValueForRow(rankSetup.normal, level, 7)) or 0
      if level == rankSetup.base then
        xp = xp + rankSetup.extra
      end
      Engine.ExecNow(target, "statSetByName rank " .. level - 1)
      Engine.ExecNow(target, "statSetByName rankxp " .. xp)
    end

    table.insert(optionsTable, {
      models = {
        name = CoDxText("CODX_STATS_PRESTIGE"),
        desc = "",
        image = nil,
        optionsDatasource = Stats.CreateLiveDatasource(controller, "CoDxStats_rank_prestige", prestigeList, false,
          function(element, choice, target)
            UpdateInfoModels(choice)
            if choice.value == snap.prestige then
              return
            end
            if not Stats.StatsSettled(element) then
              return
            end
            TrueStats.track(target, TrueStats.fields(), function()
              setPrestige(target, choice.value)
            end)
            Stats.SaveStats(target)
            refreshSnap(target)
            StatsClock.relist = true
          end),
      },
      properties = {
        revert = function() end,
      },
    })

    table.insert(optionsTable, {
      models = {
        name = CoDxText("CODX_STATS_RANK_LEVEL"),
        desc = "",
        image = nil,
        optionsDatasource = Stats.CreateLiveDatasource(controller, "CoDxStats_rank_level", rankList, false,
          function(element, choice, target)
            UpdateInfoModels(choice)
            local level = choice.value + 1
            local before = shownLevel()
            if level == before then
              return
            end
            if not Stats.StatsSettled(element) then
              return
            end
            local prestige = Stats.CurrentPrestige(target)
            TrueStats.track(target, TrueStats.fields(), function()
              if level <= rankSetup.base or rankSetup.paragon == nil then
                setNormalRank(target, level)
                Engine.ExecNow(target, "statSetByName paragon_rank 0")
                Engine.ExecNow(target, "statSetByName paragon_rankxp 0")
                local tokens = rawget(_G, "CoDxTokens")
                if Stats.IsMode("MODE_MULTIPLAYER") and tokens ~= nil then
                  if prestige == 0 then
                    tokens.set(target, math.min(level, 55))
                  elseif level > before then
                    tokens.add(target, level - before)
                  end
                end
              else
                if Stats.CurrentRank(target) < rankSetup.base - 1 then
                  setNormalRank(target, rankSetup.base)
                end
                if prestige ~= 11 then
                  setPrestige(target, 11)
                end
                local xp = tonumber(Engine.TableLookupGetColumnValueForRow(rankSetup.paragon, level - rankSetup.base, 7)) or 0
                if level == 1000 then
                  xp = xp + rankSetup.extra
                end
                Engine.ExecNow(target, "statSetByName paragon_rank " .. level - rankSetup.base - 1)
                Engine.ExecNow(target, "statSetByName paragon_rankxp " .. xp)
              end
            end)
            Stats.SaveStats(target)
            refreshSnap(target)
            if snap.prestige ~= prestige then
              StatsClock.relist = true
            end
          end),
      },
      properties = {
        revert = function() end,
      },
    })

    return optionsTable
  end

  for owner = 0, 1 do
    local settingsName = Stats.NameFor(owner, "CoDxStatsSettings")
    DataSources[settingsName] = DataSourceHelpers.ListSetup(settingsName, function(controller)
      local ok, result = pcall(BuildOptions, owner)
      if ok then
        return result
      end
      Stats.Report("stats options", result)
      return {}
    end)
  end

  do
    local function maxSetup()
      if Stats.IsMode("MODE_ZOMBIES") then
        return { tag = "zm", base = 35, extra = 54244, prestige = 10, normal = "gamedata/tables/zm/zm_ranktable.csv" }
      elseif Stats.IsMode("MODE_CAMPAIGN") then
        return { tag = "cp", base = 20, extra = 0, prestige = 0, normal = "gamedata/tables/cp/cp_ranktable.csv" }
      elseif Stats.IsMode("MODE_MULTIPLAYER") then
        return { tag = "mp", base = 55, extra = 55600, prestige = 10, normal = "gamedata/tables/mp/mp_ranktable.csv" }
      end
      return nil
    end

    local function maxOut(target, setup)
      TrueStats.track(target, TrueStats.fields(), function()
        Engine.ExecNow(target, "statSetByName plevel " .. setup.prestige)
        Engine.ExecNow(target, "statSetByName hasprestiged " .. (setup.prestige > 0 and 1 or 0))
        local xp = tonumber(Engine.TableLookupGetColumnValueForRow(setup.normal, setup.base, 7)) or 0
        Engine.ExecNow(target, "statSetByName rank " .. setup.base - 1)
        Engine.ExecNow(target, "statSetByName rankxp " .. xp + setup.extra)
        Engine.ExecNow(target, "statSetByName paragon_rank 0")
        Engine.ExecNow(target, "statSetByName paragon_rankxp 0")
      end)
      Stats.SaveStats(target)
      Stats.Tell(setup.tag .. " prestige " .. setup.prestige .. " and level " .. setup.base .. " set")
    end

    local function maxPoll()
      local setup = maxSetup()
      if setup == nil then
        return
      end
      local name = "codx_stats_max_" .. setup.tag
      local target = tonumber(Engine.DvarString(nil, name))
      if target == nil or target < 0 then
        return
      end
      Engine.SetDvar(name, "-1")
      maxOut(target, setup)
    end

    local roots = LUI.roots
    local root = type(roots) == "table" and roots.UIRoot0 or nil
    if root ~= nil and root.codxStatsMax == nil and LUI.UITimer ~= nil and type(LUI.UITimer.newElementTimer) == "function" then
      root.codxStatsMax = true
      root:addElement(LUI.UITimer.newElementTimer(500, false, function()
        local ok, err = pcall(maxPoll)
        if not ok then
          Stats.Report("unlockall", err)
        end
      end))
    end
  end
end
