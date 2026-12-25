do
  function Tabs.FocusedCustom(element, menu, kind, controller)
    local id = nil
    if IsElement(element) and (type(element.mapId) == "string" or type(element.mapName) == "string") then
      id = Tabs.ItemMapId(element)
    end
    if id == nil then
      id = Tabs.ItemMapId(Tabs.MapListOf(menu, kind))
    end
    local watch = IsElement(menu) and Tabs.squareMenus[menu] or nil
    if id == nil and type(watch) == "table" and type(watch.focusedId) == "string" then
      id = watch.focusedId
    end
    if id == nil and kind == "zm" and CoD.perController ~= nil then
      local perController = CoD.perController[controller or 0]
      if type(perController) == "table" and type(perController.zmLobbyEEMapRef) == "string" then
        id = perController.zmLobbyEEMapRef
      end
    end
    Tabs.focusedId = id
    local map = Tabs.CustomById(id)
    if map == nil then
      return nil
    end
    if kind == "mp" and type(IsSelfInState) == "function" then
      local ok, selecting = pcall(IsSelfInState, menu, "SelectingMap")
      if ok and selecting ~= true then
        return nil
      end
    end
    return map
  end

  function Tabs.ShowChoice(menu, controller, title, text, choices, closed)
    local util = CoD.OverlayUtility
    if type(util) ~= "table" or type(util.CreateOverlay) ~= "function" or type(util.Overlays) ~= "table" then
      return false
    end
    if type(DataSources) ~= "table" or type(DataSourceHelpers) ~= "table" then
      return false
    end
    local listName = "CoDxChoice_List"
    local chosen = false
    local overlay = {
      menuName = "SystemOverlay_Compact",
      title = title,
      description = text,
      listDatasource = function()
        DataSources[listName] = DataSourceHelpers.ListSetup(listName, function()
          local items = {}
          for _, choice in ipairs(choices) do
            table.insert(items, {
              models = { displayText = choice.label },
              properties = {
                selectIndex = choice.focus == true,
                action = function(self, element, actionController, param, owner)
                  chosen = true
                  local target = owner
                  if type(target) ~= "table" then
                    target = self
                  end
                  pcall(GoBack, target, actionController or controller)
                  if choice.run ~= nil then
                    pcall(choice.run, actionController or controller)
                  end
                end,
              },
            })
          end
          return items
        end, true)
        return listName
      end,
    }
    if type(util.OverlayTypes) == "table" and util.OverlayTypes.Warning ~= nil then
      overlay.categoryType = util.OverlayTypes.Warning
    end
    if util.GoBackPropertyName ~= nil and type(util.DefaultGoBack) == "function" then
      overlay[util.GoBackPropertyName] = function(...)
        local go_back = util.DefaultGoBack(...)
        return function(...)
          if closed ~= nil and not chosen then
            pcall(closed)
          end
          return go_back(...)
        end
      end
    end
    util.Overlays.CoDxChoice = overlay
    local ok, err = pcall(util.CreateOverlay, controller, menu, "CoDxChoice")
    if not ok then
      Warn("the popup could not be shown: " .. tostring(err))
    end
    return ok
  end

  local function SquareLabel(map)
    if map == nil or Tabs.uninstalling ~= nil then
      return nil
    end
    if Tabs.confirm ~= nil and Tabs.confirm ~= map.id then
      Tabs.confirm = nil
    end
    if Tabs.confirm == map.id then
      return CoDxText("CODX_MAPS_UNINSTALL_AGAIN")
    end
    return CoDxText("CODX_MAPS_UNINSTALL")
  end

  local function PromptState(name)
    local states = Enum ~= nil and Enum.LUIButtonPromptStates or nil
    if type(states) == "table" then
      return states[name]
    end
    return nil
  end

  function Tabs.ShowSquare(menu, watch, element)
    local map = Tabs.FocusedCustom(element, menu, watch.kind, watch.controller)
    local label = SquareLabel(map)
    local button = Tabs.SquareButton()
    if label ~= nil then
      CoD.Menu.SetButtonLabel(menu, button, label)
      local enable = PromptState("FLAG_ENABLE_PROMPTS")
      if enable ~= nil and type(menu.SetButtonPromptState) == "function" then
        menu:SetButtonPromptState(button, enable)
      end
      watch.shown = true
    elseif watch.shown then
      watch.shown = nil
      CoD.Menu.UpdateButtonShownState(watch.element, menu, watch.controller, button)
    end
  end

  function Tabs.UpdateSquare(menu)
    local watch = Tabs.squareMenus[menu]
    if type(watch) == "table" then
      Try("square prompt", Tabs.ShowSquare, menu, watch)
    end
  end

  local function StartUninstall(menu, controller, map, kind)
    Tabs.confirm = nil
    Tabs.pending = { menu = menu, controller = controller, kind = kind }
    Tabs.uninstalling = { id = map.id, name = Tabs.TitleOf(map), kind = kind, controller = controller, menu = menu }
    note("maps: uninstalling " .. map.id)
    Engine.SetDvar("codx_usermaps_delete", map.id)
    local brief = IsElement(menu) and menu.MissionBriefText or nil
    if IsElement(brief) then
      local target = IsElement(brief.textBox) and brief.textBox or brief
      pcall(target.setText, target, CoDxText("CODX_MAPS_UNINSTALLING", Tabs.TitleOf(map)))
    end
    Tabs.UpdateSquare(menu)
  end

  local function ClickTime()
    local clock = rawget(Engine, "milliseconds")
    if type(clock) ~= "function" then
      return nil
    end
    local ok, now = pcall(clock)
    if ok and type(now) == "number" then
      return now
    end
    return nil
  end

  function Tabs.AskUninstall(menu, controller, map, kind)
    if Tabs.uninstalling ~= nil then
      return
    end
    local now = ClickTime()
    if now ~= nil and Tabs.askedAt ~= nil and now >= Tabs.askedAt and now - Tabs.askedAt < 400 then
      return
    end
    Tabs.askedAt = now
    local shown = Tabs.ShowChoice(menu, controller, CoDxText("CODX_MAPS_UNINSTALL_MAP_CAPS"),
      CoDxText("CODX_MAPS_UNINSTALL_ASK", Tabs.TitleOf(map), map.id),
      {
        { label = CoDxText("CODX_MAPS_UNINSTALL"), run = function(choiceController) StartUninstall(menu, choiceController, map, kind) end },
        { label = CoDxText("MENU_CANCEL"), focus = true },
      })
    if shown then
      return
    end
    if Tabs.confirm == map.id then
      StartUninstall(menu, controller, map, kind)
    else
      Tabs.confirm = map.id
    end
    Tabs.UpdateSquare(menu)
  end

  function Tabs.SquareFunctions(kind, stockAction, stockCondition)
    local button = Tabs.SquareButton()
    local action = function(element, menu, controller, ...)
      local map = Tabs.FocusedCustom(element, menu, kind, controller)
      if map ~= nil then
        Tabs.AskUninstall(menu, controller, map, kind)
        return true
      end
      if type(stockAction) == "function" then
        return stockAction(element, menu, controller, ...)
      end
      return false
    end
    local condition = function(element, menu, controller, ...)
      local label = SquareLabel(Tabs.FocusedCustom(element, menu, kind, controller))
      if label ~= nil then
        CoD.Menu.SetButtonLabel(menu, button, label)
        return true
      end
      if type(stockCondition) == "function" then
        return stockCondition(element, menu, controller, ...)
      end
      return false
    end
    return action, condition
  end
end
