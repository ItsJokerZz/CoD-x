do
  local CLASS_EDIT_MENUS = {
    "AttachmentCosmeticVariantSelect", "CustomClass", "LethalEquipmentSelect", "OverCapacity", "PerkSelect",
    "PrimaryAttachmentSelect", "PrimaryOpticSelect", "PrimaryWeaponSelect", "PrimaryWeaponVariantSelect",
    "RemoveItemFromClass", "ReticleSelect", "SecondaryAttachmentSelect", "SecondaryOpticSelect", "SecondaryWeaponSelect",
    "TacticalEquipmentSelect", "TacticalRigSelect", "TacticalRigUpgrade", "WildcardCapacity", "WildcardSelect",
  }
  local CLASS_EDIT_POPUPS = { "ClassOptions", "OutOfUnlockTokens", "UnlockConfirmation" }
  Game.CLASS_EDIT_OPENERS = { "NavigateToMenu", "OpenOverlay", "OpenPopup", "OpenSystemOverlay" }

  function Game.class_edit_modules()
    local modules = rawget(_G, "CoDxClassEditModules")
    if type(modules) == "table" then
      return modules
    end
    modules = {}
    for _, name in ipairs(CLASS_EDIT_MENUS) do
      modules[string.lower(name)] = { module = "ui.uieditor.menus.CAC." .. name, name = name }
    end
    for _, name in ipairs(CLASS_EDIT_POPUPS) do
      modules[string.lower(name)] = { module = "ui.uieditor.menus.CAC.Popups." .. name, name = name }
    end
    modules.weaponcustomization = { module = "ui.uieditor.menus.CAC.Customization.WeaponCustomization", name = "WeaponCustomization" }
    modules.scorestreaks = { module = "ui.uieditor.menus.MP.Scorestreaks", name = "Scorestreaks" }
    modules.scorestreakovercapacity = { module = "ui.uieditor.menus.MP.ScorestreakOverCapacity", name = "ScorestreakOverCapacity" }
    for _, name in ipairs({ "PersonalizeCharacter", "ChooseShowcaseWeapon", "ChooseTaunts" }) do
      modules[string.lower(name)] = { module = "ui.uieditor.menus.CharacterCustomization." .. name, name = name }
    end
    modules.choosecharacterloadout = { module = "ui.uieditor.menus.CharacterCustomization.ChooseCharacterLoadout", name = "ChooseCharacterLoadout" }
    rawset(_G, "CoDxClassEditModules", modules)
    return modules
  end

  function Game.class_edit_in_match()
    local ok, in_game = pcall(Engine.IsInGame)
    return ok and in_game == true
  end

  function Game.class_edit_no_start(menu, controller)
    menu:AddButtonCallbackFunction(menu, controller, Enum.LUIButton.LUI_KEY_START, "M", function()
      return true
    end, function()
      return false
    end, false)
  end

  function Game.class_edit_state()
    local state = rawget(_G, "CoDxClassEditState")
    if type(state) ~= "table" then
      state = { open = {}, locked = false }
      rawset(_G, "CoDxClassEditState", state)
    end
    return state
  end

  function Game.class_edit_track(menu, controller)
    local state = Game.class_edit_state()
    state.open[menu] = controller
    state.last = menu
    state.controller = controller
    pcall(LUI.OverrideFunction_CallOriginalFirst, menu, "close", function(element)
      state.open[element] = nil
    end)
  end

  function Game.class_edit_tick()
    local state = Game.class_edit_state()
    if type(state.refresh) == "function" and state.chooser ~= nil and state.open[state.chooser] ~= nil then
      pcall(state.refresh)
    end
    local menu, controller = next(state.open)
    if menu ~= nil then
      pcall(LockInput, menu, controller, true)
      state.locked = true
      state.last = menu
      state.controller = controller
    elseif state.locked then
      state.locked = false
      local pause = rawget(_G, "CoDxPauseSocial")
      if type(pause) ~= "table" or pause.menu == nil then
        pcall(LockInput, state.last, state.controller, false)
      end
    end
  end
end
