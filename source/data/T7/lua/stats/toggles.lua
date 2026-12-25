do
  local StatsClock = Stats.StatsClock
  local TrueStats = Stats.TrueStats

  Stats.EasterEggStats = {
    "darkops_zod_ee",
    "darkops_zod_super_ee",
    "darkops_factory_ee",
    "darkops_factory_super_ee",
    "darkops_castle_ee",
    "darkops_castle_super_ee",
    "darkops_island_ee",
    "darkops_island_super_ee",
    "darkops_stalingrad_ee",
    "darkops_stalingrad_super_ee",
    "darkops_genesis_ee",
    "darkops_genesis_super_ee",
  }

  local function UpdateDvar(element, choice, target, dvarName)
    local newValue = choice.value
    local oldValue = StatsClock.toggles[dvarName]
    if oldValue == nil then
      oldValue = Engine.DvarInt(nil, dvarName)
    end
    UpdateInfoModels(choice)
    if newValue == oldValue then
      return
    end
    if dvarName == "cg_unlockall_cac_slots" and newValue == 0 and CoD.PrestigeUtility ~= nil then
      local okP, prestige = pcall(CoD.PrestigeUtility.GetCurrentPLevel, element, Enum.eModes.MODE_MULTIPLAYER)
      if okP and type(prestige) == "number" and prestige >= 11 then
        return
      end
    end
    if not Stats.StatsSettled(element) then
      return
    end
    StatsClock.toggles[dvarName] = newValue
    if string.sub(dvarName, 1, 13) == "cg_unlockall_" then
      Engine.SetDvar("codx_set_" .. string.sub(dvarName, 14), newValue ~= 0 and "1" or "0")
      Stats.Tell(dvarName .. " set to " .. tostring(newValue))
    end
    if Engine.DvarInt(nil, dvarName) ~= newValue then
      Engine.SetDvar(dvarName, choice.value)
    end
    if dvarName == "cg_unlockall_attachments_mp" then
      local ran, problem = pcall(Stats.SetWeaponPrestige, target, newValue ~= 0 and Stats.WEAPON_PRESTIGE_MAX or 0)
      if not ran then
        Stats.Report("weapon prestige", problem)
      end
    end
    if newValue == 0 and string.find(dvarName, "^cg_unlockall_attachments_") ~= nil then
      local ran, problem = pcall(Stats.ResetWeaponXP, target)
      if not ran then
        Stats.Report("weapon xp", problem)
      end
      local stripped, failure = pcall(Stats.StripLockedAttachments, target, 0)
      if not stripped then
        Stats.Report("locked attachments", failure)
      end
    end
    if dvarName == "all_ee_completed" then
      local fields = {}
      for _, stat in ipairs(Stats.EasterEggStats) do
        fields[#fields + 1] = "stat:" .. stat
      end
      TrueStats.track(target, fields, function()
        for _, stat in ipairs(Stats.EasterEggStats) do
          Engine.ExecNow(target, "statSetByName " .. stat .. " " .. choice.value)
        end
      end)
      Stats.SaveStats(target)
    end
  end

  function Stats.NameFor(controller, name)
    if controller == 0 then
      return name
    end
    return name .. "_p" .. tostring(controller)
  end

  function Stats.DvarFor(controller, dvarName)
    if dvarName == "all_ee_completed" then
      return dvarName
    end
    return Stats.NameFor(controller, dvarName)
  end

  local function SwitchOff(controller, key)
    local saved = rawget(_G, "UpdateInfoModels")
    rawset(_G, "UpdateInfoModels", function() end)
    local ok, problem = pcall(UpdateDvar, controller, { value = 0 }, controller, key)
    rawset(_G, "UpdateInfoModels", saved)
    if not ok then
      Stats.Report("switching off " .. key, problem)
    end
  end

  StatsClock.allOff = function(controller)
    for key, owner in pairs(StatsClock.shown or {}) do
      if owner == controller then
        SwitchOff(controller, key)
      end
    end
  end

  StatsClock.slotsOff = function(controller)
    if not Stats.IsMode("MODE_MULTIPLAYER") then
      return
    end
    local key = Stats.DvarFor(controller, "cg_unlockall_cac_slots")
    if Engine.DvarInt(nil, key) ~= 0 then
      SwitchOff(controller, key)
    end
  end

  StatsClock.freshStart = function(controller, tag)
    local names = { "attachments_" .. tag, "camos_" .. tag, "reticles_" .. tag, "calling_cards_" .. tag, "loot_" .. tag }
    if tag == "mp" then
      table.insert(names, "purchases")
      table.insert(names, "cac_slots")
      table.insert(names, "specialists_outfits")
    end
    for _, name in ipairs(names) do
      local key = Stats.DvarFor(controller, "cg_unlockall_" .. name)
      if Engine.DvarInt(nil, key) ~= 0 then
        SwitchOff(controller, key)
      end
    end
    if tag == "zm" and Engine.DvarInt(nil, "all_ee_completed") ~= 0 then
      SwitchOff(controller, "all_ee_completed")
    end
    local currencies = tag == "mp" and { "codx_set_keys" } or tag == "zm" and { "codx_set_vials", "codx_set_distills" } or {}
    for _, request in ipairs(currencies) do
      Engine.SetDvar(Stats.NameFor(controller, request), "0")
      if StatsClock.currencies ~= nil then
        StatsClock.currencies[Stats.NameFor(controller, request)] = "0"
      end
    end
    TrueStats.call("clear|" .. tostring(controller) .. "|" .. tag)
    Stats.Tell(tag .. " fresh start, the STATS menu values are cleared")
  end

  StatsClock.installFreshStart = function()
    local prestige = type(CoD) == "table" and rawget(CoD, "PrestigeUtility") or nil
    if type(prestige) ~= "table" then
      return
    end
    for name, tag in pairs({ FreshStartActionMP = "mp", FreshStartActionZM = "zm" }) do
      local stock = rawget(prestige, name)
      local marker = "CoDxFresh" .. name
      if type(stock) == "function" and rawget(_G, marker) ~= stock then
        local wrapped = function(...)
          local results = { stock(...) }
          local target = 0
          for index = 1, select("#", ...) do
            local value = select(index, ...)
            if type(value) == "number" and value >= 0 and value < 4 then
              target = value
              break
            end
          end
          local ok, problem = pcall(StatsClock.freshStart, target, tag)
          if not ok then
            Stats.Report("fresh start", problem)
          end
          return unpack(results)
        end
        rawset(prestige, name, wrapped)
        rawset(_G, marker, wrapped)
      end
    end
  end

  function Stats.Toggle(controller, title, description, datasource, dvarName)
    local key = Stats.DvarFor(controller, dvarName)
    StatsClock.shown = StatsClock.shown or {}
    StatsClock.shown[key] = controller
    if StatsClock.toggles[key] == nil then
      StatsClock.toggles[key] = Engine.DvarInt(nil, key) ~= 0 and 1 or 0
    end
    local current = StatsClock.toggles[key] ~= 0
    local option = CoD.OptionsUtility.CreateDvarSettings(
      controller,
      title,
      description,
      Stats.NameFor(controller, datasource),
      Stats.DvarFor(controller, dvarName),
      {
        {
          option = "MENU_DISABLED",
          value = 0,
          default = not current,
        },
        {
          option = "MENU_ENABLED",
          value = 1,
          default = current,
        },
      },
      nil,
      UpdateDvar
    )
    if type(option) == "table" then
      option.properties = option.properties or {}
      option.properties.revert = function() end
    end
    return option
  end
end
