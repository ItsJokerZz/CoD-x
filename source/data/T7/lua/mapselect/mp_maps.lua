do
  function Tabs.AddCustomsCategory(items)
    local maps = CoD.mapsTable
    if type(items) ~= "table" or type(maps) ~= "table" or CoD.isCampaign == true then
      return
    end
    Tabs.EnsureCustomEntries()
    local count = 0
    for _, info in pairs(maps) do
      if Tabs.IsCustom(info) and info.session_mode == CoD.gameModeEnum then
        count = count + 1
      end
    end
    if count == 0 then
      return
    end
    local current = maps[Engine.DvarString(nil, "ui_mapname")]
    local onCustom = Tabs.IsCustom(current) and current.session_mode == CoD.gameModeEnum
    if onCustom then
      for _, item in ipairs(items) do
        if type(item) == "table" and type(item.properties) == "table" then
          item.properties.selectIndex = false
        end
      end
    end
    table.insert(items, {
      models = {
        text = Engine.Localize("CODX_MAPS_CUSTOM_CAPS"),
        buttonText = Engine.Localize("CODX_MAPS_CUSTOM_CAPS"),
        image = "playlist_map",
        description = Engine.Localize("CODX_CUSTOM_MAPS_DESC"),
      },
      properties = { category = Tabs.CustomsCategory, selectIndex = onCustom },
    })
  end

  function Tabs.PrepareCategories(prepare, controller, list)
    local items = prepare(controller, list)
    if type(items) == "table" then
      local kept = {}
      local dlcRows = (Tabs.CountCategory(controller, Tabs.dlcCategory) or 0) + Tabs.CountDlcBonus()
      for _, item in ipairs(items) do
        local properties = type(item) == "table" and type(item.properties) == "table" and item.properties or {}
        local drop = properties.category == Tabs.bonusCategory or (properties.category == Tabs.dlcCategory and dlcRows == 0)
        if not drop then
          kept[#kept + 1] = item
        end
      end
      items = kept
    end
    pcall(Tabs.AddCustomsCategory, items)
    return items
  end

  function Tabs.CountCategory(controller, category)
    local prepare = Tabs.mapsPrepare
    local perController = CoD.perController ~= nil and CoD.perController[controller] or nil
    if type(prepare) ~= "function" or type(perController) ~= "table" then
      return nil
    end
    local was = perController.mapCategory
    perController.mapCategory = category
    local ok, rows = pcall(prepare, controller, Tabs.lists.ChangeMapMaps)
    perController.mapCategory = was
    if ok and type(rows) == "table" then
      return #rows
    end
    return nil
  end

  function Tabs.WithBonus(prepare, controller, list, perController)
    local rows = prepare(controller, list)
    if type(rows) ~= "table" or perController.mapCategory ~= (CoD.CONTENT_ORIGINAL_MAP_INDEX or 0) then
      return rows
    end
    local was = perController.mapCategory
    perController.mapCategory = Tabs.bonusCategory
    local ok, bonus = pcall(prepare, controller, list)
    perController.mapCategory = was
    if ok and type(bonus) == "table" then
      local seen = {}
      for _, row in ipairs(rows) do
        local id = type(row) == "table" and Tabs.RowMapId(row) or nil
        if id ~= nil then
          seen[id] = true
        end
      end
      for _, row in ipairs(bonus) do
        local id = type(row) == "table" and Tabs.RowMapId(row) or nil
        if (id == nil or not seen[id]) and not (id ~= nil and Tabs.DlcBonusIds[id]) then
          local at = Tabs.BonusSlot(rows, id)
          if at ~= nil then
            table.insert(rows, at, row)
          else
            rows[#rows + 1] = row
          end
        end
      end
    end
    return rows
  end

  function Tabs.VariantsAfterOriginals(rows)
    local ids = {}
    for index, row in ipairs(rows) do
      ids[index] = type(row) == "table" and Tabs.RowMapId(row) or nil
    end
    local moved = {}
    local index = 1
    while index <= #rows do
      local id = ids[index]
      local base = nil
      if type(id) == "string" and moved[id] == nil then
        for other = 1, #rows do
          local candidate = ids[other]
          if other ~= index and type(candidate) == "string" and #candidate < #id and string.sub(id, 1, #candidate + 1) == candidate .. "_" and
            (base == nil or #candidate > #ids[base]) then
            base = other
          end
        end
      end
      if base ~= nil then
        moved[id] = true
        local row = table.remove(rows, index)
        table.remove(ids, index)
        if base > index then
          base = base - 1
        end
        local at = base + 1
        while ids[at] ~= nil and string.sub(ids[at], 1, #ids[base] + 1) == ids[base] .. "_" do
          at = at + 1
        end
        table.insert(rows, at, row)
        table.insert(ids, at, id)
        index = 1
      else
        index = index + 1
      end
    end
  end

  function Tabs.MapTitle(id)
    local info = type(id) == "string" and type(CoD.mapsTable) == "table" and CoD.mapsTable[id] or nil
    if type(info) ~= "table" or type(info.mapName) ~= "string" then
      return nil
    end
    return string.lower(CoDxText(info.mapName))
  end

  function Tabs.BonusSlot(rows, id)
    if type(id) ~= "string" then
      return nil
    end
    local title = Tabs.MapTitle(id)
    local base = nil
    for index, row in ipairs(rows) do
      local other = type(row) == "table" and Tabs.RowMapId(row) or nil
      if type(other) == "string" and other ~= id then
        local otherTitle = Tabs.MapTitle(other)
        local byId = string.sub(id, 1, #other + 1) == other .. "_"
        local byName = title ~= nil and otherTitle ~= nil and otherTitle ~= "" and string.sub(title, 1, #otherTitle + 1) == otherTitle .. " "
        if byId or byName then
          base = index
        end
      end
    end
    if base == nil then
      return nil
    end
    local stem = Tabs.RowMapId(rows[base])
    local at = base + 1
    while rows[at] ~= nil do
      local next = Tabs.RowMapId(rows[at])
      local nextTitle = Tabs.MapTitle(next)
      local baseTitle = Tabs.MapTitle(stem)
      local variant = type(next) == "string" and (string.sub(next, 1, #stem + 1) == stem .. "_" or (nextTitle ~= nil and baseTitle ~= nil and string.sub(nextTitle, 1, #baseTitle + 1) == baseTitle .. " "))
      if not variant then
        break
      end
      at = at + 1
    end
    return at
  end

  function Tabs.PrepareMaps(prepare, controller, list)
    local maps = CoD.mapsTable
    local perController = CoD.perController ~= nil and CoD.perController[controller] or nil
    if type(maps) ~= "table" or type(perController) ~= "table" then
      return prepare(controller, list)
    end
    Tabs.EnsureCustomEntries()
    local customs = perController.mapCategory == Tabs.CustomsCategory
    local only = {}
    for id, info in pairs(maps) do
      if Tabs.IsCustom(info) == customs and not (customs and Tabs.DlcIds[id]) then
        only[id] = info
      end
    end
    CoD.mapsTable = only
    if customs then
      perController.mapCategory = 0
    end
    local ok, result = false, nil
    if customs then
      ok, result = pcall(prepare, controller, list)
    else
      ok, result = pcall(Tabs.WithBonus, prepare, controller, list, perController)
    end
    if ok and not customs and perController.mapCategory == Tabs.dlcCategory and type(result) == "table" then
      local official = {}
      for id, info in pairs(maps) do
        if not Tabs.IsCustom(info) and Tabs.DlcBonusIds[id] then
          official[id] = info
        end
      end
      if next(official) ~= nil then
        CoD.mapsTable = official
        perController.mapCategory = Tabs.bonusCategory
        local added, rows = pcall(prepare, controller, list)
        perController.mapCategory = Tabs.dlcCategory
        if added and type(rows) == "table" then
          for _, row in ipairs(rows) do
            result[#result + 1] = row
          end
        end
      end
      local extra = {}
      for id, info in pairs(maps) do
        if Tabs.IsCustom(info) and Tabs.DlcIds[id] then
          extra[id] = info
        end
      end
      if next(extra) ~= nil then
        CoD.mapsTable = extra
        perController.mapCategory = CoD.CONTENT_ORIGINAL_MAP_INDEX or 0
        local added, rows = pcall(prepare, controller, list)
        perController.mapCategory = Tabs.dlcCategory
        if added and type(rows) == "table" then
          for _, row in ipairs(rows) do
            result[#result + 1] = row
          end
        end
      end
    end
    CoD.mapsTable = maps
    if customs then
      perController.mapCategory = Tabs.CustomsCategory
    end
    if ok and type(result) == "table" then
      Try("variant order", Tabs.VariantsAfterOriginals, result)
    end
    if not ok then
      error(result)
    end
    return result
  end
end
