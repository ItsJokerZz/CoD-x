do
  local readers = {
    SetMPScoreText = 4,
    AddZombieNotification = 3,
    AddZombieBGBNotification = 3,
    AddZombieTimeAttackNotification = 3,
    CreatePrematchTimer = 3,
    CreateRejackTimer = 3
  }

  local function has_data(model)
    local ok, data = pcall(CoD.GetScriptNotifyData, model)
    return ok and type(data) == "table" and data[1] ~= nil
  end

  function Game.notify_guard()
    local base = rawget(_G, "CoD")
    if type(base) ~= "table" or type(base.GetScriptNotifyData) ~= "function" then
      return
    end
    local guarded = rawget(_G, "CoDxNotifyGuard")
    if type(guarded) ~= "table" then
      guarded = {}
      rawset(_G, "CoDxNotifyGuard", guarded)
    end
    for name, position in pairs(readers) do
      local original = rawget(_G, name)
      if type(original) == "function" and original ~= guarded[name] then
        local at = position
        local wrapped = function(...)
          if has_data((select(at, ...))) then
            return original(...)
          end
        end
        guarded[name] = wrapped
        rawset(_G, name, wrapped)
      end
    end
  end
end
