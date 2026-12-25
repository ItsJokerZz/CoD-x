do
  local function CustomMapValue(id, key)
    local map = Tabs.CustomById(id)
    if map == nil then
      return nil
    end
    local title = Tabs.TitleOf(map)
    if key == "mapLocation" then
      return CoDxText("CODX_MAPS_CUSTOM_MAP_CAPS")
    elseif key == "mapName" or key == "name" then
      return title
    elseif key == "mapNameCaps" then
      return string.upper(title)
    elseif key == "loadingImage" then
      return map.loading or map.preview or "codx_map_loading"
    elseif key == "previewImage" then
      return map.preview or map.loading or "codx_map_preview"
    elseif key == "mapDescription" then
      return Tabs.DescriptionOf(map)
    end
    return nil
  end

  function Tabs.WrapMapValue()
    if Tabs.mapValueWrapped then
      return true
    end
    local original = type(CoD) == "table" and rawget(CoD, "GetMapValue") or nil
    if type(original) ~= "function" then
      return false
    end
    Tabs.mapValueWrapped = true
    rawset(CoD, "GetMapValue", function(mapName, key, default, ...)
      if mapName == "zm_genesis" and key == "mapLocation" then
        return CoDxText("CODX_MAPS_LOC_ZM_GENESIS")
      end
      local value = original(mapName, key, default, ...)
      if (value == nil or value == "" or value == default) and type(mapName) == "string" and type(key) == "string" then
        local ok, filled = pcall(CustomMapValue, mapName, key)
        if ok and filled ~= nil then
          return filled
        end
      end
      return value
    end)
    return true
  end
end
