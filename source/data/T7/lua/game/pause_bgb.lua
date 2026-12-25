do
  local PAUSE_BGB_DVAR = "codx_bgb_menu"
  local PAUSE_BGB_MODULE = "ui.uieditor.menus.ZM.BubbleGumPacks"
  local PAUSE_BGB_MENU = "BubblegumPacks"
  local PAUSE_BGB_EDIT_MODULE = "ui.uieditor.menus.ZM.BubblegumPackEdit"
  local PAUSE_BGB_EDIT_MENU = "BubblegumPackEdit"

  local function pause_bgb_ready()
    local ok, ready = pcall(engine.DvarBool, nil, PAUSE_BGB_DVAR)
    if not ok or ready ~= true then
      return false
    end
    local served, usable = pcall(engine.DvarBool, nil, "codx_bgb_server")
    return served and usable == true
  end

  local function pause_bgb_label()
    return CoDxText("CODX_BGB_PACKS_CAPS")
  end

  local function pause_bgb_slot(result)
    for index, row in ipairs(result) do
      local models = type(row) == "table" and row.models or nil
      if type(models) == "table" and models.displayText == "CODX_QUIT_HOME_CAPS" then
        return index
      end
    end
    return #result >= 1 and 2 or 1
  end

  local pause_bgb_wrap_globals

  local function pause_bgb_menu(module, name, controller, owner)
    local lui = rawget(_G, "LUI")
    local create = type(lui) == "table" and rawget(lui, "createMenu") or nil
    if type(create) ~= "table" or not pause_bgb_ready() then
      warn("pause menu: the GobbleGum screens are not available in this match")
      return
    end
    if rawget(create, name) == nil then
      local loaded, err = try_require(module)
      if loaded and rawget(create, name) == nil and type(package) == "table" and type(package.loaded) == "table" then
        package.loaded[module] = nil
        loaded, err = try_require(module)
      end
      if not loaded or rawget(create, name) == nil then
        warn("pause menu: " .. name .. " failed to load: " .. tostring(err))
        return
      end
    end
    pcall(pause_bgb_wrap_globals)
    if type(controller) ~= "number" then
      controller = 0
    end
    local open = rawget(_G, "OpenOverlay")
    if type(open) ~= "function" or owner == nil then
      return
    end
    rawset(_G, "CoDxBgbBuilding", true)
    local opened, err = pcall(open, owner, name, controller)
    rawset(_G, "CoDxBgbBuilding", false)
    if not opened then
      warn("pause menu: " .. name .. " failed to open: " .. tostring(err))
    end
  end

  local function pause_bgb_open(self, element, controller, param, menu)
    pause_bgb_menu(PAUSE_BGB_MODULE, PAUSE_BGB_MENU, controller, menu or self)
  end

  local PAUSE_BGB_MENUS = { BubblegumBuffSelect = true, BubblegumPackEdit = true, BubblegumPacks = true }

  local function pause_bgb_select_open()
    local lui = rawget(_G, "LUI")
    local roots = type(lui) == "table" and rawget(lui, "roots") or nil
    if type(roots) ~= "table" then
      return false
    end
    for _, root in pairs(roots) do
      if type(root) == "userdata" or type(root) == "table" then
        local ok, child = pcall(function() return root:getFirstChild() end)
        while ok and child ~= nil do
          if PAUSE_BGB_MENUS[child.menuName] then
            return true
          end
          ok, child = pcall(function() return child:getNextSibling() end)
        end
      end
    end
    return false
  end

  local function pause_bgb_refresh(controller)
    if type(controller) ~= "number" then
      controller = 0
    end
    local ok, pack = pcall(engine.GetEquippedBubbleGumPack, controller)
    if not ok or type(pack) ~= "number" then
      return
    end
    local names = {}
    for slot = 0, 4 do
      local got, item = pcall(engine.GetBubbleGumBuff, controller, pack, slot)
      local name = nil
      if got and type(item) == "number" then
        local refOk, ref = pcall(engine.GetItemRef, item)
        if refOk and type(ref) == "string" and ref ~= "" then
          name = ref
        end
      end
      names[#names + 1] = name or "none"
    end
    pcall(engine.Exec, controller, "codx_bgb_refresh " .. tostring(controller) .. " " .. table.concat(names, " "))
    pcall(engine.Exec, controller, "saveLoadout")
    pcall(engine.SetDvar, "codx_loadout_upload", tostring(controller))
  end

  pause_bgb_wrap_globals = function()
    local function pause_bgb_edit_button(menu, controller)
      local cod = rawget(_G, "CoD")
      local class = type(cod) == "table" and rawget(cod, "List1ButtonLarge_PH") or nil
      local rename = menu.renameButton
      local copy = menu.copyButton
      if menu.codxEditButton ~= nil or type(class) ~= "table" or rename == nil or copy == nil then
        return
      end
      local cross = Enum.LUIButton.LUI_KEY_XBA_PSCROSS
      local button = class.new(menu, controller)
      button:setLeftRight(true, false, 63, 343)
      button:setTopBottom(true, false, 250, 282)
      local text = CoDxText("CODX_BGB_EDIT_PACK_CAPS")
      if button.btnDisplayText ~= nil then
        button.btnDisplayText:setText(text)
      end
      if button.btnDisplayTextStroke ~= nil then
        button.btnDisplayTextStroke:setText(text)
      end
      button:registerEventHandler("gain_focus", function(element, event)
        local result = nil
        if element.gainFocus then
          result = element:gainFocus(event)
        elseif element.super then
          result = element.super:gainFocus(event)
        end
        pcall(cod.Menu.UpdateButtonShownState, element, menu, controller, cross)
        return result
      end)
      button:registerEventHandler("lose_focus", function(element, event)
        if element.loseFocus then
          return element:loseFocus(event)
        elseif element.super then
          return element.super:loseFocus(event)
        end
      end)
      menu:AddButtonCallbackFunction(button, controller, cross, "ENTER", function(element, owner, controllerArg)
        pause_bgb_menu(PAUSE_BGB_EDIT_MODULE, PAUSE_BGB_EDIT_MENU, controllerArg or controller, menu)
        return true
      end, function(element, owner, controllerArg)
        pcall(cod.Menu.SetButtonLabel, owner or menu, cross, "MENU_SELECT")
        return true
      end, false)
      menu:addElement(button)
      menu.codxEditButton = button
      button.id = "codxEditButton"
      pcall(function()
        button:processEvent({ name = "update_state", controller = controller, menu = menu })
      end)
      pcall(function()
        if menu.TitleGlow1 ~= nil then
          menu.TitleGlow1:setRGB(0.6, 0.6, 0.6)
          menu.TitleGlow1:setAlpha(0.35)
        end
        if menu.BubbleGumPackNameLabel ~= nil then
          menu.BubbleGumPackNameLabel:setRGB(1, 1, 1)
        end
      end)
      pcall(function()
        local _, rename_top, _, rename_bottom = rename:getLocalRect()
        local _, copy_top, _, copy_bottom = copy:getLocalRect()
        local step = copy_top - rename_top
        button:setTopBottom(true, false, rename_top, rename_bottom)
        rename:setTopBottom(true, false, copy_top, copy_bottom)
        copy:setTopBottom(true, false, copy_top + step, copy_bottom + step)
      end)
      rename.navigation = rename.navigation or {}
      copy.navigation = copy.navigation or {}
      button.navigation = { up = copy, down = rename }
      rename.navigation.up = button
      rename.navigation.down = copy
      copy.navigation.up = rename
      copy.navigation.down = button
    end
    local lui = rawget(_G, "LUI")
    local create = type(lui) == "table" and rawget(lui, "createMenu") or nil
    local buffSelect = type(create) == "table" and rawget(create, "BubblegumBuffSelect") or nil
    if type(buffSelect) == "function" and rawget(_G, "CoDxBgbSelectMake") ~= buffSelect then
      local made = function(...)
        rawset(_G, "CoDxBgbBuilding", true)
        local results = { pcall(buffSelect, ...) }
        rawset(_G, "CoDxBgbBuilding", false)
        if not results[1] then
          error(results[2], 0)
        end
        return results[2]
      end
      rawset(create, "BubblegumBuffSelect", made)
      rawset(_G, "CoDxBgbSelectMake", made)
    end
    local progression = rawget(_G, "IsProgressionEnabled")
    if type(progression) == "function" and rawget(_G, "CoDxBgbProgression") ~= progression then
      local wrapped = function(controller, ...)
        local result = progression(controller, ...)
        if result then
          return result
        end
        local zombies = rawget(_G, "IsZombies")
        if type(zombies) == "function" and zombies() and engine.IsInGame() and (rawget(_G, "CoDxBgbBuilding") == true or pause_bgb_select_open()) then
          return true
        end
        return result
      end
      rawset(_G, "IsProgressionEnabled", wrapped)
      rawset(_G, "CoDxBgbProgression", wrapped)
    end
    local equip = rawget(_G, "EquipBubblegumPack")
    if type(equip) == "function" and rawget(_G, "CoDxBgbEquip") ~= equip then
      local wrapped = function(...)
        local result = equip(...)
        if engine.IsInGame() then
          pcall(pause_bgb_refresh, select(3, ...))
        end
        return result
      end
      rawset(_G, "EquipBubblegumPack", wrapped)
      rawset(_G, "CoDxBgbEquip", wrapped)
    end
    local buff = rawget(_G, "EquipBubblegumBuff")
    if type(buff) == "function" and rawget(_G, "CoDxBgbBuff") ~= buff then
      local wrapped = function(...)
        local result = buff(...)
        if engine.IsInGame() then
          pcall(pause_bgb_refresh, select(3, ...))
        end
        return result
      end
      rawset(_G, "EquipBubblegumBuff", wrapped)
      rawset(_G, "CoDxBgbBuff", wrapped)
    end
    local options = type(create) == "table" and rawget(create, "BubblegumPackOptions") or nil
    if type(options) == "function" and rawget(_G, "CoDxBgbOptionsMake") ~= options then
      local made = function(controller, ...)
        local menu = options(controller, ...)
        if menu ~= nil and engine.IsInGame() then
          local ok, failure = pcall(pause_bgb_edit_button, menu, controller)
          if not ok then
            warn_once("bgb edit button " .. tostring(failure), "pause menu: the Edit Pack button could not be added: " .. tostring(failure))
          end
        end
        return menu
      end
      rawset(create, "BubblegumPackOptions", made)
      rawset(_G, "CoDxBgbOptionsMake", made)
    end
  end

  function Game.pause_bgb_install()
    local cod = rawget(_G, "CoD")
    if type(cod) ~= "table" or cod.isZombie ~= true or mod_owns("StartMenu_Main", "StartMenu_GameOptions_ZM", "BubblegumPackOptions") then
      return
    end
    pause_bgb_wrap_globals()
    prepare_layer("pause bgb", function(prepare)
    return function(list, controller, name, items, ...)
      if name == "StartMenuGameOptions" and type(items) == "function" and pause_bgb_ready() then
        local inner = items
        items = function(...)
          local result = inner(...)
          if type(result) == "table" then
            for _, existing in ipairs(result) do
              if type(existing) == "table" and existing.codxBgb == true then
                return result
              end
            end
            local entry = { codxBgb = true, models = { displayText = pause_bgb_label(), action = pause_bgb_open } }
            table.insert(result, pause_bgb_slot(result), entry)
          end
          return result
        end
      end
      return prepare(list, controller, name, items, ...)
    end
    end)
  end
end
