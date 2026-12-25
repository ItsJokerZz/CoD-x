if rawget(_G, "CoDxMapTabs") ~= nil then
  return
end

local Tabs = {
  current = {},
  lists = {},
  menuWrapped = false,
  squareMenus = setmetatable({}, { __mode = "k" }),
  logged = {},
}
rawset(_G, "CoDxMapTabs", Tabs)

local function Warn(text)
  warn("map select: " .. string.sub(tostring(text), 1, 160))
end

local function WarnOnce(key, text)
  if Tabs.logged[key] == nil then
    Tabs.logged[key] = true
    Warn(text)
  end
end

local function Try(what, fn, ...)
  local ok, err = pcall(fn, ...)
  if not ok then
    WarnOnce("error " .. what .. tostring(err), what .. " failed: " .. tostring(err))
  end
  return ok, err
end

local function IsElement(value)
  local kind = type(value)
  return kind == "userdata" or kind == "table"
end

Tabs.TabOrder = {
  { id = "standard", label = "CODX_MAPS_STANDARD_CAPS" },
  { id = "custom", label = "CODX_MAPS_CUSTOM_CAPS" },
}

Tabs.CustomsCategory = 10100

Tabs.Marquee = { gap = 4, hold = 1500, step = 170, poll = 400 }

function Tabs.Zombies()
  return Enum ~= nil and Enum.eModes ~= nil and Enum.eModes.MODE_ZOMBIES or 0
end

local function Multiplayer()
  return Enum ~= nil and Enum.eModes ~= nil and Enum.eModes.MODE_MULTIPLAYER or 1
end

function Tabs.SquareButton()
  return Enum.LUIButton.LUI_KEY_XBX_PSSQUARE
end

Tabs.RefreshKey = "R"
Tabs.UninstallKey = "DEL"

function Tabs.AllCustom()
  local list = rawget(_G, "CoDxUserMaps")
  if type(list) ~= "table" then
    return {}
  end
  return list
end

local function ModeOf(map)
  if map.mode == "zm" or map.mode == "mp" then
    return map.mode
  end
  if type(map.id) == "string" and string.sub(map.id, 1, 3) == "mp_" then
    return "mp"
  end
  return "zm"
end

function Tabs.CustomList(mode)
  local only = {}
  for _, map in ipairs(Tabs.AllCustom()) do
    if type(map) == "table" and ModeOf(map) == mode and map.stock ~= true then
      table.insert(only, map)
    end
  end
  return only
end

function Tabs.CustomById(id)
  if type(id) ~= "string" then
    return nil
  end
  for _, map in ipairs(Tabs.AllCustom()) do
    if type(map) == "table" and map.id == id then
      return map
    end
  end
  return nil
end

function Tabs.TitleOf(map)
  if type(map.name) == "string" and map.name ~= "" then
    return map.name
  end
  return map.id
end

Tabs.DescriptionOf = function(map)
  return type(map.desc) == "string" and map.desc or ""
end

function Tabs.IsCustom(info)
  return type(info) == "table" and info.codx_custom == true
end

local function Template(maps, mode)
  local preferred = mode == "mp" and maps.mp_sector or maps.zm_zod
  if type(preferred) == "table" then
    return preferred
  end
  local sessionMode = mode == "mp" and Multiplayer() or Tabs.Zombies()
  for _, info in pairs(maps) do
    if type(info) == "table" and info.session_mode == sessionMode and not Tabs.IsCustom(info) and info.isFreeRunMap ~= true then
      return info
    end
  end
  return nil
end

Tabs.GameStrings = function(info, template, id)
  local stock = type(Tabs.DlcIds) == "table" and Tabs.DlcIds[id]
  if not stock or type(template) ~= "table" or type(template.mapName) ~= "string" then
    return
  end
  local templateId = nil
  for key, value in pairs(CoD.mapsTable) do
    if value == template then
      templateId = key
      break
    end
  end
  if type(templateId) ~= "string" then
    return
  end
  local from = string.upper(string.sub(templateId, 4))
  local to = string.upper(string.sub(id, 4))
  local own = { mapName = "", mapNameCaps = "_CAPS", mapDescription = "_DESC" }
  for _, field in ipairs({ "mapName", "mapNameCaps", "mapDescription", "mapLocation" }) do
    local key = template[field]
    local chosen = nil
    if type(key) == "string" and string.find(key, from, 1, true) then
      local candidate = (string.gsub(key, from, to))
      local text = CoDxText(candidate)
      if text ~= candidate and text ~= "" and not string.find(text, to, 1, true) then
        chosen = candidate
      end
    end
    if own[field] ~= nil and CoDxText("CODX_MAP_" .. to .. own[field]) ~= "CODX_MAP_" .. to .. own[field] then
      chosen = nil
    end
    if chosen == nil and own[field] ~= nil then
      local candidate = "CODX_MAP_" .. to .. own[field]
      if CoDxText(candidate) ~= candidate then
        chosen = candidate
      end
    end
    if chosen ~= nil then
      info[field] = chosen
      if field == "mapName" then
        info.name = chosen
      end
    end
  end
end

function Tabs.EnsureCustomEntries()
  local maps = CoD.mapsTable
  if type(maps) ~= "table" then
    return false
  end
  local templates = {}
  for index, map in ipairs(Tabs.AllCustom()) do
    if type(map) == "table" and type(map.id) == "string" and map.stock ~= true and not Tabs.IsCustom(maps[map.id]) then
      local mode = ModeOf(map)
      if templates[mode] == nil then
        templates[mode] = Template(maps, mode) or false
      end
      local template = templates[mode]
      if template then
        local info = {}
        for key, value in pairs(template) do
          info[key] = value
        end
        local title = map.name or map.id
        info.name = title
        info.mapName = title
        info.mapNameCaps = string.upper(title)
        info.mapDescription = Tabs.DescriptionOf(map)
        Tabs.GameStrings(info, template, map.id)
        info.mapLocation = CoDxText("CODX_MAPS_CUSTOM_MAP_CAPS")
        info.previewImage = map.preview or map.loading or "codx_map_preview"
        info.loadingImage = map.loading or map.preview or "codx_map_loading"
        info.introMovie = map.movie
        info.dlc_pack = 0
        info.unique_id = 100000 + index
        info.codx_custom = true
        maps[map.id] = info
      end
    end
  end
  return true
end

function Tabs.ItemMapId(element)
  if not IsElement(element) then
    return nil
  end
  local id = element.mapId
  if type(id) ~= "string" then
    id = element.mapName
  end
  local active = element.activeWidget
  if type(id) ~= "string" and IsElement(active) then
    id = active.mapId
    if type(id) ~= "string" then
      id = active.mapName
    end
  end
  if type(id) == "string" then
    return id
  end
  return nil
end

function Tabs.MapListOf(menu, kind)
  if not IsElement(menu) then
    return nil
  end
  if kind == "mp" then
    return menu.mapList
  end
  return menu.MapList
end
