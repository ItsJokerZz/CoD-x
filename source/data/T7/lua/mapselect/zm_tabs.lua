do
  local function TabOf(info)
    if Tabs.IsCustom(info) then
      return "custom"
    end
    return "standard"
  end

  local function TabTable(maps, tab)
    local only = {}
    for id, info in pairs(maps) do
      if type(info) == "table" and info.session_mode == Tabs.Zombies() and TabOf(info) == tab then
        only[id] = info
      end
    end
    return only
  end

  function Tabs.Current(controller)
    return Tabs.current[controller or 0] or "standard"
  end

  local function StartingTab(controller)
    local mapName = Engine.DvarString(nil, "ui_mapname")
    local info = type(CoD.mapsTable) == "table" and CoD.mapsTable[mapName] or nil
    if type(info) == "table" and info.session_mode == Tabs.Zombies() then
      return TabOf(info)
    end
    return Tabs.Current(controller)
  end

  DataSources.CoDxMapTabs = DataSourceHelpers.ListSetup("CoDxMapTabs", function(controller)
    local list = {}
    local current = Tabs.Current(controller)
    table.insert(list, {
      models = { tabIcon = CoD.buttonStrings.shoulderl },
      properties = { m_mouseDisabled = true },
    })
    for _, tab in ipairs(Tabs.TabOrder) do
      table.insert(list, {
        models = { tabName = CoDxText(tab.label), tabIcon = "", codxTab = tab.id },
        properties = { tabId = tab.id, selectIndex = tab.id == current },
      })
    end
    table.insert(list, {
      models = { tabIcon = CoD.buttonStrings.shoulderr },
      properties = { m_mouseDisabled = true },
    })
    return list
  end, true)

  function Tabs.Choosing(controller)
    local perController = CoD.perController ~= nil and CoD.perController[controller] or nil
    return perController ~= nil and perController.choosingZMPlaylist == true
  end

  function Tabs.StockMaps()
    local stock = {}
    for id, info in pairs(CoD.mapsTable or {}) do
      if not Tabs.IsCustom(info) then
        stock[id] = info
      end
    end
    return stock
  end

  function Tabs.OwnRows(prepare, controller, list)
    rawset(_G, "CoDxMapsAsked", nil)
    local rows = nil
    if type(CoD.mapsTable) == "table" then
      rows = Tabs.BuildWith(Tabs.StockMaps(), prepare, controller, list)
    else
      rows = prepare(controller, list)
    end
    return rows, rawget(_G, "CoDxMapsAsked") == true
  end

  function Tabs.BuildWith(maps, prepare, ...)
    local full = CoD.mapsTable
    CoD.mapsTable = maps
    local ok, a, b, c = pcall(prepare, ...)
    CoD.mapsTable = full
    if not ok then
      error(a)
    end
    return a, b, c
  end

  function Tabs.WrapMapsList()
    local source = DataSources.ZMMapsList
    if type(source) ~= "table" or type(source.prepare) ~= "function" or source.codxWrapped then
      return false
    end
    local prepare = source.prepare
    source.codxWrapped = true
    source.prepare = function(controller, ...)
      if type(CoD.mapsTable) == "table" and mod_owns("ZMMapSelection") then
        WarnOnce("zm owned", "the loaded mod has its own zm map menu, custom maps are left to it")
        return Tabs.BuildWith(Tabs.StockMaps(), prepare, controller, ...)
      end
      if type(controller) ~= "number" or Tabs.Choosing(controller) or type(CoD.mapsTable) ~= "table" then
        return prepare(controller, ...)
      end
      Tabs.EnsureCustomEntries()
      return Tabs.BuildWith(TabTable(CoD.mapsTable, Tabs.Current(controller)), prepare, controller, ...)
    end
    return true
  end

  function Tabs.AddTabs(menu, controller)
    if menu.CodxTabBar ~= nil or menu.MapList == nil or Tabs.Choosing(controller) then
      return
    end
    local count = #Tabs.CustomList("zm")
    if count == 0 then
      Tabs.current[controller] = "standard"
      return
    end
    if CoD.FE_TabBar == nil then
      try_require("ui.uieditor.widgets.Lobby.Common.FE_TabBar")
    end
    if CoD.FE_TabBar == nil then
      return
    end
    Tabs.EnsureCustomEntries()
    Tabs.current[controller] = StartingTab(controller)

    local bar = CoD.FE_TabBar.new(menu, controller)
    bar:setLeftRight(true, false, 0, 2497)
    bar:setTopBottom(true, false, 92, 133)
    bar.Tabs.grid:setHorizontalCount(5)
    bar.Tabs.grid:setDataSource("CoDxMapTabs")
    menu:addElement(bar)
    menu.CodxTabBar = bar

    menu.MapList:setTopBottom(true, false, 142, 548)

    local watcher = LUI.UIElement.new()
    menu:addElement(watcher)
    watcher:linkToElementModel(bar.Tabs.grid, "codxTab", true, function(model)
      local tab = Engine.GetModelValue(model)
      if type(tab) ~= "string" or tab == "" or tab == Tabs.Current(controller) then
        return
      end
      Tabs.current[controller] = tab
      Tabs.firstRowOnce = true
      menu.MapList:updateDataSource()
    end)

    menu.MapList:updateDataSource()
  end

  function Tabs.WrapMenu()
    if Tabs.menuWrapped or LUI.createMenu == nil or type(LUI.createMenu.ZMMapSelection) ~= "function" then
      return false
    end
    local create = LUI.createMenu.ZMMapSelection
    Tabs.menuWrapped = true
    LUI.createMenu.ZMMapSelection = function(controller, ...)
      if mod_owns("ZMMapSelection") then
        return create(controller, ...)
      end
      local choosing = Tabs.Choosing(controller)
      Try("button hooks", Tabs.WrapButtons, false)
      local menu = nil
      if choosing then
        menu = create(controller, ...)
      else
        menu = Tabs.NoStockCounter(Tabs.CreateWithRefresh, create, controller, "zm", ...)
      end
      if menu ~= nil then
        Try("tabs", Tabs.AddTabs, menu, controller)
        if menu.MapList ~= nil then
          menu.MapList.loopEdges = true
        end
        if not choosing then
          Try("zm list bar", Tabs.ListBar, menu, menu.MapList, function() return Tabs.zmRowIds end, function() return Tabs.ItemMapId(menu.MapList) end, Tabs.MpLook.rowHeight)
          Try("refresh button", Tabs.AddRefreshButton, menu, controller, "zm", true)
          Try("description", Tabs.ScrollDescription, menu)
          Try("tile marquee", Tabs.AttachTileTitle, menu)
          Tabs.AttachButtons(menu.MapList, 0)
          Try("square watch", Tabs.WatchSquare, menu, "zm", menu.CodxSquareElement or menu.MapList, controller)
        end
      end
      return menu
    end
    return true
  end
end
