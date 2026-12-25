do
  Mouse.WrapWidgets = nil

  if type(Mouse.menuType) == "table" and type(Mouse.menuType.HandleButtonPress) == "function" then
    local handlePress = Mouse.menuType.HandleButtonPress
    Mouse.menuType.HandleButtonPress = function(menu, controller, button, model, ...)
      local ok, handled = pcall(Mouse.HoverInput, controller, button)
      if ok and handled then
        if model ~= nil then
          pcall(engine.SetModelValue, model, 0)
        end
        return
      end
      return handlePress(menu, controller, button, model, ...)
    end
  end

  if type(Mouse.menuType) == "table" and type(Mouse.menuType.AddNavigationHandler) == "function" then
    local addNavigation = Mouse.menuType.AddNavigationHandler
    Mouse.menuType.AddNavigationHandler = function(menu, ...)
      local result = Pack(addNavigation(menu, ...))
      pcall(function()
        local functions = menu.buttonFunctions
        if functions ~= nil then
          local stock = {}
          for button, _value in pairs(Mouse.hoverDirections) do
            stock[button] = functions[button]
          end
          menu.codxStockNav = stock
        end
      end)
      return unpackValues(result, 1, result.n)
    end
  end

  if type(Mouse.menuType) == "table" and type(Mouse.addCallback) == "function" then
    local function AddShortcut(menu, element, controller, button, keyShortcut, fn, condition)
      if type(keyShortcut) ~= "string" or keyShortcut == "" or menu == nil or menu.buttonModel == nil
          or Mouse.pcOnlyButtons[button] then
        return
      end
      local upper = string.upper(keyShortcut)
      if upper ~= "ENTER" and upper ~= "ESCAPE" and button ~= nil then
        local buttonModel = engine.GetModel(menu.buttonModel, button)
        if buttonModel ~= nil then
          local shown = keyShortcut
          if string.len(keyShortcut) > 1 then
            shown = upper
          end
          engine.SetModelValue(engine.CreateModel(buttonModel, "KeyShortcut"), shown)
        end
      end
      if type(controller) == "number" and type(fn) == "function" and not Mouse.handledKeys[upper] and Mouse.enum ~= nil
          and Mouse.enum.LUIButton ~= nil and Mouse.enum.LUIButton.LUI_KEY_NONE ~= nil then
        local wasPC = Mouse.cod.isPC
        local hadHandler = menu.hasButtonActionHandler
        menu.hasButtonActionHandler = true
        Mouse.cod.isPC = true
        local ok = pcall(Mouse.addCallback, menu, element, controller, Mouse.enum.LUIButton.LUI_KEY_NONE, keyShortcut, fn, condition,
          false, nil)
        Mouse.cod.isPC = wasPC
        menu.hasButtonActionHandler = hadHandler
        if not ok then
          return
        end
      end
    end
    Mouse.menuType.AddButtonCallbackFunction = function(menu, element, controller, button, keyShortcut, fn, condition,
        showDisabled, consoleKeys, ...)
      if keyShortcut == nil and not Mouse.cod.isPC and Mouse.enum ~= nil and Mouse.enum.LUIButton ~= nil and button == Mouse.enum.LUIButton.LUI_KEY_START then
        local name = menu ~= nil and menu.menuName or nil
        if name == "Lobby" or name == "BonusModesFlyout" or name == "GameSettingsFlyoutMP" or name == "GameSettingsFlyoutZM"
            or name == "CPResumeGameFlyout" or name == "CPResumeGameFlyoutLAN" or name == "StartMenu_Main" then
          keyShortcut = "M"
        else
          keyShortcut = "O"
        end
      end
      if keyShortcut == nil and not Mouse.cod.isPC and Mouse.enum ~= nil and Mouse.enum.LUIButton ~= nil and button == Mouse.enum.LUIButton.LUI_KEY_XBX_PSSQUARE
          and menu ~= nil and menu.menuName == "Lobby" then
        keyShortcut = "N"
      end
      local result = Pack(Mouse.addCallback(menu, element, controller, button, keyShortcut, fn, condition, showDisabled,
        consoleKeys, ...))
      if not Mouse.cod.isPC then
        pcall(Mouse.AddClick, menu, controller)
        if not consoleKeys then
          pcall(AddShortcut, menu, element, controller, button, keyShortcut, fn, condition)
        end
      end
      pcall(Mouse.RegisterHoverMenu, menu, controller, button)
      return unpackValues(result, 1, result.n)
    end
  end

  if type(Mouse.menuType) == "table" and type(Mouse.menuType.AddButtonPromptModel) == "function" then
    Mouse.menuType.AddButtonPromptModel = WithPC(Mouse.menuType.AddButtonPromptModel)
  end

  local footerFixes = { FooterButtonPrompt = Mouse.FixKeyPrompt, fe_FooterButtonPromptWithContainer = Mouse.FixContainerPrompt }

  for widgetName, fix in pairs(footerFixes) do
    local widget = type(Mouse.cod) == "table" and Mouse.cod[widgetName] or nil
    if type(widget) == "table" and type(widget.new) == "function" then
      widget.new = WithPC(widget.new, fix)
    end
  end
end
