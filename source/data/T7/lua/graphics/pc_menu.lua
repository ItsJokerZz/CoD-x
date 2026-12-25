do
  local squareButton = nil
  local triangleButton = nil
  pcall(function()
    squareButton = enum.LUIButton.LUI_KEY_XBX_PSSQUARE
    triangleButton = enum.LUIButton.LUI_KEY_XBY_PSTRIANGLE
  end)

  local building = false
  local pcWidgets = {
    { name = "OptionDropdown", children = { "frameOutline" } },
    { name = "OptionDropdownItem", children = {} },
    { name = "GenericClickButton", children = {} },
  }

  function Graphics.EnsureWidgets()
    local live = LiveCod()
    for _, entry in ipairs(pcWidgets) do
      local widget = rawget(live, entry.name)
      local make = type(widget) == "table" and rawget(widget, "new") or nil
      if type(make) == "function" and not wrapper_present(make, "with_pc") then
        local wrapped = WithPC(function(...)
          local element = make(...)
          if element ~= nil then
            for _, child in ipairs(entry.children) do
              local read, have = pcall(function()
                return element[child]
              end)
              if read and have == nil then
                pcall(StandIn, element, child)
              end
            end
          end
          return element
        end)
        rawset(widget, "new", wrapped)
        wrapper_mark(wrapped, "with_pc", make)
      end
    end
  end

  local function SetKeyShortcut(menu, button, key)
    if menu == nil or menu.buttonModel == nil then
      return
    end
    local model = engine.GetModel(menu.buttonModel, button)
    if model ~= nil then
      engine.SetModelValue(engine.CreateModel(model, "KeyShortcut"), key)
    end
  end

  function Graphics.EnsureMenuCallbacks()
    local menuType = rawget(LiveCod(), "Menu")
    if type(menuType) ~= "table" or rawget(menuType, "codxGraphicsCallbacks") == true then
      return
    end
    local addCallback = rawget(menuType, "AddButtonCallbackFunction")
    if type(addCallback) ~= "function" then
      return
    end
    rawset(menuType, "codxGraphicsCallbacks", true)
    rawset(menuType, "AddButtonCallbackFunction", function(menu, element, controller, button, keyShortcut, action, label, ...)
      if building and keyShortcut == "F" then
        return
      end
      if building and keyShortcut == "R" and button == triangleButton and squareButton ~= nil then
        local result = { addCallback(menu, element, controller, squareButton, keyShortcut, action,
          function(labelElement, labelMenu)
            menuType.SetButtonLabel(labelMenu, squareButton, "MENU_RESET_TO_DEFAULT")
            return true
          end, ...) }
        pcall(SetKeyShortcut, menu, squareButton, keyShortcut)
        return unpackValues(result)
      end
      return addCallback(menu, element, controller, button, keyShortcut, action, label, ...)
    end)
  end

  Graphics.consoleMenu = rawget(Graphics.createMenu, "StartMenu_Options_Graphics")

  function Graphics.OpenPC(controller, ...)
    building = true
    local ok, menu = pcall(Graphics.pcMenu, controller, ...)
    if not ok or menu == nil then
      Graphics.Report("the PC graphics menu did not build, loading its files again: " .. tostring(menu))
      pcall(Graphics.Ensure)
      ok, menu = pcall(Graphics.pcMenu, controller, ...)
    end
    building = false
    if not ok or menu == nil then
      Graphics.Report("the PC graphics menu did not build, the console menu opened instead: " .. tostring(menu))
      if type(Graphics.consoleMenu) == "function" then
        return Graphics.consoleMenu(controller, ...)
      end
      return nil
    end
    local live = LiveLui()
    if type(live.OverrideFunction_CallOriginalSecond) == "function" then
      live.OverrideFunction_CallOriginalSecond(menu, "close", function()
        pcall(engine.Exec, controller, "updategamerprofile")
      end)
    end
    return menu
  end

  function Graphics.OpenConsoleAsPC(controller, ...)
    return Graphics.OpenPC(controller, ...)
  end
end
