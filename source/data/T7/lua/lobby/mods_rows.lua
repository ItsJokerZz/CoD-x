do
  local mods_menu = Lobby.mods_menu

  function mods_menu.shape_list(menu)
    local d = mods_menu.details
    local widget = menu.WidgetModsLoad0
    if mods_menu.element(widget) then
      widget:setLeftRight(true, false, d.list_left, d.list_right)
      if mods_menu.element(widget.BackgroundDark) then
        widget.BackgroundDark:setAlpha(0)
      end
    end
  end

  function mods_menu.marquee_rows(list)
    local tabs = rawget(_G, "CoDxMapTabs")
    if type(tabs) ~= "table" or type(tabs.AttachMarquee) ~= "function" then
      warn_once("mods marquee missing", "mods: the map list's scrolling text is not loaded, long mod names are cut instead")
      return
    end
    if mods_menu.element(list.itemStencil) then
      mods_menu.marquee_rows(list.itemStencil)
    end
    local child = list:getFirstChild()
    local count = 0
    while child ~= nil and count < 64 do
      count = count + 1
      if mods_menu.element(child.btnDisplayText) and child.btnDisplayText.codxMarquee == nil then
        tabs.AttachMarquee(child, child.btnDisplayText, child.btnDisplayTextStroke, mods_menu.details.row_room, false)
      end
      child = child:getNextSibling()
    end
  end

  function mods_menu.zm_buttons(menu)
    local list = mods_menu.mod_list(menu)
    if list == nil then
      warn("mods: the mod list was not found, its rows keep the PC style")
      return
    end
    if rawget(cod, "List1ButtonLarge_ZM") == nil then
      local ok, err = try_require("ui.uieditor.widgets.ZMInventory.ZMMapSelection.List1ButtonLarge_ZM")
      if not ok then
        warn("mods: the map list button could not be loaded, the rows keep the PC style: " .. tostring(err))
        return
      end
    end
    local button = rawget(cod, "List1ButtonLarge_ZM")
    if type(button) ~= "table" then
      warn("mods: the map list button is missing, the rows keep the PC style")
      return
    end
    list:setWidgetType(button)
    pcall(list.setSpacing, list, 4)
    pcall(list.updateDataSource, list)
    menu:addElement(LUI.UITimer.newElementTimer(250, false, function()
      local ok, err = pcall(mods_menu.marquee_rows, list)
      if not ok then
        warn_once("mods marquee " .. tostring(err), "mods: long mod names could not scroll: " .. tostring(err))
      end
    end))
    local tabs = rawget(_G, "CoDxMapTabs")
    if type(tabs) == "table" and type(tabs.ListBar) == "function" then
      pcall(tabs.ListBar, menu, list, function()
        local ids = {}
        for _, mod in ipairs(mods_menu.list()) do
          if type(mod) == "table" and type(mod.name) == "string" then
            ids[#ids + 1] = mod.name
          end
        end
        return ids
      end, function()
        return mods_menu.focused_folder(menu)
      end, 36, nil)
    end
  end

  function mods_menu.decorate(menu)
    for _, part in ipairs({ { "details", mods_menu.add_details }, { "list style", mods_menu.shape_list }, { "rows", mods_menu.zm_buttons } }) do
      local ok, err = pcall(part[2], menu)
      if not ok then
        warn("mods: adding the " .. part[1] .. " failed: " .. tostring(err))
      end
    end
  end

  function mods_menu.hide_children(element)
    if not mods_menu.element(element) then
      return
    end
    local child = element:getFirstChild()
    while child ~= nil do
      child:setAlpha(0)
      child = child:getNextSibling()
    end
  end

  function mods_menu.row_focus(entry, row)
    local name = entry.ModName
    local ok, focused = pcall(entry.isInFocus, entry)
    focused = ok and focused == true
    if focused then
      name:setRGB(row.dark.r, row.dark.g, row.dark.b)
    else
      name:setRGB(0.92, 0.92, 0.92)
    end
    if row.focused == focused then
      return
    end
    row.focused = focused
    if focused then
      local _, top, _, bottom = name:getLocalRect()
      local measured, width = pcall(name.getTextWidth, name)
      if not measured or type(width) ~= "number" or width <= 0 then
        width = 300
      end
      local left = row.left - row.pad
      local right = row.left + width + row.pad
      top = (type(top) == "number" and top or 0) - 3
      bottom = (type(bottom) == "number" and bottom or 26) + 3
      row.glow:setLeftRight(true, false, left - 4, right + 4)
      row.glow:setTopBottom(true, false, top - 4, bottom + 4)
      row.button:setLeftRight(true, false, left, right)
      row.button:setTopBottom(true, false, top, bottom)
    end
    row.glow:setAlpha(focused and 0.3 or 0)
    row.button:setAlpha(focused and 1 or 0)
  end

  function mods_menu.restyle_row(entry)
    for _, holder in ipairs({ "FocusWidgetBG1", "FocusWidgetBG2", "FocusWidgetWhiteBars", "FocusWidgetWhiteBars0" }) do
      mods_menu.hide_children(entry[holder])
    end
    local name = entry.ModName
    if not mods_menu.element(name) then
      return
    end
    name:setTTF("fonts/RefrigeratorDeluxe-Regular.ttf")
    local left = name:getLocalRect()
    local row = { left = type(left) == "number" and left or 0, pad = 14, dark = { r = 0.33, g = 0.06, b = 0.02 } }
    row.glow = LUI.UIImage.new()
    mods_menu.white(row.glow)
    row.glow:setRGB(1, 0.4, 0.05)
    row.glow:setAlpha(0)
    row.button = LUI.UIImage.new()
    mods_menu.white(row.button)
    row.button:setRGB(1, 0.42, 0.08)
    row.button:setAlpha(0)
    LUI.UIElement.addElementBefore(row.glow, name)
    LUI.UIElement.addElementBefore(row.button, name)
    entry:addElement(LUI.UITimer.newElementTimer(33, false, function()
      local ok, err = pcall(mods_menu.row_focus, entry, row)
      if not ok then
        warn_once("mods row focus " .. tostring(err), "mods: the row highlight failed: " .. tostring(err))
      end
    end))
  end

  function mods_menu.wrap_rows()
    local entry_class = rawget(cod, "EntryModsLoad")
    if type(entry_class) ~= "table" or type(entry_class.new) ~= "function" or mods_menu.rows_wrapped then
      return
    end
    mods_menu.rows_wrapped = true
    local make = entry_class.new
    entry_class.new = function(...)
      local entry = make(...)
      local ok, err = pcall(mods_menu.restyle_row, entry)
      if not ok then
        warn_once("mods row " .. tostring(err), "mods: restyling a mod row failed: " .. tostring(err))
      end
      return entry
    end
  end
end
