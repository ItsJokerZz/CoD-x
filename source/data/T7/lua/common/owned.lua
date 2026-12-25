local function mod_owns(...)
  local info = rawget(_G, "CoDxCompatInfo")
  local files = type(info) == "table" and rawget(info, "files") or nil
  if type(files) ~= "table" then
    return false
  end
  local names = rawget(info, "names")
  if type(names) ~= "table" then
    names = {}
    for file, _ in pairs(files) do
      local name = string.match(file, "([^/]+)%.lua$")
      if name ~= nil then
        names[name] = true
      end
    end
    rawset(info, "names", names)
  end
  for index = 1, select("#", ...) do
    local name = select(index, ...)
    if type(name) == "string" and names[string.lower(name)] then
      return true
    end
  end
  return false
end
