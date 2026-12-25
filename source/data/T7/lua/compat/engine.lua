do
  local function Missing(engine, name, fn)
    if rawget(engine, name) == nil then
      rawset(engine, name, fn)
    end
  end

  local function Listed(path)
    local list = {}
    local count = 0
    local source = rawget(_G, path == "mods" and "CoDxMods" or "CoDxUserMaps")
    if type(source) == "table" then
      for i = 1, #source do
        local entry = source[i]
        if path == "mods" then
          list[count] = { name = entry.title, internalName = entry.name, ugcName = entry.name, description = entry.description or "", folder = entry.name }
          count = count + 1
        elseif entry.stock ~= true or not Compat.info.menus then
          local id = tostring(entry.id)
          if string.find(id, "^%d+$") and type(entry.mode) == "string" then
            id = entry.mode .. "_" .. id
          end
          list[count] = { name = entry.name, internalName = id, ugcName = not Compat.info.menus and entry.ugc or entry.id, description = entry.desc or "" }
          count = count + 1
        end
      end
    elseif path == "mods" and Compat.UsingMod() then
      list[0] = { name = Compat.info.title, internalName = Compat.info.internal, ugcName = Compat.info.modUgc, description = "", folder = Compat.info.mod }
      count = 1
    elseif path ~= "mods" and Compat.UsingMap() then
      list[0] = { name = Compat.info.mapTitle, internalName = Compat.info.map, ugcName = Compat.info.ugc or Compat.info.map, description = "" }
      count = 1
    end
    return list, count
  end

  Compat.Add("engine functions", function()
    local engine = Compat.Engine()
    if engine == nil then
      return false
    end
    Missing(engine, "IsZmOwned", Compat.Yes)
    Missing(engine, "IsMpOwned", Compat.Yes)
    Missing(engine, "IsCpOwned", Compat.Yes)
    Missing(engine, "UsingModsUgcName", function()
      return Compat.UsingMod() and Compat.info.modUgc or ""
    end)
    Missing(engine, "GetLobbyUgcInfo", function()
      local info = { modInfo = { ugcInfo = { ugcName = Compat.UsingMod() and Compat.info.modUgc or "", ugcVersion = 0, ugcType = "mods" } } }
      if Compat.UsingMap() then
        info.usermapInfo = { ugcInfo = { ugcName = Compat.info.ugc or Compat.info.map, ugcVersion = 0, ugcType = "usermaps" } }
      end
      return info
    end)
    Missing(engine, "Mods_Lists_GetInfoEntriesCount", function(path)
      if path ~= "mods" then
        rawset(_G, "CoDxMapsAsked", true)
      end
      local list, count = Listed(path)
      return count
    end)
    Missing(engine, "Mods_Lists_GetInfoEntries", function(path)
      local list = Listed(path)
      return list
    end)
    for _, name in ipairs({ "Mods_Lists_UpdateMods", "Mods_Lists_UpdateUsermaps", "Mods_Lists_Refresh", "Mods_SubscribeUGC" }) do
      Missing(engine, name, Compat.Nothing)
    end
    return true
  end)

  Compat.Add("custom map pictures", function()
    local register = rawget(_G, "RegisterImage")
    if type(register) ~= "function" then
      return false
    end
    rawset(_G, "RegisterImage", function(name, ...)
      if type(name) == "string" and (string.find(name, "^[zm][mp]_") or string.find(name, "^%d+$")) then
        local map = Compat.MapNamed(name)
        if map ~= nil and map.stock ~= true then
          name = map.preview or map.loading or "codx_map_preview"
        end
      end
      return register(name, ...)
    end)
    return true
  end)

  Compat.Add("map numbers", function()
    local engine = Compat.Engine()
    if engine == nil or type(rawget(engine, "GameLobbySetMap")) ~= "function" or type(rawget(engine, "IsMapValid")) ~= "function" then
      return false
    end
    for _, name in ipairs({ "GameLobbySetMap", "IsMapValid" }) do
      local original = rawget(engine, name)
      rawset(engine, name, function(map, ...)
        if type(map) == "string" and string.find(map, "^%d+$") then
          local entry = Compat.MapNamed(map)
          if entry ~= nil then
            map = entry.id
          end
        end
        return original(map, ...)
      end)
    end
    return true
  end)

  Compat.Add("match host check", function()
    if Compat.info.menus then
      return true
    end
    local engine = Compat.Engine()
    local host = engine ~= nil and rawget(engine, "IsLobbyHost") or nil
    if type(host) ~= "function" or type(rawget(_G, "Enum")) ~= "table" then
      return false
    end
    rawset(engine, "IsLobbyHost", function(lobby, ...)
      local result = host(lobby, ...)
      if result then
        return result
      end
      local types = Enum.LobbyType
      if types == nil or lobby ~= types.LOBBY_TYPE_GAME then
        return result
      end
      local inside, playing = pcall(engine.IsInGame)
      if inside and playing then
        local known, running = pcall(engine.IsServerRunning)
        return known and running == true or result
      end
      local known, active = pcall(engine.IsLobbyActive, lobby)
      if known and active == false and types.LOBBY_TYPE_PRIVATE ~= nil then
        return host(types.LOBBY_TYPE_PRIVATE, ...)
      end
      return result
    end)
    return true
  end)

  Compat.Add("engine commands", function()
    local engine = Compat.Engine()
    local run = engine ~= nil and rawget(engine, "Exec") or nil
    if type(run) ~= "function" or type(rawget(_G, "Enum")) ~= "table" then
      return false
    end
    rawset(engine, "Exec", function(controller, command, ...)
      local text = type(command) == "string" and string.lower(command) or ""
      if string.match(text, "^%s*quit%s*;?%s*$") then
        return engine.SetDvar("codx_quit", 1)
      end
      if string.match(text, "^%s*lobbylaunchgame%s*;?%s*$") then
        local launch = rawget(engine, "LobbyVM_CallFunc")
        local types = Enum.LobbyType
        if type(launch) == "function" and types ~= nil and types.LOBBY_TYPE_GAME ~= nil then
          if controller == nil and type(engine.GetPrimaryController) == "function" then
            controller = engine.GetPrimaryController()
          end
          return launch("LaunchGame", { controller = controller, lobbyType = types.LOBBY_TYPE_GAME })
        end
      end
      return run(controller, command, ...)
    end)
    return true
  end)

  local function Field(group, values)
    return function(field)
      local fields = rawget(_G, "Enum")[group]
      if field == nil or fields == nil then
        return nil
      end
      for name, value in pairs(values) do
        if fields[name] == field then
          return value
        end
      end
      return nil
    end
  end

  Compat.Add("game version", function()
    local engine = Compat.Engine()
    if engine == nil or type(rawget(_G, "Enum")) ~= "table" then
      return false
    end
    local answers = {
      GetBuildStringField = Field("BuildStringField", { BUILD_STRINGFIELD_BUILD_TIME = "Wed Dec 10 17:10:46 2025", BUILD_STRINGFIELD_BUILD_MACHINE = "BEYQBBUILD132" }),
      GetBuildIntField = Field("BuildIntField", { BUILD_INTFIELD_CHANGELIST = 13892626 }),
    }
    for name, answer in pairs(answers) do
      local original = rawget(engine, name)
      if type(original) == "function" then
        rawset(engine, name, function(field, ...)
          local ok, value = pcall(answer, field)
          if ok and value ~= nil then
            return value
          end
          return original(field, ...)
        end)
      end
    end
    return true
  end)
end
