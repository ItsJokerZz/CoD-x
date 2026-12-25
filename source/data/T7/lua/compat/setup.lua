local Compat = rawget(_G, "CoDxCompat")

if type(Compat) == "table" then
  pcall(Compat.Step)
  return
end

local loadModule = rawget(_G, "require")

if type(loadModule) ~= "function" then
  return
end

Compat = { steps = {}, info = rawget(_G, "CoDxCompatInfo") }

if type(Compat.info) ~= "table" then
  Compat.info = { map = "", mod = "", files = {} }
end

rawset(_G, "CoDxCompat", Compat)

function Compat.Inner(value)
  if type(value) ~= "table" then
    return nil
  end
  local original = rawget(value, "_originalTable")
  if type(original) == "table" then
    return original
  end
  return value
end

function Compat.Cod()
  local cod = rawget(_G, "CoD")
  if type(cod) == "table" then
    return cod
  end
  return nil
end

function Compat.Engine()
  local engine = rawget(_G, "Engine")
  if type(engine) == "table" then
    return engine
  end
  return nil
end

function Compat.UsingMod()
  return Compat.info.mod ~= ""
end

function Compat.UsingMap()
  return Compat.info.map ~= ""
end

function Compat.MapNamed(name)
  local maps = rawget(_G, "CoDxUserMaps")
  if type(maps) ~= "table" or type(name) ~= "string" then
    return nil
  end
  local wanted = string.lower(name)
  for i = 1, #maps do
    local map = maps[i]
    if type(map) == "table" and (string.lower(tostring(map.id)) == wanted or string.lower(tostring(map.ugc)) == wanted) then
      return map
    end
  end
  return nil
end

function Compat.Define(name, fn)
  if rawget(_G, name) == nil then
    rawset(_G, name, fn)
  end
end

function Compat.DefineAll(names, fn)
  for i = 1, #names do
    Compat.Define(names[i], fn)
  end
end

function Compat.Add(name, step)
  table.insert(Compat.steps, { name = name, run = step })
end

function Compat.Yes()
  return true
end

function Compat.No()
  return false
end

function Compat.Zero()
  return 0
end

function Compat.Nothing()
end

function Compat.Same(value)
  return value
end

function Compat.Step()
  if Compat.stepping then
    return
  end
  Compat.stepping = true
  for i = 1, #Compat.steps do
    local step = Compat.steps[i]
    if not step.done then
      local ok, result = pcall(step.run)
      if not ok then
        warn_once("compat " .. step.name, "menus: " .. step.name .. " support for custom menus failed: " .. tostring(result))
      elseif result == true then
        step.done = true
      end
    end
  end
  Compat.stepping = false
end
