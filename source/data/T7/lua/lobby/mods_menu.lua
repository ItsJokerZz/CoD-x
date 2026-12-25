do
  local mods_menu = Lobby.mods_menu

  function mods_menu.install()
    mods_menu.define_globals()
    if mods_menu.installed then
      return lui.createMenu[mods_menu.name] ~= nil
    end
    local loaded, problem = try_require(mods_menu.module)
    local create = loaded and lui.createMenu[mods_menu.name] or nil
    if type(create) ~= "function" then
      warn("mods: the PC mods menu could not be loaded: " .. tostring(problem))
      return false
    end
    mods_menu.installed = true
    mods_menu.wrap_rows()
    lui.createMenu[mods_menu.name] = function(controller, ...)
      mods_menu.define_globals()
      local menu_class = rawget(CoD, "Menu")
      local add = type(menu_class) == "table" and rawget(menu_class, "AddButtonCallbackFunction") or nil
      if type(add) == "function" then
        rawset(menu_class, "AddButtonCallbackFunction", function(owner, ...)
          local args = { ... }
          local key = args[3]
          local prompt = args[6]
          if key == Enum.LUIButton.LUI_KEY_XBA_PSCROSS and type(prompt) == "function" then
            args[6] = function(element, target, who, ...)
              local shown = prompt(element, target, who, ...)
              if shown then
                pcall(menu_class.SetButtonLabel, target, key, mods_menu.is_loaded(mods_menu.folder_of(element)) and "CODX_MOD_UNLOAD" or "CODX_MOD_LOAD")
              end
              return shown
            end
          elseif key == Enum.LUIButton.LUI_KEY_XBX_PSSQUARE then
            args[5] = function(element, target, who)
              mods_menu.delete(mods_menu.element(mods_menu.menu) and mods_menu.menu or target, who)
              return true
            end
            args[6] = function(element, target, who)
              if mods_menu.focused_folder(mods_menu.element(mods_menu.menu) and mods_menu.menu or target) == nil then
                return false
              end
              pcall(menu_class.SetButtonLabel, target, key, "CODX_MOD_DELETE")
              return true
            end
          elseif key == Enum.LUIButton.LUI_KEY_XBY_PSTRIANGLE then
            args[5] = function(element, target, who)
              mods_menu.refresh(target, who)
              return true
            end
            args[6] = function(element, target, who)
              pcall(menu_class.SetButtonLabel, target, key, "CODX_MOD_REFRESH")
              return true
            end
          end
          return add(owner, unpack(args, 1, select("#", ...)))
        end)
      end
      local built, menu = pcall(create, controller, ...)
      if type(add) == "function" and rawget(menu_class, "AddButtonCallbackFunction") ~= add then
        rawset(menu_class, "AddButtonCallbackFunction", add)
      end
      if not built then
        error(menu, 0)
      end
      if mods_menu.element(menu) then
        mods_menu.menu = menu
        mods_menu.decorate(menu)
        mods_menu.opened(true)
        local close = menu.close
        menu.close = function(...)
          mods_menu.opened(false)
          return close(...)
        end
      end
      return menu
    end
    return true
  end

  function mods_menu.prepare()
    if lui.createMenu[mods_menu.name] ~= nil then
      return
    end
    mods_menu.define_globals()
    local waiting
    waiting = function(...)
      if lui.createMenu[mods_menu.name] == waiting then
        lui.createMenu[mods_menu.name] = nil
      end
      if mods_menu.install() then
        return lui.createMenu[mods_menu.name](...)
      end
      return nil
    end
    lui.createMenu[mods_menu.name] = waiting
  end

  function mods_menu.open(self, element, controller, param, menu)
    local ok, err = pcall(function()
      if mods_menu.install() then
        OpenPopup(menu or self, mods_menu.name, controller)
      end
    end)
    if not ok then
      warn("mods: opening the mods menu failed: " .. tostring(err))
    end
    flush()
  end

  function mods_menu.add_button(id, list)
    local data = rawget(_G, "LobbyData")
    local targets = type(data) == "table" and data.UITargets or nil
    if type(targets) ~= "table" or type(targets.UI_MODESELECT) ~= "table" or id ~= targets.UI_MODESELECT.id or type(list) ~= "table" then
      return
    end
    local quit = type(cod.LobbyButtons.QUIT) == "table" and cod.LobbyButtons.QUIT.customId or mods_menu.quit_id
    local at = #list + 1
    for index, entry in ipairs(list) do
      if type(entry) == "table" then
        if entry.customId == mods_menu.button_id then
          return
        end
        if entry.customId == quit then
          at = index
        end
      end
    end
    table.insert(list, at, {
      optionDisplay = "CODX_MODS_CAPS",
      action = mods_menu.open,
      customId = mods_menu.button_id,
      isLargeButton = false,
      isLastButtonInGroup = false,
      disabled = false,
      selected = false,
      isBreadcrumbNew = false,
      warning = false
    })
  end

  mods_menu.opened(false)
  mods_menu.prepare()
  rawset(_G, "CoDxModsMenu", { Refreshed = function() mods_menu.refreshed() end, Deleted = function(...) mods_menu.deleted(...) end })
end
