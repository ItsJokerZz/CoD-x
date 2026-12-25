state.zm_daily_plain = function(controller, zombies, id)
  local original = state.daily_original
  if type(original) ~= "function" then
    return false
  end
  local ok, result = pcall(original, controller, zombies, id)
  if not ok or type(result) ~= "table" then
    return false
  end
  local name = result.challengeName
  local description = result.challengeDescription
  if type(name) ~= "string" or name == "" or type(description) ~= "string" or description == "" then
    return false
  end
  if string.find(name, "&&", 1, true) ~= nil or string.find(description, "&&", 1, true) ~= nil then
    return false
  end
  return true
end

state.zm_daily_complete = function(info)
  local entry = info[1]
  if type(entry) ~= "table" or entry.challengeRow == nil or entry.tableNum == nil then
    return false
  end
  local utility = cod.ChallengesUtility
  local column = type(utility) == "table" and utility.NameStringCol or 5
  local table_name = "gamedata/stats/zm/statsmilestones" .. tostring(entry.tableNum) .. ".csv"
  local name = engine.TableLookupGetColumnValueForRow(table_name, entry.challengeRow, column)
  if type(name) ~= "string" or name == "" then
    return false
  end
  local marker = "CODXARG"
  local description = engine.Localize(name .. "_DESC", 1, marker)
  local title = engine.Localize(name, marker)
  return string.find(description, marker, 1, true) == nil and string.find(title, marker, 1, true) == nil
end

state.zm_daily_valid = function(controller, zombies)
  local valid = {}
  for id = 0, 1535 do
    local ok, info = pcall(engine.GetDailyChallengeInfo, controller, zombies, id)
    if ok and type(info) == "table" and info[1] ~= nil and state.zm_daily_plain(controller, zombies, id) then
      local checked, complete = pcall(state.zm_daily_complete, info)
      if checked and complete then
        table.insert(valid, id)
      end
    end
  end
  return valid
end

state.zm_daily_assign = function(controller)
  local zombies = enum.eModes.MODE_ZOMBIES
  local stats = engine.GetPlayerStats(controller, cod.STATS_LOCATION_NORMAL, zombies)
  local stat = stats.PlayerStatsList.ZM_CURRENT_DAILY_CHALLENGE.statValue
  local current = stat:get()
  local valid = state.zm_valid
  if valid == nil then
    state.zm_tries = (state.zm_tries or 0) + 1
    if state.zm_tries > 5 then
      return
    end
    valid = state.zm_daily_valid(controller, zombies)
    if #valid > 0 then
      state.zm_valid = valid
    end
  end
  if #valid > 0 then
    local day = tonumber(engine.DvarString(nil, "codx_day")) or 0
    local chosen = valid[(day % #valid) + 1]
    if chosen ~= current then
      stat:set(chosen)
      engine.Exec(controller, "saveStats " .. tostring(zombies))
    end
  end
end

state.patch_daily_challenge = function()
  if state.daily_patched then
    return
  end
  local utility = cod.ChallengesUtility
  if type(utility) ~= "table" or type(utility.GetDailyChallenge) ~= "function" then
    return
  end
  state.daily_patched = true
  local original = utility.GetDailyChallenge
  state.daily_original = original
  local wrapper = function(controller, mode, ...)
    local live = rawget(_G, "IsLive")
    rawset(_G, "IsLive", function()
      return true
    end)
    if mode == enum.eModes.MODE_ZOMBIES and type(controller) == "number" then
      local assigned, assign_err = pcall(state.zm_daily_assign, controller)
      if not assigned then
        warn_once("daily assign " .. tostring(assign_err), "daily challenge: assigning one failed: " .. tostring(assign_err))
      end
    end
    local ok, result = pcall(original, controller, mode, ...)
    rawset(_G, "IsLive", live)
    if not ok then
      error(result, 0)
    end
    return result
  end
  local set_ok, set_err = pcall(rawset, utility, "GetDailyChallenge", wrapper)
  if not set_ok then
    warn("daily challenge: replacing GetDailyChallenge failed: " .. tostring(set_err))
  end
end

state.patch_weapon_options = function()
  local cod = rawget(_G, "CoD")
  local original = type(cod) == "table" and rawget(cod, "GetWeaponOptionsTableForCategory") or nil
  if type(original) ~= "function" or original == rawget(_G, "CoDxWeaponOptions") then
    return
  end
  local wrapper = function(...)
    local live = rawget(_G, "IsLive")
    rawset(_G, "IsLive", function()
      return true
    end)
    local progression = rawget(_G, "IsProgressionEnabled")
    rawset(_G, "IsProgressionEnabled", function()
      return true
    end)
    local challenge_complete = Engine.GetChallengeCompleteForChallengeIndex
    Engine.GetChallengeCompleteForChallengeIndex = function()
      return true
    end
    local ok, result = pcall(original, ...)
    rawset(_G, "IsLive", live)
    rawset(_G, "IsProgressionEnabled", progression)
    Engine.GetChallengeCompleteForChallengeIndex = challenge_complete
    if not ok then
      error(result, 0)
    end
    return result
  end
  rawset(cod, "GetWeaponOptionsTableForCategory", wrapper)
  rawset(_G, "CoDxWeaponOptions", wrapper)
end

state.patch_identity_tiles = function()
  local cod = rawget(_G, "CoD")
  local class = type(cod) == "table" and rawget(cod, "StartMenu_Identity") or nil
  local make = type(class) == "table" and rawget(class, "new") or nil
  if type(make) ~= "function" or make == rawget(_G, "CoDxIdentityMake") or mod_owns("StartMenu_Identity") then
    return
  end
  local wrapped = function(...)
    local widget = make(...)
    pcall(function()
      local shots = widget.Screenshots
      local paint = widget.Paintshop
      if shots == nil or paint == nil then
        return
      end
      local paint_left = paint:getLocalRect()
      local shots_left, _, shots_right = shots:getLocalRect()
      shots:setAlpha(0)
      pcall(shots.makeNotFocusable, shots)
      paint:setLeftRight(true, false, math.min(paint_left, shots_left), math.max(shots_right, select(3, paint:getLocalRect())))
      paint.navigation = paint.navigation or {}
      if widget.ClanTag ~= nil then
        paint.navigation.right = widget.ClanTag
        widget.ClanTag.navigation = widget.ClanTag.navigation or {}
        widget.ClanTag.navigation.left = paint
      end
      if widget.Gunsmith ~= nil then
        widget.Gunsmith.navigation = widget.Gunsmith.navigation or {}
        widget.Gunsmith.navigation.down = paint
        paint.navigation.up = widget.Gunsmith
      end
    end)
    return widget
  end
  rawset(class, "new", wrapped)
  rawset(_G, "CoDxIdentityMake", wrapped)
end

state.patch_blackjack = function()
  if state.blackjack_patched then
    return
  end
  local original = rawget(_G, "AllowLootHero")
  if type(original) ~= "function" then
    return
  end
  state.blackjack_patched = true
  local wrapper = function(...)
    local public = rawget(_G, "IsMPPublicMatchLobby")
    rawset(_G, "IsMPPublicMatchLobby", function()
      return true
    end)
    local ok, result = pcall(original, ...)
    rawset(_G, "IsMPPublicMatchLobby", public)
    if not ok then
      error(result, 0)
    end
    return result
  end
  rawset(_G, "AllowLootHero", wrapper)
end

state.contracts_patched = false

state.patch_contracts = function()
  if state.contracts_patched then
    return
  end
  local utils = rawget(_G, "LuaUtils")
  local cycle = type(utils) == "table" and utils.CycleContracts or nil
  if type(cycle) ~= "function" then
    return
  end
  state.contracts_patched = true
  local wrapper = function(...)
    local online = engine.SessionMode_IsOnlineGame
    local pretended = false
    if type(online) == "function" then
      pretended = true
      engine.SessionMode_IsOnlineGame = function()
        return true
      end
    end
    local ok, result = pcall(cycle, ...)
    if pretended then
      engine.SessionMode_IsOnlineGame = online
    end
    if not ok then
      error(result, 0)
    end
    return result
  end
  local set_ok, set_err = pcall(rawset, utils, "CycleContracts", wrapper)
  if not set_ok then
    warn("contracts: replacing LuaUtils.CycleContracts failed: " .. tostring(set_err))
  elseif utils.CycleContracts ~= wrapper then
    warn("contracts: LuaUtils.CycleContracts still answers with the game's own function")
  end
end
