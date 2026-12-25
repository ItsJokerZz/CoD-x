do
  local function class_edit_list(menu)
    local holder = menu.chooseClassInGameClassList or menu.classList
    if holder == nil then
      return nil
    end
    return holder.classList or holder
  end

  local function class_edit_set_model(controller)
    local ok, model = pcall(function()
      return Engine.GetModel(Engine.GetModelForController(controller), "classSetValue")
    end)
    return ok and model or nil
  end

  local function class_edit_allowed(controller, menu)
    local cod = rawget(_G, "CoD")
    local sets = type(cod) == "table" and type(cod.PrestigeUtility) == "table" and cod.PrestigeUtility.ChooseClassSets or nil
    local model = class_edit_set_model(controller)
    if type(sets) == "table" and model ~= nil then
      local ok, value = pcall(Engine.GetModelValue, model)
      if ok and value ~= nil and value == sets.Default then
        return false
      end
    end
    local list = menu ~= nil and class_edit_list(menu) or nil
    local element = list ~= nil and list.activeWidget or nil
    if element == nil then
      return menu == nil
    end
    local ok, default = pcall(function()
      local row = element:getModel()
      local name = row and Engine.GetModel(row, "defaultClassName")
      return name and Engine.GetModelValue(name)
    end)
    return not (ok and type(default) == "string" and default ~= "")
  end

  local function class_edit_pick(menu, controller)
    local list = class_edit_list(menu)
    local element = list ~= nil and list.activeWidget or nil
    local set_class = rawget(_G, "SetCustomParentClassNum")
    if element ~= nil and type(set_class) == "function" then
      local ok, failure = pcall(set_class, menu, element, controller)
      if not ok then
        warn("class edit: picking the class failed: " .. tostring(failure))
        return false
      end
    end
    return true
  end

  local function class_edit_open(menu, controller)
    if not Game.class_edit_load("CustomClass") then
      warn_once("class edit missing", "class edit: the class editor is not available in this match")
      return true
    end
    if not class_edit_pick(menu, controller) then
      return true
    end
    local overlay = rawget(_G, "OpenOverlay")
    if type(overlay) == "function" then
      overlay(menu, "CustomClass", controller)
    else
      NavigateToMenu(menu, "CustomClass", true, controller)
    end
    return true
  end

  local function class_edit_options(menu, controller)
    if not Game.class_edit_load("ClassOptions") then
      warn_once("class options missing", "class edit: Class Options is not available in this match")
      return true
    end
    if not class_edit_pick(menu, controller) then
      return true
    end
    OpenPopup(menu, "ClassOptions", controller)
    return true
  end

  local function class_edit_key(menu, button, letter)
    pcall(function()
      Engine.SetModelValue(Engine.CreateModel(menu.buttonModel, button .. ".KeyShortcut"), letter)
    end)
    pcall(function()
      local controller = menu.m_ownerController or 0
      Engine.SetModelValue(Engine.CreateModel(Engine.GetModelForController(controller), "ChooseClass_InGame.buttonPrompts." .. button .. ".KeyShortcut"), letter)
    end)
  end

  local function class_edit_set_header(menu, controller)
    local cod = rawget(_G, "CoD")
    local sets = cod.PrestigeUtility.ChooseClassSets
    local model = class_edit_set_model(controller)
    local value = model and Engine.GetModelValue(model) or nil
    local tabs = menu.ClassSetTabWidget
    if tabs ~= nil and tabs.currentState == "Visible" and menu.codxNativeTabs == nil then
      if menu.codxSetCard ~= nil then
        menu.codxSetCard:setAlpha(0)
      end
      return
    end
    if tabs ~= nil and type(tabs.setState) == "function" then
      if menu.codxNativeTabs == nil then
        menu.codxNativeTabs = true
        pcall(Game.class_edit_keep_hidden, menu.classSetName)
        pcall(LUI.OverrideFunction_CallOriginalFirst, tabs, "setState", function(element, state)
          if state ~= "Visible" then
            element:setState("Visible")
          end
        end)
      end
      if tabs.currentState ~= "Visible" then
        tabs:setState("Visible")
      end
      tabs:setAlpha(1)
      if menu.codxSetCard ~= nil then
        menu.codxSetCard:setAlpha(0)
      end
      return
    end
    local name = Engine.Localize(value == sets.Default and "MPUI_DEFAULT_CLASSES" or "MPUI_CUSTOM_CLASSES")
    local keyboard = not Engine.LastInput_Gamepad()
    local card = menu.codxSetCard
    if card == nil then
      local left, top, right, bottom = 115, 94, 333, 132
      if menu.classSetName ~= nil then
        pcall(menu.classSetName.setAlpha, menu.classSetName, 0)
      end
      card = LUI.UIElement.new()
      card:setLeftRight(true, false, left, right)
      card:setTopBottom(true, false, top, bottom)
      local back = LUI.UIImage.new()
      back:setLeftRight(true, true, 0, 0)
      back:setTopBottom(true, true, 0, 0)
      back:setRGB(0.98, 0.42, 0.08)
      card:addElement(back)
      local text = LUI.UIText.new()
      text:setLeftRight(true, true, 4, -4)
      text:setTopBottom(true, true, 7, -7)
      text:setTTF("fonts/RefrigeratorDeluxe-Regular.ttf")
      text:setRGB(0.12, 0.06, 0.02)
      text:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_CENTER)
      card:addElement(text)
      card.text = text
      for _, side in ipairs({ { "left", -35, -8 }, { "right", 12, 39 } }) do
        local icon = LUI.UIImage.new()
        if side[1] == "left" then
          icon:setLeftRight(true, false, side[2], side[3])
        else
          icon:setLeftRight(false, true, side[2], side[3])
        end
        icon:setTopBottom(false, false, -12, 12)
        card:addElement(icon)
        card[side[1]] = icon
      end
      menu:addElement(card)
      menu.codxSetCard = card
    end
    card.text:setText(name)
    for side, pad in pairs({ left = "left_shoulder_button_image", right = "right_shoulder_button_image" }) do
      local image = keyboard and ("uie_bumper" .. side) or nil
      if not keyboard then
        local ok, found = pcall(function()
          local holder = DataSources.Controller.getModel(controller)
          return Engine.GetModelValue(Engine.GetModel(holder, pad))
        end)
        image = ok and found or nil
      end
      if type(image) == "string" and image ~= "" and card[side .. "Image"] ~= image then
        card[side .. "Image"] = image
        pcall(function()
          card[side]:setImage(RegisterImage(image))
        end)
      end
    end
  end

  local function class_edit_sets(menu, controller, refresh)
    local cod = rawget(_G, "CoD")
    local sets = type(cod) == "table" and type(cod.PrestigeUtility) == "table" and cod.PrestigeUtility.ChooseClassSets or nil
    if type(sets) ~= "table" or class_edit_set_model(controller) == nil then
      return
    end
    local native = menu.ClassSetTabWidget
    if native ~= nil and native.currentState == "Visible" then
      return
    end
    local function toggle(element, owner, controllerArg)
      local who = controllerArg or controller
      local game_tabs = menu.ClassSetTabWidget
      if game_tabs ~= nil and game_tabs.currentState == "Visible" and menu.codxNativeTabs == nil then
        return false
      end
      local model = class_edit_set_model(who)
      local value = Engine.GetModelValue(model)
      Engine.SetModelValue(model, value == sets.Default and sets.Custom or sets.Default)
      local list = class_edit_list(menu)
      if list ~= nil then
        pcall(list.updateDataSource, list)
      end
      pcall(class_edit_set_header, menu, who)
      if refresh ~= nil then
        pcall(refresh)
      end
      return true
    end
    local always = function()
      return true
    end
    menu:AddButtonCallbackFunction(menu, controller, Enum.LUIButton.LUI_KEY_LB, "Q", toggle, always, false)
    menu:AddButtonCallbackFunction(menu, controller, Enum.LUIButton.LUI_KEY_RB, "E", toggle, always, false)
    for _, key in ipairs({ Enum.LUIButton.LUI_KEY_LB, Enum.LUIButton.LUI_KEY_RB }) do
      pcall(Game.class_edit_hide_prompt, menu, key)
    end
    class_edit_set_header(menu, controller)
    if LUI.UITimer ~= nil and type(LUI.UITimer.newElementTimer) == "function" then
      menu:addElement(LUI.UITimer.newElementTimer(500, false, function()
        pcall(class_edit_set_header, menu, controller)
      end))
    end
  end

  function Game.class_edit_attach(menu, controller)
    if menu.codxClassEdit then
      return
    end
    menu.codxClassEdit = true
    Game.class_edit_track(menu, controller)
    local cod = rawget(_G, "CoD")
    local square = Enum.LUIButton.LUI_KEY_XBX_PSSQUARE
    local start = Enum.LUIButton.LUI_KEY_START
    menu:AddButtonCallbackFunction(menu, controller, square, "F", function(element, owner, controllerArg)
      local who = controllerArg or controller
      if not class_edit_allowed(who, menu) then
        return true
      end
      return class_edit_open(menu, who)
    end, function(element, owner, controllerArg)
      local shown = class_edit_allowed(controllerArg or controller, menu)
      pcall(cod.Menu.SetButtonLabel, menu, square, shown and "CODX_EDIT_CLASS" or "")
      return shown
    end, false)
    menu:AddButtonCallbackFunction(menu, controller, start, "O", function(element, owner, controllerArg)
      local who = controllerArg or controller
      if not class_edit_allowed(who, menu) then
        return true
      end
      return class_edit_options(menu, who)
    end, function(element, owner, controllerArg)
      local shown = class_edit_allowed(controllerArg or controller, menu)
      pcall(cod.Menu.SetButtonLabel, menu, start, shown and "MENU_CLASS_OPTIONS" or "")
      return shown
    end, false)
    local state_shown = nil
    local function label(key, text)
      pcall(function()
        local model = Engine.CreateModel(menu.buttonModel, key .. ".Label")
        Engine.SetModelValue(model, text)
      end)
    end
    local function refresh()
      local shown = class_edit_allowed(controller, menu)
      if state_shown == shown then
        return
      end
      state_shown = shown
      label(square, shown and "CODX_EDIT_CLASS" or "")
      label(start, shown and "MENU_CLASS_OPTIONS" or "")
      class_edit_key(menu, square, "F")
      class_edit_key(menu, start, "O")
      pcall(cod.Menu.UpdateButtonShownState, menu, menu, controller, square)
      pcall(cod.Menu.UpdateButtonShownState, menu, menu, controller, start)
      pcall(function()
        menu.feFooterContainer:setModel(menu.buttonModel)
      end)
    end
    refresh()
    local state = Game.class_edit_state()
    state.chooser = menu
    state.refresh = refresh
    local model = class_edit_set_model(controller)
    if model ~= nil then
      pcall(function()
        menu:subscribeToModel(model, refresh, false)
      end)
    end
    pcall(class_edit_sets, menu, controller, refresh)
  end
end
