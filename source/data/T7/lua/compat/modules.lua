do
  local pack = function(...)
    return { count = select("#", ...), ... }
  end
  local spread = rawget(_G, "unpack") or table.unpack
  local loadingMod = false

  local function FromMod(name)
    local files = Compat.info.files
    return type(files) == "table" and type(name) == "string" and files[string.lower(string.gsub(name, "%.", "/")) .. ".lua"] ~= nil
  end

  local function Load(name, ...)
    local cod = Compat.Cod()
    if loadingMod then
      local ok, result = pcall(loadModule, name, ...)
      if not ok then
        warn("menus: " .. tostring(name) .. " did not load: " .. tostring(result))
      end
      return result
    end
    if cod == nil or rawget(cod, "isPC") == true or not FromMod(name) then
      return loadModule(name, ...)
    end
    local was = rawget(cod, "isPC")
    rawset(cod, "isPC", true)
    loadingMod = true
    local results = pack(pcall(loadModule, name, ...))
    loadingMod = false
    rawset(cod, "isPC", was)
    if not results[1] then
      warn("menus: " .. tostring(name) .. " of the mod did not load: " .. tostring(results[2]))
      error(results[2], 0)
    end
    return spread(results, 2, results.count)
  end

  rawset(_G, "require", function(name, ...)
    if name == "package" then
      return Compat.Package(...)
    end
    Compat.Step()
    local results = pack(Load(name, ...))
    Compat.Step()
    return spread(results, 1, results.count)
  end)
end

Compat.Step()
