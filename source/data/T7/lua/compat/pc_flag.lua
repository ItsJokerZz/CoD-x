do
  local open = { before = 0, blocking = 0 }
  local was = nil

  local function Kind(name)
    if string.find(name, "PreGame", 1, true) ~= nil then
      return "before"
    end
    if string.find(name, "StartMenu", 1, true) ~= nil or string.find(name, "Pause", 1, true) ~= nil or string.find(name, "Options", 1, true) ~= nil then
      return "blocking"
    end
    return nil
  end

  local function Apply()
    local cod = Compat.Cod()
    if cod == nil then
      return
    end
    if was == nil then
      was = { value = rawget(cod, "isPC") }
    end
    if open.before > 0 and open.blocking == 0 then
      rawset(cod, "isPC", true)
    else
      rawset(cod, "isPC", was.value)
    end
  end

  local function Count(by, ...)
    for i = 1, select("#", ...) do
      local name = select(i, ...)
      if type(name) == "string" then
        local kind = Kind(name)
        if kind ~= nil then
          open[kind] = math.max(0, open[kind] + by)
          pcall(Apply)
        end
        return
      end
    end
  end

  Compat.Add("pre-game menu", function()
    local cod = Compat.Cod()
    local menu = cod ~= nil and rawget(cod, "Menu") or nil
    if type(menu) ~= "table" then
      return false
    end
    local add = menu.AddToCurrMenuNameList
    local drop = menu.RemoveFromCurrMenuNameList
    if type(add) ~= "function" or type(drop) ~= "function" then
      return false
    end
    menu.AddToCurrMenuNameList = function(...)
      Count(1, ...)
      return add(...)
    end
    menu.RemoveFromCurrMenuNameList = function(...)
      Count(-1, ...)
      return drop(...)
    end
    return true
  end)
end
