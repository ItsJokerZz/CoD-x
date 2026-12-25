do
  local function pause_social_book()
    local book = rawget(_G, "CoDxPauseSocial")
    if type(book) ~= "table" then
      book = { building = false }
      rawset(_G, "CoDxPauseSocial", book)
    end
    return book
  end

  function Game.pause_social_install()
    local cod = rawget(_G, "CoD")
    local lui = rawget(_G, "LUI")
    local enum = rawget(_G, "Enum")
    local menu_class = type(cod) == "table" and rawget(cod, "Menu") or nil
    local buttons = type(enum) == "table" and rawget(enum, "LUIButton") or nil
    local create = type(lui) == "table" and rawget(lui, "createMenu") or nil
    if type(menu_class) ~= "table" or type(buttons) ~= "table" or type(create) ~= "table" or mod_owns("StartMenu_Main") then
      return
    end
    local triangle = buttons.LUI_KEY_XBY_PSTRIANGLE
    local book = pause_social_book()
    local add = rawget(menu_class, "AddButtonCallbackFunction")
    if type(add) == "function" and rawget(menu_class, "codxPauseSocialAdd") ~= add then
      local wrapped = function(self, ...)
        if book.building and select(3, ...) == triangle then
          return
        end
        return add(self, ...)
      end
      rawset(menu_class, "AddButtonCallbackFunction", wrapped)
      rawset(menu_class, "codxPauseSocialAdd", wrapped)
    end
    local label = rawget(menu_class, "SetButtonLabel")
    if type(label) == "function" and rawget(menu_class, "codxPauseSocialLabel") ~= label then
      local wrapped = function(menu, key, text, ...)
        if key == triangle and text == "MENU_SOCIAL" then
          return
        end
        return label(menu, key, text, ...)
      end
      rawset(menu_class, "SetButtonLabel", wrapped)
      rawset(menu_class, "codxPauseSocialLabel", wrapped)
    end
    local make = rawget(create, "StartMenu_Main")
    if type(make) == "function" and make ~= book.make then
      local wrapped = function(...)
        local owner = select(1, ...)
        book.building = true
        local built, menu = pcall(make, ...)
        book.building = false
        if not built then
          error(menu, 0)
        end
        local cod = rawget(_G, "CoD")
        local backdrop = menu ~= nil and menu.StartMenuBackground0 or nil
        local okGame, inGame = pcall(Engine.IsInGame)
        if backdrop ~= nil and okGame and inGame == true and type(cod) == "table" and cod.isCampaign ~= true and LUI.UITimer ~= nil then
          local multiplayer = cod.isMultiplayer == true
          book.menu = menu
          pcall(LUI.OverrideFunction_CallOriginalFirst, menu, "close", function()
            if book.menu == menu then
              book.menu = nil
            end
          end)
          menu.disableDarkenElement = true
          local function find_child(element, id)
            local child = element ~= nil and element:getFirstChild() or nil
            while child ~= nil do
              if child.id == id then
                return child
              end
              child = child:getNextSibling()
            end
            return nil
          end
          local backed = false
          local function back_minimap()
            local options = find_child(menu.TabFrame, "StartMenu_GameOptions")
            local minimap = find_child(options, "StartMenu_Minimap")
            if minimap == nil or minimap.minimapItems == nil then
              return
            end
            backed = true
            local lift = LUI.UIImage.new()
            lift:setLeftRight(true, true, 0, 0)
            lift:setTopBottom(true, true, 0, 0)
            lift:setImage(RegisterImage("white"))
            lift:setMaterial(LUI.UIImage.GetCachedMaterial("ui_add"))
            lift:setRGB(0.28, 0.3, 0.32)
            LUI.UIElement.addElementBefore(lift, minimap.minimapItems)
          end
          local function thin()
            backdrop:setAlpha(0.4)
            local lock = rawget(_G, "LockInput")
            if type(owner) == "number" and type(lock) == "function" then
              lock(menu, owner, true)
            end
            if multiplayer and type(owner) == "number" and type(Engine.BlurWorld) == "function" then
              Engine.BlurWorld(owner, 0)
            end
            if menu.BlackBG ~= nil then
              menu.BlackBG:setAlpha(0.65)
            end
            if multiplayer and not backed then
              pcall(back_minimap)
            end
          end
          pcall(thin)
          pcall(function()
            menu:addElement(LUI.UITimer.newElementTimer(100, false, function()
              pcall(thin)
            end))
          end)
        end
        return menu
      end
      book.make = wrapped
      rawset(create, "StartMenu_Main", wrapped)
    end
  end
end
