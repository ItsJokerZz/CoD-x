Tabs.mpCurrent = {}
Tabs.DlcIds = { mp_firingrange = true, mp_jungle = true, mp_mountain = true, mp_slums = true }
Tabs.DlcBonusIds = { mp_firingrange2 = true, mp_jungle2 = true, mp_mountain2 = true, mp_slums2 = true }

function Tabs.CountDlcBonus()
  local count = 0
  if type(CoD.mapsTable) == "table" then
    for id, info in pairs(CoD.mapsTable) do
      if Tabs.DlcBonusIds[id] and not Tabs.IsCustom(info) and info.session_mode == CoD.gameModeEnum then
        count = count + 1
      end
    end
  end
  return count
end

function Tabs.CountCustoms(dlc)
  local count = 0
  if type(CoD.mapsTable) ~= "table" then
    return 0
  end
  for id, info in pairs(CoD.mapsTable) do
    if Tabs.IsCustom(info) and info.session_mode == CoD.gameModeEnum and (Tabs.DlcIds[id] == true) == dlc then
      count = count + 1
    end
  end
  return count
end

function Tabs.MpTabList(controller)
  local list = { { id = "standard", label = "CODX_MAPS_STANDARD_CAPS", category = CoD.CONTENT_ORIGINAL_MAP_INDEX or 0 } }
  local dlc = Tabs.CountCategory(controller, Tabs.dlcCategory)
  if dlc == nil or dlc > 0 or Tabs.CountCustoms(true) > 0 or Tabs.CountDlcBonus() > 0 then
    list[#list + 1] = { id = "dlc", label = "CODX_MAPS_DLC_CAPS", category = Tabs.dlcCategory }
  end
  if Tabs.CountCustoms(false) > 0 then
    list[#list + 1] = { id = "custom", label = "CODX_MAPS_CUSTOM_CAPS", category = Tabs.CustomsCategory }
  end
  return list
end

function Tabs.MpTabOf(controller, id)
  for _, tab in ipairs(Tabs.MpTabList(controller)) do
    if tab.id == id then
      return tab
    end
  end
  return nil
end

DataSources.CoDxMpMapTabs = DataSourceHelpers.ListSetup("CoDxMpMapTabs", function(controller)
  local list = {}
  local current = Tabs.mpCurrent[controller] or "standard"
  table.insert(list, { models = { tabIcon = CoD.buttonStrings.shoulderl }, properties = { m_mouseDisabled = true } })
  for _, tab in ipairs(Tabs.MpTabList(controller)) do
    table.insert(list, {
      models = { tabName = CoDxText(tab.label), tabIcon = "", codxTab = tab.id },
      properties = { tabId = tab.id, selectIndex = tab.id == current },
    })
  end
  table.insert(list, { models = { tabIcon = CoD.buttonStrings.shoulderr }, properties = { m_mouseDisabled = true } })
  return list
end, true)

function Tabs.MpStartTab(controller)
  local info = type(CoD.mapsTable) == "table" and CoD.mapsTable[Engine.DvarString(nil, "ui_mapname")] or nil
  local current = Engine.DvarString(nil, "ui_mapname")
  if Tabs.IsCustom(info) and Tabs.DlcIds[current] and Tabs.MpTabOf(controller, "dlc") ~= nil then
    return "dlc"
  end
  if Tabs.IsCustom(info) and Tabs.MpTabOf(controller, "custom") ~= nil then
    return "custom"
  end
  if type(info) == "table" and tonumber(info.dlc_pack) ~= nil and tonumber(info.dlc_pack) > 0 and Tabs.MpTabOf(controller, "dlc") ~= nil then
    local perController = CoD.perController[controller]
    local was = perController.mapCategory
    perController.mapCategory = Tabs.dlcCategory
    local ok, rows = pcall(Tabs.mapsPrepare, controller, Tabs.lists.ChangeMapMaps)
    perController.mapCategory = was
    if ok and type(rows) == "table" then
      for _, row in ipairs(rows) do
        if Tabs.RowMapId(row) == info.id or (type(row) == "table" and Tabs.RowMapId(row) == Engine.DvarString(nil, "ui_mapname")) then
          return "dlc"
        end
      end
    end
  end
  return "standard"
end

function Tabs.MpSelectTab(menu, controller, id)
  local tab = Tabs.MpTabOf(controller, id) or Tabs.MpTabOf(controller, "standard")
  local perController = CoD.perController[controller]
  if Tabs.mpCurrent[controller] ~= nil and Tabs.mpCurrent[controller] ~= tab.id then
    Tabs.firstRowOnce = true
  end
  Tabs.mpCurrent[controller] = tab.id
  perController.mapCategory = tab.category
  pcall(menu.mapList.updateDataSource, menu.mapList)
end

function Tabs.MpPrimeTab(controller)
  local okStart, start = pcall(Tabs.MpStartTab, controller)
  local tab = Tabs.MpTabOf(controller, okStart and start or "standard") or Tabs.MpTabOf(controller, "standard")
  local perController = CoD.perController ~= nil and CoD.perController[controller] or nil
  if tab == nil or type(perController) ~= "table" then
    return
  end
  Tabs.mpCurrent[controller] = tab.id
  perController.mapCategory = tab.category
  Tabs.mpActive = true
end

function Tabs.MpEnterMaps(menu, controller)
  for _, step in ipairs({
    function() SetLoseFocusToElement(menu, "mapCategoriesList", controller) end,
    function() MakeElementNotFocusable(menu, "mapCategoriesList", controller) end,
    function() MakeElementFocusable(menu, "mapList", controller) end,
    function() SetFocusToElement(menu, "mapList", controller) end,
    function() SetState(menu, "SelectingMap") end,
    function()
      if not menu.mapList:isInFocus() then
        menu.mapList:processEvent({ name = "gain_focus", controller = controller })
      end
    end,
  }) do
    local ok, err = pcall(step)
    if not ok then
      WarnOnce("mp tabs enter " .. tostring(err), "mp tabs: entering the map list failed: " .. tostring(err))
    end
  end
  menu.CodxMpEntered = true
end

Tabs.MpLook = { left = 451, top = 131, width = 765, height = 322, chipLeft = 463, chipTop = 405, band = 58, bandAlpha = 0.35,
  rowHeight = 34, barGap = 10, barWidth = 5, thumbMin = 18, barLeft = 436, mpListTop = 145, mpListBottom = 620, listBottom = 620, headerTop = 474, headerLeft = 455 }

function Tabs.MpLayout(menu)
  local look = Tabs.MpLook
  local info = menu.mapInfo
  if not IsElement(info) then
    WarnOnce("mp layout info", "mp tabs: the map info panel was not found")
    return
  end
  local image = IsElement(info.image) and info.image or (Tabs.LargestImage(info, 0))
  local title = info.TitleBox
  local okI, il, it, ir = pcall(info.getLocalRect, info)
  local okP, pl, pt = false, 0, 0
  if IsElement(image) then
    okP, pl, pt = pcall(image.getLocalRect, image)
  end
  if not okI or not okP or type(il) ~= "number" or type(pl) ~= "number" then
    return
  end
  local shiftX = look.left - (il + pl)
  info:setLeftRight(true, false, il + shiftX, ir + shiftX)
  local newLeft = il + shiftX
  local newTop = it
  pt = look.top - it
  image:setLeftRight(true, false, pl, pl + look.width)
  image:setTopBottom(true, false, pt, pt + look.height)
  if IsElement(info.Border) then
    info.Border:setAlpha(0)
  end
  local band = LUI.UIImage.new()
  pcall(function()
    band:setImage(RegisterImage("white"))
  end)
  band:setRGB(0, 0, 0)
  band:setAlpha(look.bandAlpha)
  band:setLeftRight(true, false, pl, pl + look.width)
  band:setTopBottom(true, false, pt + look.height - look.band, pt + look.height)
  if IsElement(title) then
    LUI.UIElement.addElementBefore(band, title)
    local okT, tl, tt, tr, tb = pcall(title.getLocalRect, title)
    if okT and type(tl) == "number" then
      local x = look.chipLeft - newLeft
      local y = look.chipTop - newTop
      title:setLeftRight(true, false, x, x + (tr - tl))
      title:setTopBottom(true, false, y, y + (tb - tt))
    end
  else
    info:addElement(band)
  end
  local header = LUI.UIText.new()
  header:setLeftRight(true, false, look.headerLeft, look.headerLeft + 600)
  header:setTopBottom(true, false, look.headerTop, look.headerTop + 22)
  header:setTTF("fonts/default.ttf")
  header:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
  header:setText(CoDxText("CODX_MODS_DESCRIPTION_CAPS"))
  menu:addElement(header)
end

function Tabs.AddMpTabs(menu, controller)
  if menu.CodxTabBar ~= nil or not IsElement(menu.mapList) or not IsElement(menu.mapCategoriesList) then
    WarnOnce("mp tabs missing", "mp tabs: the map menu has no category or map list")
    return
  end
  if CoD.FE_TabBar == nil then
    try_require("ui.uieditor.widgets.Lobby.Common.FE_TabBar")
  end
  if CoD.FE_TabBar == nil then
    WarnOnce("mp tabs bar", "mp tabs: the tab bar widget is not loaded")
    return
  end
  Tabs.MpSelectTab(menu, controller, Tabs.MpStartTab(controller))

  local catLeft = menu.mapCategoriesList:getLocalRect()
  local listLeft, listTop, listRight, listBottom = menu.mapList:getLocalRect()
  menu.mapCategoriesList:setAlpha(0)
  if type(catLeft) == "number" and type(listLeft) == "number" and type(listRight) == "number" then
    menu.mapList:setLeftRight(true, false, catLeft, catLeft + (listRight - listLeft))
  end
  if type(listTop) == "number" and type(listBottom) == "number" and listTop < 142 then
    menu.mapList:setTopBottom(true, false, 142, 142 + (listBottom - listTop))
  end

  local bar = CoD.FE_TabBar.new(menu, controller)
  bar:setLeftRight(true, false, 0, 2497)
  bar:setTopBottom(true, false, 92, 133)
  bar.Tabs.grid:setHorizontalCount(5)
  bar.Tabs.grid:setDataSource("CoDxMpMapTabs")
  menu:addElement(bar)
  menu.CodxTabBar = bar

  local watcher = LUI.UIElement.new()
  menu:addElement(watcher)
  watcher:linkToElementModel(bar.Tabs.grid, "codxTab", true, function(model)
    local tab = Engine.GetModelValue(model)
    if type(tab) ~= "string" or tab == "" or tab == Tabs.mpCurrent[controller] then
      return
    end
    Tabs.MpSelectTab(menu, controller, tab)
    Tabs.MpEnterMaps(menu, controller)
    menu:addElement(LUI.UITimer.newElementTimer(50, true, function()
      Tabs.MpEnterMaps(menu, controller)
    end))
  end)

  Tabs.mpActive = true
  Try("mp layout", Tabs.MpLayout, menu)
  Try("mp list bar", Tabs.ListBar, menu, menu.mapList, function() return Tabs.mpRowIds end, function() return Tabs.ItemMapId(menu.mapList) end, Tabs.MpLook.rowHeight,
    { top = Tabs.MpLook.mpListTop, bottom = Tabs.MpLook.mpListBottom })
  if LUI.OverrideFunction_CallOriginalSecond ~= nil then
    pcall(LUI.OverrideFunction_CallOriginalSecond, menu, "close", function()
      Tabs.mpActive = false
    end)
  end
  Tabs.MpEnterMaps(menu, controller)
  local tries = 0
  local settle = LUI.UITimer.newElementTimer(150, false, function(event)
    tries = tries + 1
    local active = menu.mapList.activeWidget
    local okFocus, focused = false, false
    if IsElement(active) then
      okFocus, focused = pcall(active.isInFocus, active)
    end
    if okFocus and focused then
      tries = 20
    elseif tries < 20 then
      Tabs.MpEnterMaps(menu, controller)
    end
    if tries >= 20 and IsElement(menu.CodxMpSettle) then
      menu.CodxMpSettle:close()
      menu.CodxMpSettle = nil
    end
  end)
  menu.CodxMpSettle = settle
  menu:addElement(settle)
  menu:addElement(LUI.UITimer.newElementTimer(200, false, function()
    if not menu.CodxMpEntered or type(IsSelfInState) ~= "function" then
      return
    end
    local ok, selecting = pcall(IsSelfInState, menu, "SelectingMap")
    if ok and selecting == false and not menu.CodxMpClosing then
      menu.CodxMpClosing = true
      pcall(GoBack, menu, controller)
    end
  end))
end

function Tabs.WrapChangeMap()
  if Tabs.changeMapWrapped or LUI.createMenu == nil or type(LUI.createMenu.ChangeMap) ~= "function" then
    return false
  end
  local create = LUI.createMenu.ChangeMap
  Tabs.changeMapWrapped = true
  LUI.createMenu.ChangeMap = function(controller, ...)
    if mod_owns("ChangeMap") then
      return create(controller, ...)
    end
    local campaign = CoD.isCampaign == true
    Try("button hooks", Tabs.WrapButtons, false)
    local menu = nil
    local used = {}
    if campaign then
      menu = create(controller, ...)
    else
      Try("mp start tab", Tabs.MpPrimeTab, controller)
      menu, used = Tabs.NoStockCounter(Tabs.CreateWithRefresh, create, controller, "mp", ...)
      used = used or {}
    end
    if menu ~= nil and not campaign then
      if not used[Tabs.SquareButton()] then
        Try("uninstall button", Tabs.AddUninstallButton, menu, controller, "mp")
      end
      if not used[Enum.LUIButton.LUI_KEY_XBY_PSTRIANGLE] then
        Try("refresh button", Tabs.AddRefreshButton, menu, controller, "mp", true)
      end
      Try("mp tabs", Tabs.AddMpTabs, menu, controller)
      Tabs.AttachButtons(menu.mapList, 0)
      Try("title bar", Tabs.AttachTitleBar, menu)
      if not used[Tabs.SquareButton()] then
        Try("square watch", Tabs.WatchSquare, menu, "mp", menu, controller)
      end
    end
    return menu
  end
  return true
end

Tabs.dlcCategory = 10000
Tabs.bonusCategory = 10001
