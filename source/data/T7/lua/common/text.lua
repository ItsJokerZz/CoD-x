rawset(_G, "CoDxText", function(key, ...)
  local engine = rawget(_G, "Engine")
  if engine ~= nil and type(engine.Localize) == "function" then
    local ok, text = pcall(engine.Localize, key, ...)
    if ok and type(text) == "string" and text ~= "" and text ~= key then
      return text
    end
  end
  return key
end)
