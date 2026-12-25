do
  function Game.class_edit_keep_hidden(element)
    if element == nil or element.codxKeptHidden then
      return
    end
    element.codxKeptHidden = true
    local set_alpha = element.setAlpha
    set_alpha(element, 0)
    element.setAlpha = function(self)
      return set_alpha(self, 0)
    end
  end

  local function class_edit_backdrop(menu, red, green, blue, alpha)
    local backdrop = LUI.UIImage.new()
    backdrop:setLeftRight(true, true, 0, 0)
    backdrop:setTopBottom(true, true, 0, 0)
    backdrop:setRGB(red, green, blue)
    backdrop:setAlpha(alpha)
    LUI.UIElement.addElementBefore(backdrop, menu:getFirstChild())
  end

  function Game.class_edit_hide_prompt(menu, key)
    local shown = Engine.GetModel(menu.buttonModel, tostring(key))
    if shown == nil then
      return
    end
    local function hide()
      if Engine.GetModelValue(shown) ~= 0 then
        Engine.SetModelValue(shown, 0)
      end
    end
    hide()
    menu:subscribeToModel(shown, hide, false)
  end

  local function class_edit_variants_read(controller)
    local cod = rawget(_G, "CoD")
    if type(cod) == "table" and cod.CraftUtility == nil then
      try_require("ui.utility.CraftUtility")
    end
    local gunsmith = cod.CraftUtility and cod.CraftUtility.Gunsmith or nil
    if gunsmith == nil or type(gunsmith.ParseDDL) ~= "function" then
      warn_once("gunsmith parse none", "class edit: the Gunsmith save cannot be read in this match, variants are not listed")
      return
    end
    gunsmith.ParseDDL(controller, gunsmith.GetFileType())
  end

  local function class_edit_specialist_panel(controller)
    local mode = Engine.CurrentSessionMode()
    local hero = Engine.GetEquippedHero(controller, mode)
    local info = Engine.GetEquippedHeroInfo(controller, mode)
    local kind = Engine.GetLoadoutTypeForHero(controller, hero)
    if type(info) ~= "table" then
      return
    end
    local image = info.defaultHeroRender
    if kind == Enum.heroLoadoutTypes_e.HERO_LOADOUT_TYPE_GADGET then
      image = info.defaultHeroRenderAbility
    end
    local loadout = ""
    local loadout_info = Engine.GetLoadoutInfoForHero(mode, hero, kind)
    if type(loadout_info) == "table" and loadout_info.itemName ~= nil then
      loadout = Engine.Localize(loadout_info.itemName)
    end
    local cac = Engine.CreateModel(Engine.GetModelForController(controller), "CACMenu")
    Engine.SetModelValue(Engine.CreateModel(cac, "currentHeroImage"), image or "")
    Engine.SetModelValue(Engine.CreateModel(cac, "currentHeroName"), info.displayName or "")
    Engine.SetModelValue(Engine.CreateModel(cac, "currentHeroLoadout"), loadout)
  end

  local function class_edit_specialist_footer()
    local footer = rawget(CoD, "ChooseCharacterLoadout_ButtonFooter")
    if type(footer) ~= "table" or type(footer.new) ~= "function" or footer.codxNoBack then
      return
    end
    local make = footer.new
    footer.new = function(...)
      local element = make(...)
      if element ~= nil and Game.class_edit_in_match() then
        for _, child in ipairs({ element.ChooseCharacterLoadoutButtonFooterBackOfCard0, element.ChooseCharacterLoadoutButtonFooterPersonalize0 }) do
          child:setAlpha(0)
          pcall(child.close, child)
        end
      end
      return element
    end
    footer.codxNoBack = true
  end

  local function class_edit_specialist_cards(menu)
    local ticks = 0
    menu:addElement(LUI.UITimer.newElementTimer(100, false, function()
      ticks = ticks + 1
      if ticks ~= 1 and ticks ~= 5 then
        return
      end
      pcall(function()
        menu.characterCarousel:updateDataSource(true)
      end)
      pcall(function()
        local count = 0
        local child = menu.characterCarousel:getFirstChild()
        while child ~= nil and count < 12 do
          count = count + 1
          if tostring(child.currentState) == "Flipped" and type(child.setState) == "function" then
            child:setState("DefaultState")
          end
          child = child:getNextSibling()
        end
      end)
    end))
  end

  local function class_edit_specialist_keys(menu, controller)
    for _, key in ipairs({ Enum.LUIButton.LUI_KEY_XBX_PSSQUARE, Enum.LUIButton.LUI_KEY_XBY_PSTRIANGLE }) do
      menu:AddButtonCallbackFunction(menu, controller, key, nil, function()
        return true
      end, function()
        return true
      end, false)
      Game.class_edit_hide_prompt(menu, key)
    end
  end

  local function class_edit_hide_shader(element, depth)
    if element == nil or depth > 6 then
      return
    end
    if element.CACHeroPreviewPanelShader0 ~= nil then
      local shader = element.CACHeroPreviewPanelShader0
      shader:setAlpha(0)
      if element.codxHeroBackdrop == nil and element.heroImage ~= nil then
        local left, top, right, bottom = shader:getLocalRect()
        local backdrop = LUI.UIImage.new()
        backdrop:setLeftRight(true, false, left, right)
        backdrop:setTopBottom(true, false, top, bottom)
        backdrop:setRGB(0.05, 0.07, 0.1)
        backdrop:setAlpha(0.85)
        LUI.UIElement.addElementBefore(backdrop, element.heroImage)
        element.codxHeroBackdrop = backdrop
      end
    end
    if element.heroPreview ~= nil then
      class_edit_hide_shader(element.heroPreview, depth + 1)
      return
    end
    if depth == 0 then
      for _, child in pairs(element) do
        if type(child) == "table" and child ~= element and child.heroPreview ~= nil then
          class_edit_hide_shader(child.heroPreview, depth + 1)
        end
      end
    end
  end

  local function class_edit_upload(name, element, controller)
    Engine.SetDvar("codx_loadout_upload", tostring(controller))
    local uploaded, problem = pcall(UploadStats, element, controller)
    if not uploaded then
      warn_once("class edit upload " .. name, "class edit: the changes of " .. name .. " could not be stored: " .. tostring(problem))
    end
  end

  local function class_edit_save_on_close(name, menu, controller)
    if name == "CustomClass" then
      pcall(LUI.OverrideFunction_CallOriginalFirst, menu, "close", function(element)
        local saved, failure = pcall(SaveLoadout, element, controller)
        if saved then
          class_edit_upload(name, element, controller)
        else
          warn_once("class edit save", "class edit: the class could not be saved: " .. tostring(failure))
        end
      end)
      return
    end
    pcall(LUI.OverrideFunction_CallOriginalFirst, menu, "close", function(element)
      class_edit_upload(name, element, controller)
    end)
  end

  local CLASS_EDIT_SAVED = { Scorestreaks = true, ChooseCharacterLoadout = true, PersonalizeCharacter = true, ChooseShowcaseWeapon = true, ChooseTaunts = true, CustomClass = true }

  local function class_edit_menu_made(name, menu, controller)
    Game.class_edit_track(menu, controller)
    pcall(LockInput, menu, controller, true)
    pcall(Game.class_edit_no_start, menu, controller)
    if name == "ChooseCharacterLoadout" then
      if LUI.UITimer ~= nil and menu.characterCarousel ~= nil then
        pcall(class_edit_specialist_cards, menu)
      end
      pcall(class_edit_specialist_keys, menu, controller)
    end
    if name == "PersonalizeCharacter" then
      pcall(function()
        class_edit_backdrop(menu, 0.03, 0.04, 0.06, 1)
        Game.class_edit_hide_prompt(menu, Enum.LUIButton.LUI_KEY_RSTICK_PRESSED)
      end)
    end
    if menu.LeftPanel ~= nil or name == "CustomClass" then
      pcall(function()
        Game.class_edit_keep_hidden(menu.LeftPanel)
        class_edit_backdrop(menu, 0, 0, 0, 0.65)
      end)
    end
    if name == "CustomClass" then
      pcall(class_edit_hide_shader, menu, 0)
    end
    if CLASS_EDIT_SAVED[name] then
      class_edit_save_on_close(name, menu, controller)
    end
  end

  function Game.class_edit_wrap_menu(name)
    local create = LUI.createMenu
    local make = rawget(create, name)
    local marker = "CoDxClassEditMade" .. name
    if type(make) ~= "function" or rawget(_G, marker) == make then
      return
    end
    local stock = make
    local wrapper = function(controller, ...)
      local in_match = Game.class_edit_in_match()
      if in_match then
        pcall(class_edit_variants_read, controller)
      end
      if in_match and name == "CustomClass" then
        pcall(class_edit_specialist_panel, controller)
      end
      if in_match and name == "ChooseCharacterLoadout" then
        pcall(class_edit_specialist_footer)
      end
      local menu_class = rawget(CoD, "Menu")
      local add = type(menu_class) == "table" and rawget(menu_class, "AddButtonCallbackFunction") or nil
      if in_match and name == "ChooseCharacterLoadout" and type(add) == "function" then
        rawset(menu_class, "AddButtonCallbackFunction", function(self, ...)
          local key = select(3, ...)
          if key == Enum.LUIButton.LUI_KEY_XBX_PSSQUARE or key == Enum.LUIButton.LUI_KEY_XBY_PSTRIANGLE then
            return
          end
          return add(self, ...)
        end)
      end
      local built, menu = pcall(stock, controller, ...)
      if type(add) == "function" and rawget(menu_class, "AddButtonCallbackFunction") ~= add then
        rawset(menu_class, "AddButtonCallbackFunction", add)
      end
      if not built then
        error(menu, 0)
      end
      if menu ~= nil and Game.class_edit_in_match() then
        class_edit_menu_made(name, menu, controller)
      end
      return menu
    end
    rawset(_G, marker, wrapper)
    rawset(create, name, wrapper)
  end
end
