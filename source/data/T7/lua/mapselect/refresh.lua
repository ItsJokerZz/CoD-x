do
  local function Refresh(menu, controller, kind)
    local ok, focused = pcall(Tabs.FocusedCustom, nil, menu, kind, controller)
    Tabs.keepMap = ok and type(focused) == "table" and focused.id or nil
    local timed, now = pcall(Engine.milliseconds)
    Tabs.keepUntil = (timed and type(now) == "number" and now or 0) + 3000
    Tabs.pending = { menu = menu, controller = controller, kind = kind }
    Engine.SetDvar("codx_usermaps_refresh", 1)
  end

  local function RelinkPrompts(menu, controller)
    if menu.buttonModel == nil then
      return
    end
    for _, name in ipairs({ "MenuFrame", "frame", "feFooterContainer" }) do
      local frame = menu[name]
      if frame ~= nil and type(frame.setModel) == "function" then
        frame:setModel(menu.buttonModel, controller)
      end
    end
  end

  local function OnCustoms(controller, kind)
    if kind == "zm" then
      return Tabs.Current(controller) == "custom"
    end
    local perController = CoD.perController ~= nil and CoD.perController[controller] or nil
    return type(perController) == "table" and perController.mapCategory == Tabs.CustomsCategory
  end

  local function WatchRefreshPrompt(menu, controller, kind)
    if menu.CodxRefreshWatch ~= nil or LUI.UITimer == nil then
      return
    end
    menu.CodxRefreshWatch = OnCustoms(controller, kind)
    menu:registerEventHandler("codx_refresh_prompt", function(element, event)
      local now = OnCustoms(controller, kind)
      if now ~= menu.CodxRefreshWatch then
        menu.CodxRefreshWatch = now
        pcall(CoD.Menu.UpdateButtonShownState, menu, menu, controller, Enum.LUIButton.LUI_KEY_XBY_PSTRIANGLE)
      end
      return true
    end)
    menu:addElement(LUI.UITimer.new(250, "codx_refresh_prompt", false, menu))
  end

  function Tabs.AddRefreshButton(menu, controller, kind, relink)
    if menu == nil or menu.CodxRefresh ~= nil or type(menu.AddButtonCallbackFunction) ~= "function" then
      return
    end
    local button = Enum.LUIButton.LUI_KEY_XBY_PSTRIANGLE
    menu.CodxRefresh = true
    menu:AddButtonCallbackFunction(menu, controller, button, Tabs.RefreshKey,
      function(element, owner, pressedBy)
        if not OnCustoms(pressedBy or controller, kind) then
          return false
        end
        Refresh(menu, pressedBy or controller, kind)
        return true
      end,
      function(element, owner)
        if not OnCustoms(controller, kind) then
          return false
        end
        CoD.Menu.SetButtonLabel(owner, button, "MENU_REFRESH")
        return true
      end,
      false)
    if relink then
      pcall(RelinkPrompts, menu, controller)
      pcall(CoD.Menu.UpdateButtonShownState, menu, menu, controller, button)
    end
    pcall(WatchRefreshPrompt, menu, controller, kind)
  end

  function Tabs.CreateWithRefresh(create, controller, kind, ...)
    local class = CoD.Menu
    local add = type(class) == "table" and class.AddButtonCallbackFunction or nil
    if type(add) ~= "function" then
      return create(controller, ...)
    end
    local target = nil
    local square = false
    local used = {}
    local ours = false
    class.AddButtonCallbackFunction = function(menu, element, buttonController, button, keyShortcut, action, condition, ...)
      if button ~= nil and not ours then
        used[button] = true
      end
      if kind == "zm" and not square and button == Tabs.SquareButton() then
        square = true
        action, condition = Tabs.SquareFunctions(kind, action, condition)
        if keyShortcut == nil then
          keyShortcut = Tabs.UninstallKey
        end
        if IsElement(menu) then
          menu.CodxSquareElement = element
        end
      end
      local a, b, c = add(menu, element, buttonController, button, keyShortcut, action, condition, ...)
      if target == nil and menu ~= nil then
        target = menu
        ours = true
        Try("refresh button", Tabs.AddRefreshButton, menu, controller, kind, false)
        if kind == "mp" then
          Try("uninstall button", Tabs.AddUninstallButton, menu, controller, kind)
        end
        ours = false
      end
      return a, b, c
    end
    local ok, menu = pcall(create, controller, ...)
    class.AddButtonCallbackFunction = add
    if not ok then
      Warn("the " .. kind .. " map menu failed with the CoD-x buttons, opening it without them: " .. tostring(menu))
      return create(controller, ...), {}
    end
    return menu, used
  end

  local function HasCustoms(sessionMode)
    if type(CoD.mapsTable) ~= "table" then
      return false
    end
    for _, info in pairs(CoD.mapsTable) do
      if Tabs.IsCustom(info) and info.session_mode == sessionMode then
        return true
      end
    end
    return false
  end

  local function RefreshZombies(menu, controller)
    if menu.CodxTabBar == nil then
      Tabs.AddTabs(menu, controller)
      return
    end
    if #Tabs.CustomList("zm") == 0 then
      Tabs.current[controller] = "standard"
    end
    menu.CodxTabBar.Tabs.grid:updateDataSource()
    menu.MapList:updateDataSource()
  end

  local function RefreshMultiplayer(menu, controller)
    local perController = CoD.perController ~= nil and CoD.perController[controller] or nil
    if type(perController) == "table" and perController.mapCategory == Tabs.CustomsCategory and
      not HasCustoms(CoD.gameModeEnum) then
      perController.mapCategory = CoD.CONTENT_ORIGINAL_MAP_INDEX or 0
    end
    local lists = { Tabs.lists.ChangeMapCategories, menu.mapCategoriesList, Tabs.lists.ChangeMapMaps, menu.mapList }
    local done = {}
    for index = 1, 4 do
      local list = lists[index]
      if list ~= nil and not done[list] and type(list.updateDataSource) == "function" then
        done[list] = true
        pcall(list.updateDataSource, list)
      end
    end
  end

  function Tabs.Refreshed()
    local pending = Tabs.pending
    Tabs.pending = nil
    if type(Engine.GetGDTMapsTable) == "function" then
      local ok, maps = pcall(Engine.GetGDTMapsTable)
      if ok and type(maps) == "table" then
        CoD.mapsTable = maps
      end
    end
    Tabs.EnsureCustomEntries()
    if type(pending) ~= "table" or pending.menu == nil then
      return
    end
    if pending.kind == "zm" then
      pcall(RefreshZombies, pending.menu, pending.controller)
    else
      pcall(RefreshMultiplayer, pending.menu, pending.controller)
    end
    Tabs.UpdateSquare(pending.menu)
  end

  function Tabs.Uninstalled(id, removed, message)
    local job = Tabs.uninstalling
    Tabs.uninstalling = nil
    Tabs.confirm = nil
    if type(job) ~= "table" or job.id ~= id then
      job = { id = id, name = id, kind = string.sub(tostring(id), 1, 3) == "mp_" and "mp" or "zm", controller = 0 }
    end
    if removed then
      if Engine.DvarString(nil, "ui_mapname") == id and type(SetMap) == "function" then
        pcall(SetMap, job.controller or 0, job.kind == "mp" and "mp_sector" or "zm_zod")
      end
      return
    end
    if job.menu ~= nil then
      Tabs.ShowChoice(job.menu, job.controller or 0, CoDxText("CODX_MAPS_UNINSTALL_FAILED_CAPS"),
        CoDxText("CODX_MAPS_UNINSTALL_FAILED", job.name, CoDxText(tostring(message))), { { label = CoDxText("MENU_OK"), focus = true } })
    end
  end
end
