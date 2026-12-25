do
  local function LobbyTick()
    Try("start check", Tabs.WrapLaunch)
    Try("map location", Tabs.SyncMapLocation)
    local menu = Tabs.LobbyMenu()
    if menu ~= nil and not Tabs.CardOwned() then
      Try("map card", Tabs.SyncMapCard, menu)
      Try("card title", Tabs.AttachCardTitle, menu)
      Try("card tag", Tabs.CardTag, menu)
      Try("card picture", Tabs.CardPicture, menu)
    end
  end

  local function Install()
    Try("map values", Tabs.WrapMapValue)
    Try("saved map", Tabs.WrapSavedMap)
    Tabs.listPrepareWrapped = Tabs.WrapListPrepare()
    Tabs.WrapMapsList()
    Tabs.WrapCombatRecord()
    Tabs.WrapMenu()
    Tabs.WrapChangeMap()
    Try("press hook", Tabs.WrapButtonPress)
    Try("button hooks", Tabs.WrapButtons, true)
    Tabs.EnsureCustomEntries()
    local lists = type(DataSources.ZMMapsList) == "table" and DataSources.ZMMapsList.codxWrapped == true
    return Tabs.listPrepareWrapped == true and Tabs.menuWrapped and Tabs.changeMapWrapped == true and lists and
      Tabs.pressWrapped == true
  end

  Tabs.installed = Install()
  flush()

  local tick = rawget(_G, "CoDxTick")
  rawset(_G, "CoDxTick", function()
    if not Tabs.installed and Install() then
      Tabs.installed = true
    end
    Try("button hooks", Tabs.WrapButtons, false)
    Try("list prepare", Tabs.WrapListPrepare)
    Try("list hooks", list_hooks_ensure)
    Try("menu redirects", menu_redirects_ensure)
    Try("saved map", Tabs.WrapSavedMap)
    Try("square refresh", Tabs.RefreshSquares)
    Try("lobby card", LobbyTick)
    pcall(flush)
    if tick ~= nil then
      tick()
    end
  end)

  Engine.SetDvar("codx_mapselect_done", 1)
end
