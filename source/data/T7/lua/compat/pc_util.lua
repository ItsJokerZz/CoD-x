do
  local module = "ui.t7.utility.pcutility"
  local tries = 0

  local function Ready(util)
    return type(util) == "table" and type(rawget(util, "GetOptionInfo")) == "function"
  end

  local function Share(cod, util)
    rawset(cod, "PCUtil", util)
    rawset(_G, "PCUtil", util)
  end

  Compat.Add("PC options", function()
    local cod = Compat.Cod()
    if cod == nil then
      return false
    end
    local util = rawget(cod, "PCUtil")
    if not Ready(util) and tries < 3 then
      tries = tries + 1
      pcall(function()
        package.loaded[module] = nil
      end)
      local ok, problem = pcall(loadModule, module)
      util = rawget(cod, "PCUtil")
      if not Ready(util) and tries == 3 then
        warn("menus: the PC option helpers did not load: " .. tostring(ok and "nothing came back" or problem))
      end
    end
    if Ready(util) then
      if Compat.standIn == util then
        setmetatable(util, nil)
      end
      Share(cod, util)
      return true
    end
    if type(util) ~= "table" then
      util = setmetatable({}, { __index = function(holder, key)
        local made = {}
        rawset(holder, key, made)
        return made
      end })
      Compat.standIn = util
      Share(cod, util)
    end
    return false
  end)

  Compat.Add("Zombies support board", function()
    local cod = Compat.Cod()
    local zombie = cod ~= nil and rawget(cod, "Zombie") or nil
    if type(zombie) ~= "table" then
      return false
    end
    if zombie.ZM_SUPPORT_BOARDS == nil then
      zombie.ZM_SUPPORT_BOARDS = { "white" }
    end
    if zombie.ZM_SUPPORT_BOARDS_INDEX == nil then
      zombie.ZM_SUPPORT_BOARDS_INDEX = 1
    end
    return true
  end)
end
