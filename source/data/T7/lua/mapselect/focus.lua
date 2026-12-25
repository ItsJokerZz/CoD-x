do
  local function HookListFocus(menu, list, watch)
    if not IsElement(list) or list.codxFocusHook ~= nil or type(list.registerEventHandler) ~= "function" then
      return
    end
    local handlers = list.m_eventHandlers
    if type(handlers) ~= "table" then
      WarnOnce("no handlers " .. watch.kind, "the " .. watch.kind .. " map list has no focus events")
      return
    end
    local stock = handlers.list_item_gain_focus
    if stock == nil and watch.kind == "zm" then
      WarnOnce("no focus handler", "the zm map list has no focus events")
      return
    end
    list.codxFocusHook = true
    list:registerEventHandler("list_item_gain_focus", function(element, event)
      local result = nil
      if type(stock) == "function" then
        result = stock(element, event)
      end
      local id = Tabs.ItemMapId(element)
      if id ~= nil then
        watch.focusedId = id
      end
      Try("square prompt", Tabs.ShowSquare, menu, watch, element)
      Try("map badges", Tabs.ShowBadges, menu, watch, element)
      Try("mp description", Tabs.ScrollMapDescription, menu, watch)
      return result
    end)
  end

  function Tabs.WatchSquare(menu, kind, element, controller)
    if not IsElement(menu) then
      return
    end
    local watch = Tabs.squareMenus[menu]
    if watch == nil then
      watch = { kind = kind, element = element or menu, controller = controller }
      Tabs.squareMenus[menu] = watch
      pcall(LUI.OverrideFunction_CallOriginalSecond, menu, "close", function()
        Tabs.squareMenus[menu] = nil
      end)
    end
    Try("focus hook", HookListFocus, menu, Tabs.MapListOf(menu, kind), watch)
    Tabs.UpdateSquare(menu)
    Try("map badges", Tabs.ShowBadges, menu, watch)
  end

  function Tabs.RefreshSquares()
    for menu, watch in pairs(Tabs.squareMenus) do
      Try("square prompt", Tabs.ShowSquare, menu, watch)
      Try("map badges", Tabs.ShowBadges, menu, watch)
      Try("mp description", Tabs.ScrollMapDescription, menu, watch)
      Tabs.AttachButtons(Tabs.MapListOf(menu, watch.kind), 0)
    end
  end

  local function SquareDown(model)
    local flags = Enum ~= nil and Enum.LUIButtonFlags or nil
    local bits = CoD.BitUtility
    if model == nil or type(flags) ~= "table" or flags.FLAG_DOWN == nil or type(bits) ~= "table" or
      type(bits.IsBitwiseAndNonZero) ~= "function" then
      return true
    end
    local ok, value = pcall(Engine.GetModelValue, model)
    if not ok or type(value) ~= "number" then
      return true
    end
    local okBit, down = pcall(bits.IsBitwiseAndNonZero, value, flags.FLAG_DOWN)
    return not okBit or down == true
  end

  local function SquarePress(menu, controller, model)
    local watch = Tabs.squareMenus[menu]
    if watch == nil or menu.occludedBy ~= nil or not SquareDown(model) then
      return false
    end
    local map = Tabs.FocusedCustom(nil, menu, watch.kind, controller or watch.controller)
    if map == nil then
      return false
    end
    Tabs.AskUninstall(menu, controller or watch.controller, map, watch.kind)
    return true
  end

  function Tabs.WrapButtonPress()
    local class = CoD.Menu
    if Tabs.pressWrapped or type(class) ~= "table" or type(class.HandleButtonPress) ~= "function" then
      return Tabs.pressWrapped == true
    end
    local handle = class.HandleButtonPress
    Tabs.pressWrapped = true
    class.HandleButtonPress = function(menu, controller, button, model, ...)
      if button == Tabs.SquareButton() and IsElement(menu) and Tabs.squareMenus[menu] ~= nil then
        local ok, used = Try("square press", SquarePress, menu, controller, model)
        if ok and used then
          if model ~= nil then
            pcall(Engine.SetModelValue, model, 0)
          end
          return
        end
      end
      return handle(menu, controller, button, model, ...)
    end
    return true
  end

  function Tabs.AddUninstallButton(menu, controller, kind)
    if menu == nil or menu.CodxUninstall ~= nil or type(menu.AddButtonCallbackFunction) ~= "function" then
      return
    end
    menu.CodxUninstall = true
    local action, condition = Tabs.SquareFunctions(kind, nil, nil)
    menu:AddButtonCallbackFunction(menu, controller, Tabs.SquareButton(), Tabs.UninstallKey, action, condition, false)
  end
end
