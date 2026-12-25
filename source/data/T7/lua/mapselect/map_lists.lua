do
  local function PrepareZMMaps(prepare, controller, list)
    if type(CoD.mapsTable) ~= "table" or not mod_owns("ZMMapSelection") then
      return prepare(controller, list)
    end
    local rows, own = Tabs.OwnRows(prepare, controller, list)
    if own then
      return rows
    end
    Tabs.EnsureCustomEntries()
    return prepare(controller, list)
  end

  local function RecoveryZMMaps(controller)
    local maps = type(CoD.mapsTable) == "table" and CoD.mapsTable or {}
    local ordered = {}
    for id, info in pairs(maps) do
      if type(id) == "string" and type(info) == "table" and info.session_mode == Tabs.Zombies() and info.dlc_pack ~= -1 then
        ordered[#ordered + 1] = { id = id, info = info }
      end
    end
    table.sort(ordered, function(a, b)
      local left, right = tonumber(a.info.unique_id) or 0, tonumber(b.info.unique_id) or 0
      return left < right or (left == right and a.id < b.id)
    end)
    local rows = {}
    local function text(value, fallback)
      return type(value) == "string" and value or fallback
    end
    for _, entry in ipairs(ordered) do
      local ok, valid = false, false
      if type(Engine.IsMapValid) == "function" then
        ok, valid = pcall(Engine.IsMapValid, entry.id)
      end
      if ok and valid then
        local info = entry.info
        local title = text(info.mapNameCaps, text(info.mapName, entry.id))
        if type(Engine.Localize) == "function" then
          local localized, value = pcall(Engine.Localize, title)
          if localized and type(value) == "string" then title = value end
        end
        rows[#rows + 1] = {
          models = {
            displayText = title, Image = text(info.previewImage, "playlist_standard"),
            mapName = text(info.mapName, entry.id), mapLocation = text(info.mapLocation, ""),
            mapDescription = text(info.mapDescription, ""), playingCount = "", dlcIndex = tonumber(info.dlc_pack) or 0,
          },
          properties = { mapId = entry.id, purchasable = false },
        }
      end
    end
    return rows
  end

  function Tabs.RowMapId(item)
    local properties = type(item.properties) == "table" and item.properties or {}
    local models = type(item.models) == "table" and item.models or {}
    local values = { properties.mapId, properties.mapName, properties.map, models.mapId, models.mapName }
    for index = 1, 5 do
      local value = values[index]
      if type(value) == "string" and value ~= "" then
        return value
      end
    end
    return nil
  end

  local function SelectCurrentMap(items)
    if type(items) ~= "table" then
      return items
    end
    if Tabs.firstRowOnce then
      Tabs.firstRowOnce = nil
      local wanted = 1
      local chosen = Engine.DvarString(nil, "ui_mapname")
      for index, item in ipairs(items) do
        if type(item) == "table" and Tabs.RowMapId(item) == chosen then
          wanted = index
          break
        end
      end
      for index, item in ipairs(items) do
        if type(item) == "table" then
          item.properties = type(item.properties) == "table" and item.properties or {}
          item.properties.selectIndex = index == wanted
        end
      end
      return items
    end
    local timed, now = pcall(Engine.milliseconds)
    if Tabs.keepMap ~= nil and (not timed or type(now) ~= "number" or now > (Tabs.keepUntil or 0)) then
      Tabs.keepMap = nil
    end
    local current = Tabs.keepMap or Engine.DvarString(nil, "ui_mapname")
    if type(current) ~= "string" or current == "" then
      return items
    end
    local found = nil
    for index, item in ipairs(items) do
      if type(item) == "table" and Tabs.RowMapId(item) == current then
        found = index
        break
      end
    end
    if found == nil then
      return items
    end
    for index, item in ipairs(items) do
      if type(item) == "table" then
        item.properties = type(item.properties) == "table" and item.properties or {}
        item.properties.selectIndex = index == found
      end
    end
    return items
  end

  local function PrepareMapsOnCurrent(prepare, controller, list)
    local perController = CoD.perController ~= nil and CoD.perController[controller] or nil
    if Tabs.mpActive and type(perController) == "table" then
      local tab = Tabs.MpTabOf(controller, Tabs.mpCurrent[controller] or "standard")
      if tab ~= nil and perController.mapCategory ~= tab.category then
        perController.mapCategory = tab.category
      end
    end
    local rows = SelectCurrentMap(Tabs.PrepareMaps(prepare, controller, list))
    local ids = {}
    if type(rows) == "table" then
      for index, row in ipairs(rows) do
        local id = type(row) == "table" and Tabs.RowMapId(row) or nil
        ids[index] = id or ("row" .. index)
      end
      Tabs.mpRowIds = ids
    end
    return rows
  end

  local function PrepareZMMapsOnCurrent(prepare, controller, list)
    local rows = SelectCurrentMap(PrepareZMMaps(prepare, controller, list))
    if type(rows) == "table" then
      local ids = {}
      for index, row in ipairs(rows) do
        ids[index] = Tabs.RowMapId(row) or ("row" .. index)
      end
      Tabs.zmRowIds = ids
    end
    return rows
  end

  local ListPrepares = {
    ChangeMapCategories = Tabs.PrepareCategories,
    ChangeMapMaps = PrepareMapsOnCurrent,
    ZMMapsList = PrepareZMMapsOnCurrent,
  }

  local function PrepareOwnedMaps(prepare, name, controller, list)
    local perController = CoD.perController ~= nil and CoD.perController[controller] or nil
    if string.find(name, "^ChangeMapMaps") and type(perController) == "table" and perController.mapCategory == Tabs.CustomsCategory then
      return Tabs.PrepareMaps(prepare, controller, list)
    end
    local rows, own = Tabs.OwnRows(prepare, controller, list)
    if not own and string.find(name, "^ChangeMapCategories") then
      pcall(Tabs.AddCustomsCategory, rows)
    end
    return rows
  end

  function Tabs.WrapListPrepare()
    return prepare_layer("map select", function(prepareList)
    return function(list, controller, name, prepare, ...)
      local wrapper = name ~= nil and ListPrepares[name] or nil
      if type(name) == "string" and type(prepare) == "function" and string.find(name, "^ChangeMap") and mod_owns("ChangeMap") then
        local own = prepare
        prepare = function(prepareController, listElement)
          return PrepareOwnedMaps(own, name, prepareController, listElement)
        end
      elseif wrapper ~= nil and type(prepare) == "function" then
        Tabs.lists[name] = list
        local stock = prepare
        if name == "ChangeMapMaps" then
          Tabs.mapsPrepare = stock
        end
        prepare = function(prepareController, listElement)
          if name ~= "ZMMapsList" or Tabs.Choosing(prepareController) then
            return wrapper(stock, prepareController, listElement)
          end
          local ok, items = pcall(wrapper, stock, prepareController, listElement)
          if ok and type(items) == "table" then
            return items
          end
          WarnOnce("zm list recovery", "the zm map list failed, showing the stock maps: " .. tostring(items))
          return SelectCurrentMap(RecoveryZMMaps(prepareController))
        end
      end
      return prepareList(list, controller, name, prepare, ...)
    end
    end)
  end
end
