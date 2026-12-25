do
  Mouse.cod = rawget(_G, "CoD")
  Mouse.enum = rawget(_G, "Enum")

  local function PressPrimary(controller)
    if Mouse.enum == nil or Mouse.enum.LUIButton == nil or Mouse.enum.LUIButtonFlags == nil then
      return false
    end
    local controllerModel = engine.GetModelForController(controller)
    if controllerModel == nil then
      return false
    end
    local model = engine.GetModel(controllerModel, "ButtonBits." .. Mouse.enum.LUIButton.LUI_KEY_XBA_PSCROSS)
    if model == nil then
      return false
    end
    engine.SetModelValue(model, Mouse.enum.LUIButtonFlags.FLAG_DOWN)
    engine.SetModelValue(model, 0)
    return true
  end

  local clickInput = {
    cross = 1,
    pad = {
      LUI_KEY_XBA_PSCROSS = 1,
      LUI_KEY_XBB_PSCIRCLE = 2,
      LUI_KEY_XBX_PSSQUARE = 3,
      LUI_KEY_XBY_PSTRIANGLE = 4,
      LUI_KEY_LB = 5,
      LUI_KEY_RB = 6,
      LUI_KEY_START = 14,
      LUI_KEY_BACK = 15,
      LUI_KEY_LSTICK_PRESSED = 16,
      LUI_KEY_RSTICK_PRESSED = 17,
      LUI_KEY_LTRIG = 18,
      LUI_KEY_RTRIG = 19,
      LUI_KEY_UP = 22,
      LUI_KEY_DOWN = 23,
      LUI_KEY_LEFT = 24,
      LUI_KEY_RIGHT = 25,
    },
    byButton = nil,
  }

  local function ClickerController()
    local ok, text = pcall(engine.DvarString, nil, "codx_kbm_clicker")
    local who = ok and tonumber(text) or nil
    if who == nil then
      return 0
    end
    return who
  end

  local function PressAsPointerOwner(key, controller)
    local value = tostring(key or clickInput.cross)
    if type(controller) == "number" then
      value = value .. " " .. tostring(controller)
    end
    local ok = pcall(engine.SetDvar, "codx_kbm_press", value)
    return ok
  end

  local function PadKeyFor(button)
    if button == nil or Mouse.enum == nil or Mouse.enum.LUIButton == nil then
      return nil
    end
    if clickInput.byButton == nil then
      local byButton = {}
      for name, key in pairs(clickInput.pad) do
        local ok, value = pcall(function()
          return Mouse.enum.LUIButton[name]
        end)
        if ok and value ~= nil then
          byButton[value] = key
        end
      end
      clickInput.byButton = byButton
    end
    return clickInput.byButton[button]
  end

  function Mouse.WrapSimulatedPresses()
    local live = LiveCod()
    local util = type(live) == "table" and rawget(live, "PCUtil") or nil
    if type(util) ~= "table" then
      return
    end
    local press = rawget(util, "SimulateButtonPress")
    if type(press) ~= "function" or rawget(util, "codxPressWrapped") == press then
      return
    end
    local wrapped = function(controller, button, ...)
      local key = PadKeyFor(button)
      local clicker = ClickerController()
      if key ~= nil and PressAsPointerOwner(key, clicker) then
        return
      end
      return press(controller, button, ...)
    end
    rawset(util, "SimulateButtonPress", wrapped)
    rawset(util, "codxPressWrapped", wrapped)
  end

  function Mouse.AddClick(menu, controller)
    if menu == nil or menu.hasButtonActionHandler then
      return
    end
    menu.hasButtonActionHandler = true
    menu:registerEventHandler("mouse_left_click", function(self, event)
      if menu.handleMouseButton == false or not menu.buttonModel then
        return
      end
      local clicker = ClickerController()
      if PressAsPointerOwner(clickInput.cross, clicker) then
        return true
      end
      local owner = type(event) == "table" and event.controller or nil
      if owner == nil then
        owner = controller
      end
      if owner == nil then
        owner = engine.GetPrimaryController()
      end
      if PressPrimary(owner) then
        return true
      end
    end)
  end

  function Mouse.ForceBars(menu)
    if menu == nil then
      return
    end
    if menu.leftButtonPromptBar ~= nil then
      menu.leftButtonPromptBar:setForceMouseEventDispatch(true)
    end
    if menu.rightButtonPromptBar ~= nil then
      menu.rightButtonPromptBar:setForceMouseEventDispatch(true)
    end
  end

  local overlayUtility = type(Mouse.cod) == "table" and rawget(Mouse.cod, "OverlayUtility") or nil
  local overlayList = type(overlayUtility) == "table" and rawget(overlayUtility, "Overlays") or nil

  if type(overlayList) == "table" then
    for name, ref in pairs({ ResetPCControls = "PLATFORM_RESET_CONTROLS_CONFIRM", ResetPCGraphics = "PLATFORM_RESTORE_GRAPHICS" }) do
      local overlay = rawget(overlayList, name)
      if type(overlay) == "table" then
        overlay.title = function()
          return engine.Localize(ref)
        end
      end
    end
  end
end
