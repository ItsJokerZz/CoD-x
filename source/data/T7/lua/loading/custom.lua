if rawget(_G, "CoDxLoading") ~= nil then
  return
end

local Loading = {}
rawset(_G, "CoDxLoading", Loading)

local function CustomValue(map, key)
  if map == "zm_genesis" and key == "mapLocation" then
    return CoDxText("CODX_MAPS_LOC_ZM_GENESIS")
  end
  local custom = rawget(_G, "CoDxLoadingMap")
  if type(custom) ~= "table" or custom.id ~= map then
    return nil
  end
  if key == "loadingImage" then
    return custom.image
  end
  if key == "introMovie" then
    if custom.intro == true and Loading.pictureOnly ~= map then
      return custom.movie
    end
    return nil
  end
  if key == "mapLocation" then
    if custom.stock == true then
      return nil
    end
    return CoDxText("CODX_MAPS_CUSTOM_MAP_CAPS")
  end
  return nil
end

local function WrapMapValue()
  if Loading.mapValue ~= nil then
    return
  end
  local get = type(CoD) == "table" and rawget(CoD, "GetMapValue") or nil
  if type(get) ~= "function" then
    return
  end
  Loading.mapValue = function(map, key, default, ...)
    local ok, value = pcall(CustomValue, map, key)
    if ok and value ~= nil then
      return value
    end
    return get(map, key, default, ...)
  end
  rawset(CoD, "GetMapValue", Loading.mapValue)
end
