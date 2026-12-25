do
  local mods_menu = {
    name = "MenuModsLoad",
    module = "ui.uieditor.menus.Mods.MenuModsLoad",
    button_id = "btnModsLoad",
    quit_id = "btnQuit",
    installed = false,
    wrapped = false,
    most = 24,
    menu = nil,
    details = { image_left = 451, image_right = 1216, image_top = 131, image_bottom = 453, band_top = 395, chip_left = 463, chip_top = 405, chip_bottom = 443,
      chip_pad = 8, header_top = 472, header_bottom = 496, text_left = 455, text_right = 1201, text_top = 505, text_bottom = 672,
      bar_left = 1209, bar = 5, thumb_min = 18, line = 20, list_left = 56, list_right = 430, row_room = 254, missing_image = "codx_map_preview",
      speed = 24, hold = 3000, stick_speed = 260, deadzone = 0.25, resume = 3000 },
  }
  Lobby.mods_menu = mods_menu

  mods_menu.details.width = mods_menu.details.text_right - mods_menu.details.text_left

  function mods_menu.element(value)
    local kind = type(value)
    return kind == "userdata" or kind == "table"
  end

  function mods_menu.text(key)
    local ok, value = pcall(engine.Localize, key)
    if ok and type(value) == "string" and value ~= "" and value ~= key then
      return value
    end
    return key
  end

  function mods_menu.now()
    local ok, value = pcall(engine.milliseconds)
    if ok and type(value) == "number" then
      return value
    end
    return 0
  end

  function mods_menu.list()
    local list = rawget(_G, "CoDxMods")
    if type(list) == "table" then
      return list
    end
    return {}
  end

  function mods_menu.loaded()
    local names = {}
    local ok, value = pcall(Engine.DvarString, nil, "codx_mod")
    if ok and type(value) == "string" then
      for name in string.gmatch(value, "[^|]+") do
        names[#names + 1] = name
      end
    end
    return names
  end

  function mods_menu.choose(names)
    pcall(Engine.SetDvar, "codx_mod", table.concat(names, "|"))
  end

  function mods_menu.order_of(folder)
    if type(folder) ~= "string" then
      return nil
    end
    for index, name in ipairs(mods_menu.loaded()) do
      if string.lower(name) == string.lower(folder) then
        return index
      end
    end
    return nil
  end

  function mods_menu.drop(folder)
    local kept = {}
    for _, name in ipairs(mods_menu.loaded()) do
      if string.lower(name) ~= string.lower(folder) then
        kept[#kept + 1] = name
      end
    end
    mods_menu.choose(kept)
  end

  function mods_menu.opened(open)
    pcall(Engine.SetDvar, "codx_mods_open", open and "1" or "0")
  end

  function mods_menu.folder_of(...)
    for position = 1, select("#", ...) do
      local value = select(position, ...)
      if mods_menu.element(value) then
        local ok, name = pcall(function()
          local model = value:getModel()
          local child = model ~= nil and Engine.GetModel(model, "ugcName") or nil
          return child ~= nil and Engine.GetModelValue(child) or nil
        end)
        if ok and type(name) == "string" and name ~= "" then
          return name
        end
      end
    end
    return nil
  end

  function mods_menu.is_loaded(folder)
    return mods_menu.order_of(folder) ~= nil
  end

  function mods_menu.refresh_prompt(element, controller)
    local menu = mods_menu.menu
    local menu_class = rawget(CoD, "Menu")
    local update = type(menu_class) == "table" and rawget(menu_class, "UpdateButtonShownState") or nil
    if mods_menu.element(menu) and type(update) == "function" then
      local who = controller or state.controller or 0
      local list = mods_menu.mod_list(menu)
      local active = list ~= nil and list.activeWidget or nil
      pcall(update, mods_menu.element(active) and active or element or menu, menu, who, Enum.LUIButton.LUI_KEY_XBA_PSCROSS)
      pcall(update, menu, menu, who, Enum.LUIButton.LUI_KEY_XBX_PSSQUARE)
      pcall(update, menu, menu, who, Enum.LUIButton.LUI_KEY_XBY_PSTRIANGLE)
    end
  end

  function mods_menu.delete(menu, controller)
    local folder = mods_menu.focused_folder(menu)
    if folder == nil then
      return
    end
    local mod = mods_menu.find(folder)
    mods_menu.ask_delete(menu, controller, folder, mods_menu.plain(mod ~= nil and (mod.title or mod.name) or folder))
  end

  function mods_menu.ask_delete(menu, controller, folder, title)
    local tabs = rawget(_G, "CoDxMapTabs")
    if type(tabs) ~= "table" or type(tabs.ShowChoice) ~= "function" then
      return
    end
    pcall(tabs.ShowChoice, menu, controller, mods_menu.text("CODX_MOD_DELETE"), mods_menu.text("CODX_MOD_DELETE_PROMPT") .. "\n\n" .. title,
      { { label = mods_menu.text("CODX_MOD_DELETE"), run = function()
          if mods_menu.is_loaded(folder) then
            mods_menu.drop(folder)
          end
          mods_menu.deleting = { folder = folder, title = title, controller = controller, menu = menu }
          note("mods: deleting " .. folder)
          pcall(Engine.SetDvar, "codx_mods_delete", folder)
          flush()
        end },
        { label = mods_menu.text("MENU_CANCEL"), focus = true } })
  end

  function mods_menu.refresh(menu, controller)
    pcall(Engine.SetDvar, "codx_usermaps_refresh", "1")
    flush()
  end

  function mods_menu.refreshed()
    local menu = mods_menu.menu
    if not mods_menu.element(menu) then
      return
    end
    local list = mods_menu.mod_list(menu)
    if list ~= nil and type(list.updateDataSource) == "function" then
      pcall(list.updateDataSource, list)
    end
    mods_menu.refresh_prompt(nil, state.controller)
  end

  function mods_menu.deleted(id, removed, message)
    local job = mods_menu.deleting
    mods_menu.deleting = nil
    if removed then
      return
    end
    local menu = mods_menu.menu
    if not mods_menu.element(menu) then
      menu = job ~= nil and job.menu or nil
    end
    local tabs = rawget(_G, "CoDxMapTabs")
    if mods_menu.element(menu) and type(tabs) == "table" and type(tabs.ShowChoice) == "function" then
      pcall(tabs.ShowChoice, menu, job ~= nil and job.controller or state.controller or 0, mods_menu.text("CODX_MOD_DELETE"),
        Engine.Localize("CODX_MOD_DELETE_FAILED", job ~= nil and job.title or tostring(id), mods_menu.text(tostring(message))),
        { { label = mods_menu.text("MENU_OK"), focus = true } })
    end
  end

  function mods_menu.load(self, element, controller, ...)
    local folder = mods_menu.folder_of(element, self, ...)
    if mods_menu.is_loaded(folder) then
      mods_menu.drop(folder)
      note("mods: unloaded " .. folder)
      mods_menu.refresh_prompt(element, controller)
      flush()
      return
    end
    local mod = folder ~= nil and mods_menu.find(folder) or nil
    if mod == nil then
      return
    end
    local names = mods_menu.loaded()
    if #names >= mods_menu.most then
      warn("mods: " .. mod.name .. " was not loaded, " .. tostring(mods_menu.most) .. " mods are loaded already")
      flush()
      return
    end
    names[#names + 1] = mod.name
    mods_menu.choose(names)
    note("mods: loaded " .. mod.name)
    mods_menu.refresh_prompt(element, controller)
    flush()
  end

  function mods_menu.unload(self, element, controller)
    if #mods_menu.loaded() == 0 then
      return
    end
    mods_menu.choose({})
    note("mods: unloaded all mods")
    mods_menu.refresh_prompt(element, controller)
    flush()
  end

  function mods_menu.find(folder)
    for _, mod in ipairs(mods_menu.list()) do
      if type(mod) == "table" and type(mod.name) == "string" and type(folder) == "string" and string.lower(mod.name) == string.lower(folder) then
        return mod
      end
    end
    return nil
  end

  function mods_menu.define(name, fn)
    if rawget(_G, name) == nil then
      rawset(_G, name, fn)
    end
  end

  function mods_menu.define_globals()
    mods_menu.define("Mods_Enabled", function()
      return false
    end)
    rawset(_G, "Mods_IsUsingMods", function()
      return #mods_menu.loaded() > 0
    end)
    rawset(_G, "Mods_UsingModsUgcName", function()
      return mods_menu.loaded()[1] or ""
    end)
    rawset(_G, "Mods_LoadMod", mods_menu.load)
    rawset(_G, "Mods_Unload", function(...)
      mods_menu.unload(...)
    end)
    mods_menu.define("Mods_RefreshListMods", function()
    end)
    if type(engine) == "table" and rawget(engine, "Mods_Lists_UpdateMods") == nil then
      rawset(engine, "Mods_Lists_UpdateMods", function()
      end)
    end
    local holder = rawget(_G, "DataSources")
    if type(holder) == "table" and type(rawget(_G, "DataSourceHelpers")) == "table" and (mods_menu.source == nil or holder.ModsLoadEntry ~= mods_menu.source) then
      holder.ModsLoadEntry = DataSourceHelpers.ListSetup("ModsLoadEntry", function()
        local items = {}
        for _, mod in ipairs(mods_menu.list()) do
          if type(mod) == "table" and type(mod.name) == "string" then
            table.insert(items, { models = { name = string.upper(mods_menu.plain(mod.title or mod.name)), displayText = string.upper(mods_menu.plain(mod.title or mod.name)),
              text = string.upper(mods_menu.plain(mod.title or mod.name)), buttonText = string.upper(mods_menu.plain(mod.title or mod.name)), ugcName = mod.name, internalName = mod.name, folder = mod.name,
              description = mod.description or "", image = mod.image or "", Image = mod.image or "", mapName = mod.name, mapLocation = "",
              mapDescription = mod.description or "", playingCount = "", dlcIndex = 0 }, properties = { purchasable = false } })
          end
        end
        return items
      end)
      mods_menu.source = holder.ModsLoadEntry
    end
  end

  function mods_menu.mod_list(menu)
    local widget = mods_menu.element(menu) and menu.WidgetModsLoad0 or nil
    local list = mods_menu.element(widget) and widget.ListMods or nil
    if mods_menu.element(list) then
      return list
    end
    return nil
  end

  function mods_menu.focused_folder(menu)
    local list = mods_menu.mod_list(menu)
    local active = list ~= nil and list.activeWidget or nil
    if not mods_menu.element(active) then
      return nil
    end
    local ok, value = pcall(function()
      local model = active:getModel()
      return model and engine.GetModelValue(engine.GetModel(model, "folder")) or nil
    end)
    if ok and type(value) == "string" and value ~= "" then
      return value
    end
    return nil
  end

  function mods_menu.plain(text)
    return (string.gsub(tostring(text or ""), "%^%d", ""))
  end
end
