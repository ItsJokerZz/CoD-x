state.bundle_stamp = "0"

state.refresh_bundles = function()
  local stamp = engine.DvarString(nil, "codx_bundles")
  if type(stamp) ~= "string" or stamp == state.bundle_stamp then
    return
  end
  state.bundle_stamp = stamp
  local source = sources.CryptoKeyProgress
  if type(source) ~= "table" or type(source.getModel) ~= "function" then
    return
  end
  for controller = 0, 1 do
    local parent = source.getModel(controller)
    if parent ~= nil then
      for _, name in ipairs({ "sixPackCommonBundles", "dailyDoubleRareBundles" }) do
        local model = engine.GetModel(parent, name)
        if model ~= nil then
          engine.ForceNotifyModelSubscriptions(model)
        end
      end
    end
  end
end

state.wrap_black_market = function()
  local book = state.black_market
  local original = lui.createMenu.BlackMarket
  if type(original) ~= "function" or book.wrapped == original or mod_owns("BlackMarket") or not state.wrap_menu_buttons() then
    return
  end
  local wrapped = function(...)
    book.building = true
    local built, menu = pcall(original, ...)
    book.building = false
    if not built then
      error(menu, 0)
    end
    return menu
  end
  book.wrapped = wrapped
  lui.createMenu.BlackMarket = wrapped
end

state.bundle_wait = function(name, controller)
  local dvar = controller == 1 and name .. "_p1" or name
  return tonumber(engine.DvarString(nil, dvar)) or 0
end

function Lobby.open_bundles()
  rawset(_G, "IsSixPackBundleInCooldown", function(controller)
    return state.bundle_wait("codx_six_wait", controller) > 0
  end)
  rawset(_G, "IsDailyDoubleBundleInCooldown", function(controller)
    return state.bundle_wait("codx_daily_wait", controller) > 0
  end)
  engine.GetServerUTCTimeStr = function()
    local epoch = engine.DvarString(nil, "codx_epoch")
    return type(epoch) == "string" and epoch ~= "" and epoch or "0"
  end
end

state.bribe_patched = false
state.bribe_probe = nil
state.bribe_map = {}
state.bribe_names = { "MPUI_BM_BRIBE_OUTFIT", "MPUI_BM_BRIBE_TAUNTS", "MPUI_BM_BRIBE_GESTURES", "MPUI_BM_SPECIALIST_ITEM_BRIBE" }

state.patch_black_market = function()
  if state.bribe_patched then
    return
  end
  local utility = cod.BlackMarketUtility
  local dvars = rawget(_G, "Dvar")
  if type(utility) ~= "table" or type(utility.GetCrateCryptoKeyCost) ~= "function" or type(utility.GetCurrentBribeString) ~= "function" or type(utility.GetCurrentBribeTitle) ~= "function" or type(dvars) ~= "table" then
    return
  end
  state.bribe_patched = true
  rawset(dvars, "loot_bribeCrate_dwid", {
    get = function()
      if state.bribe_probe ~= nil then
        return state.bribe_probe
      end
      local category = tonumber(engine.DvarString(nil, "codx_bribe")) or 0
      return state.bribe_map[category + 1] or state.bribe_map[1] or 0
    end
  })
  rawset(dvars, "show_contracts_button", {
    get = function()
      return true
    end
  })
  rawset(dvars, "ui_enableAllHeroes", {
    exists = function()
      return true
    end,
    get = function()
      return false
    end
  })
  local read_bool = engine.DvarBool
  if type(read_bool) == "function" then
    engine.DvarBool = function(controller, name, ...)
      if name == "contracts_enabled_mp" then
        return true
      end
      return read_bool(controller, name, ...)
    end
  end
  local mask = 0
  for index = 0, 80 do
    state.bribe_probe = index
    local text_ok, text = pcall(utility.GetCurrentBribeString)
    local title_ok, title = pcall(utility.GetCurrentBribeTitle)
    if text_ok and title_ok and type(text) == "string" and title ~= nil then
      for slot, name in ipairs(state.bribe_names) do
        if text == name and state.bribe_map[slot] == nil then
          state.bribe_map[slot] = index
          mask = mask + math.floor(2 ^ (slot - 1))
        end
      end
    end
  end
  state.bribe_probe = nil
  engine.SetDvar("codx_bribe_set", tostring(mask))
  local original = utility.GetCrateCryptoKeyCost
  utility.GetCrateCryptoKeyCost = function(crate, ...)
    local cost = original(crate, ...)
    if crate == 2 then
      if type(cost) ~= "number" or cost <= 0 then
        return 60
      end
    end
    return cost
  end
  for _, name in ipairs({ "GetCurrentBribeImage", "GetCurrentBribePromoImage" }) do
    local image = utility[name]
    if type(image) == "function" then
      utility[name] = function(...)
        local outfit = state.bribe_map[1]
        if outfit == nil or state.bribe_probe ~= nil then
          return image(...)
        end
        state.bribe_probe = outfit
        local ok, result = pcall(image, ...)
        state.bribe_probe = nil
        if not ok then
          error(result, 0)
        end
        return result
      end
    end
  end
end

state.bribe_shown = nil
state.bribe_index = nil

state.refresh_bribe = function()
  local events = engine.GetModel(engine.GetGlobalModel(), "autoevents")
  if events == nil then
    return
  end
  local index = tonumber(engine.DvarString(nil, "codx_bribe")) or 0
  local wait = tonumber(engine.DvarString(nil, "codx_bribe_wait")) or 0
  local stamp = index .. ":" .. wait
  if state.bribe_shown == stamp then
    return
  end
  local timer = engine.GetModel(events, "autoevent_timer_bribe")
  if timer == nil then
    return
  end
  engine.SetModelValue(timer, string.format("%02d:%02d:%02d", math.floor(wait / 3600), math.floor((wait % 3600) / 60), wait % 60))
  local red = engine.GetModel(events, "autoevent_timer_bribe_red")
  if red ~= nil then
    engine.SetModelValue(red, wait < 3600)
  end
  if state.bribe_index ~= index then
    state.bribe_index = index
    local cycled = engine.GetModel(events, "cycled")
    if cycled ~= nil then
      engine.ForceNotifyModelSubscriptions(cycled)
    end
  end
  state.bribe_shown = stamp
end

state.timer_shown = {}

state.refresh_timers = function()
  local utils = rawget(_G, "LuaUtils")
  if type(utils) ~= "table" or type(utils.SecondsToTimeRemainingString) ~= "function" then
    return
  end
  for controller = 0, 1 do
    local parent = engine.GetModelForController(controller)
    if parent ~= nil then
      for _, entry in ipairs({ { "codx_six_wait", "six_pack_timer" }, { "codx_daily_wait", "daily_double_timer" } }) do
        local model = engine.GetModel(parent, entry[2])
        local wait = state.bundle_wait(entry[1], controller)
        local key = entry[2] .. controller
        if model ~= nil and state.timer_shown[key] ~= wait then
          state.timer_shown[key] = wait
          engine.SetModelValue(model, wait > 0 and utils.SecondsToTimeRemainingString(wait, true) or "")
        end
      end
    end
  end
end
