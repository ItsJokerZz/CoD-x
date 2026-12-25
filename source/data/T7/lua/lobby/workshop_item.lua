do
  local Workshop = Lobby.workshop
  local mods_menu = Lobby.mods_menu
  local place = { left = 64, top = 100, width = 576, height = 324, strip_top = 436, strip_width = 108, strip_height = 60, strip_gap = 9, strip_shown = 5,
    text_left = 668, text_right = 1204, text_top = 262, text_bottom = 644, bar_left = 1212 }

  local function uninstalling()
    local tabs = rawget(_G, "CoDxMapTabs")
    return mods_menu.deleting ~= nil or (type(tabs) == "table" and tabs.uninstalling ~= nil)
  end

  local function uninstall_label()
    local install = Workshop.install_of(Workshop.item.id)
    if Workshop.owned[Workshop.item.id] == nil or uninstalling() or (install ~= nil and install.state ~= "done") then
      return nil
    end
    return "CODX_MAPS_UNINSTALL"
  end

  local function uninstall(menu, controller)
    if uninstall_label() == nil then
      return
    end
    local item = Workshop.item
    local owned = Workshop.owned[item.id]
    local tabs = rawget(_G, "CoDxMapTabs")
    if owned.mod then
      mods_menu.ask_delete(menu, controller, owned.name, mods_menu.plain(item.title))
    elseif type(tabs) == "table" then
      tabs.AskUninstall(menu, controller, tabs.CustomById(owned.name) or { id = owned.name, name = item.title }, string.sub(owned.name, 1, 3) == "mp_" and "mp" or "zm")
    end
  end

  local function watch_uninstall(menu)
    local busy = uninstalling()
    if menu.codxUninstalling ~= busy then
      menu.codxUninstalling = busy
      Workshop.refresh_item()
    end
  end

  local function hand_over(menu)
    local tabs = rawget(_G, "CoDxMapTabs")
    for _, job in ipairs({ mods_menu.deleting or {}, type(tabs) == "table" and tabs.uninstalling or {} }) do
      if job.menu == menu then
        job.menu = Workshop.menu
      end
    end
  end

  local function shot_count(item)
    return (item.shots or 0) + 1
  end

  local function show_shot(menu)
    local item = Workshop.item
    local count = shot_count(item)
    Workshop.set_picture(menu.codxPicture, Workshop.ready[item.id .. "_" .. menu.codxShot] and item.id .. "_" .. menu.codxShot or item.id)
    local pad = Engine.LastInput_Gamepad()
    menu.codxShots:setText(count > 1 and (pad and Workshop.icon("shoulderl") or "Q") .. "  " .. (pad and Workshop.icon("shoulderr") or "E") .. "   " .. (menu.codxShot + 1) .. " / " .. count or "")
    local first = math.max(0, math.min(menu.codxShot - 2, count - place.strip_shown))
    for slot = 1, place.strip_shown do
      local thumb = menu.codxStrip[slot]
      local index = first + slot - 1
      local shown = count > 1 and index < count
      thumb.index = shown and index or nil
      if shown then
        Workshop.set_picture(thumb.image, item.id .. "_s" .. index)
        thumb.border:setAlpha(index == menu.codxShot and 1 or 0)
      else
        thumb.image:setAlpha(0)
        thumb.border:setAlpha(0)
      end
    end
  end

  local function go_to_shot(menu, shot)
    local count = shot_count(Workshop.item)
    if count < 2 then
      return
    end
    menu.codxShot = shot % count
    Workshop.ask("shot", Workshop.item.id, menu.codxShot)
    show_shot(menu)
  end

  Workshop.refresh_item = Workshop.guard("updating the details", function()
    local menu = Workshop.item_menu
    local item = Workshop.item
    if menu == nil or item == nil then
      return
    end
    show_shot(menu)
    menu.codxAuthor:setText(Workshop.author(item))
    menu.codxState.left = (menu.codxKind.right or place.text_left) + 8
    Workshop.show_state(menu.codxState, item.id, nil)
    local install = Workshop.install_of(item.id)
    if install ~= nil and install.state ~= "done" then
      menu.codxProgress:setText(Workshop.progress_text(install, true))
    else
      menu.codxProgress:setText(Workshop.owned[item.id] ~= nil and uninstalling() and CoDxText("CODX_MAPS_UNINSTALLING", item.title) or "")
    end
    pcall(cod.Menu.UpdateButtonShownState, menu, menu, menu.codxController, Enum.LUIButton.LUI_KEY_XBA_PSCROSS)
    pcall(cod.Menu.UpdateButtonShownState, menu, menu, menu.codxController, Enum.LUIButton.LUI_KEY_XBX_PSSQUARE)
  end)

  function Workshop.show_description(id, text)
    local menu = Workshop.item_menu
    if menu == nil or Workshop.item == nil or Workshop.item.id ~= id then
      return
    end
    menu.codxScroll.text:setText(text ~= "" and text or CoDxText("CODX_MODS_NO_DESCRIPTION"))
    mods_menu.reset(menu.codxScroll, place.text_bottom - place.text_top)
    menu.codxBar:setAlpha(menu.codxScroll.distance > 1 and 1 or 0)
  end

  local function press_label()
    local id = Workshop.item.id
    local install = Workshop.install_of(id)
    if install ~= nil and install.state ~= "done" then
      if install.state == "failed" or install.state == "stopped" then
        return "CODX_WORKSHOP_AGAIN"
      end
      return install.state ~= "checking" and "MENU_CANCEL" or nil
    end
    if Workshop.owned[id] ~= nil then
      return nil
    end
    return "CODX_WORKSHOP_INSTALL"
  end

  local function press()
    local label = press_label()
    local id = Workshop.item.id
    if label == "CODX_WORKSHOP_INSTALL" then
      Workshop.ask("install", id)
    elseif label == "CODX_WORKSHOP_AGAIN" then
      Workshop.ask("again", id)
    elseif label == "MENU_CANCEL" then
      Workshop.ask("remove", id)
    end
  end

  local function add_description(self)
    local holder = LUI.UIElement.new()
    holder:setLeftRight(true, false, place.text_left, place.text_right)
    holder:setTopBottom(true, false, place.text_top, place.text_bottom)
    holder:setUseStencil(true)
    local width = place.text_right - place.text_left
    local text = LUI.UIText.new()
    text:setLeftRight(true, false, 0, width)
    text:setTopBottom(true, false, 0, mods_menu.details.line)
    text:setTTF("fonts/default.ttf")
    text:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
    text:setRGB(0.85, 0.85, 0.85)
    text:setText("")
    holder:addElement(text)
    self:addElement(holder)
    local bar = LUI.UIElement.new()
    bar:setLeftRight(true, false, place.bar_left, place.bar_left + 4)
    bar:setTopBottom(true, false, place.text_top, place.text_bottom)
    bar:setAlpha(0)
    Workshop.box(bar, 0, 0, 4, place.text_bottom - place.text_top, 1, 1, 1, 0.2)
    local thumb = Workshop.box(bar, 0, 0, 4, mods_menu.details.thumb_min, 1, 0.5, 0.15, 0)
    self:addElement(bar)
    self.codxBar = bar
    self.codxScroll = { text = text, thumb = thumb, width = width, generation = 0, animation = -1, distance = 0, offset = 0, visible = 0, phase = "top" }
    text:registerEventHandler("transition_complete_codx_scroll", Workshop.guard("scrolling", function(element, event)
      if type(event) ~= "table" or not event.interrupted then
        mods_menu.step(self.codxScroll)
      end
    end))
    self:addElement(LUI.UITimer.newElementTimer(16, false, Workshop.guard("scrolling", function(event)
      mods_menu.stick(self.codxScroll, event)
    end)))
  end

  local function add_pictures(self)
    self.codxPicture = Workshop.box(self, place.left, place.top, place.left + place.width, place.top + place.height, 0.09, 0.09, 0.1, 1)
    self.codxStrip = {}
    for slot = 1, place.strip_shown do
      local left = place.left + (slot - 1) * (place.strip_width + place.strip_gap)
      local thumb = LUI.UIElement.new()
      thumb:setLeftRight(true, false, left, left + place.strip_width)
      thumb:setTopBottom(true, false, place.strip_top, place.strip_top + place.strip_height)
      thumb.border = Workshop.box(thumb, -2, -2, place.strip_width + 2, place.strip_height + 2, 1, 0.5, 0.15, 0)
      thumb.image = Workshop.box(thumb, 0, 0, place.strip_width, place.strip_height, 0.09, 0.09, 0.1, 0)
      thumb:setHandleMouse(true)
      thumb:registerEventHandler("leftmouseup", Workshop.guard("showing a picture", function()
        if thumb.index ~= nil then
          go_to_shot(self, thumb.index)
        end
        return true
      end))
      self:addElement(thumb)
      self.codxStrip[slot] = thumb
    end
    self.codxShots = Workshop.label(self, place.left, place.strip_top + place.strip_height + 10, place.left + place.width, place.strip_top + place.strip_height + 28, 0.65, 0.65, 0.65)
    self.codxShots:registerEventHandler("input_source_changed", Workshop.guard("showing the keys", function()
      show_shot(self)
    end))
  end

  function Workshop.create_item(controller)
    local item = Workshop.item
    local self = Workshop.base(Workshop.item_name, controller)
    self.codxShot = 0
    Workshop.item_menu = self
    Workshop.background(self, CoDxText("CODX_WORKSHOP_CAPS"), 1)
    self:makeFocusable()
    add_pictures(self)

    local left = place.text_left
    self.codxKind = Workshop.badge(self, left, 100, 20)
    self.codxState = Workshop.badge(self, left + 70, 100, 20)
    local title = Workshop.label(self, left, 126, 1500, 156, 1, 1, 1)
    Workshop.fit(title, item.title, 548)
    self.codxAuthor = Workshop.label(self, left, 160, 1216, 178, 0.8, 0.8, 0.8)
    local facts = Workshop.label(self, left, 182, 1216, 200, 0.65, 0.65, 0.65)
    facts:setText(item.unknown and "" or CoDxText("CODX_WORKSHOP_SUBSCRIBERS", item.subscribers) .. "   " .. item.size .. "   " .. CoDxText("CODX_WORKSHOP_UPDATED", item.updated))
    local votes = Workshop.label(self, left, 204, 1216, 222, 0.65, 0.65, 0.65)
    votes:setText(item.positive ~= nil and CoDxText("CODX_WORKSHOP_VOTES", item.positive, item.votes) or "")
    self.codxProgress = Workshop.label(self, left, 230, 1216, 248, 1, 0.6, 0.2)
    Workshop.show_kind(self.codxKind, item)
    add_description(self)
    Workshop.frame(self, controller)

    local keys = Enum.LUIButton
    Workshop.add_button_to(self, controller, self, keys.LUI_KEY_XBA_PSCROSS, press_label, Workshop.guard("installing", press))
    Workshop.add_button_to(self, controller, self, keys.LUI_KEY_XBX_PSSQUARE, uninstall_label, Workshop.guard("uninstalling", function(who)
      uninstall(self, who or controller)
    end), "DEL")
    self:addElement(LUI.UITimer.newElementTimer(250, false, Workshop.guard("watching the uninstall", function()
      watch_uninstall(self)
    end)))
    Workshop.add_button_to(self, controller, self, keys.LUI_KEY_XBB_PSCIRCLE, "MENU_BACK", function(who)
      GoBack(self, who or controller)
    end)
    local function picture_label()
      return nil
    end
    for _, turn in ipairs({ { keys.LUI_KEY_LB, -1, "Q" }, { keys.LUI_KEY_RB, 1, "E" }, { keys.LUI_KEY_LEFT, -1 }, { keys.LUI_KEY_RIGHT, 1 } }) do
      Workshop.add_button_to(self, controller, self, turn[1], picture_label, Workshop.guard("showing a picture", function()
        go_to_shot(self, self.codxShot + turn[2])
      end), turn[3])
    end

    if self.MenuFrame ~= nil then
      self.MenuFrame:setModel(self.buttonModel, controller)
    end
    self:processEvent({ name = "menu_loaded", controller = controller })
    self:processEvent({ name = "update_state", menu = self })

    LUI.OverrideFunction_CallOriginalSecond(self, "close", function(element)
      Workshop.item_menu = nil
      hand_over(element)
      Workshop.pictures_asked = nil
      if element.MenuFrame then
        element.MenuFrame:close()
      end
      Engine.UnsubscribeAndFreeModel(Engine.GetModel(Engine.GetModelForController(controller), Workshop.item_name .. ".buttonPrompts"))
      Workshop.repaint()
    end)

    Workshop.ask("details", item.id)
    Workshop.refresh_item()
    return self
  end
end
