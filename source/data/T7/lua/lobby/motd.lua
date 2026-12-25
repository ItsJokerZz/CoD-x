do
  local motd = { showing = false, done = false, image = "codx_logo_motd", module = "ui.uieditor.menus.MOTD", pending = nil, pending_max = 40, search_depth = 6, card_alpha = 0.5, card_refresh_ms = 16, clear_parts = { "LobbyMemberBackingMask0", "BackgroundDarken", "overlayBg" }, card_bottom = 662, near_bottom = 120, hidden_parts = { "PromptBack" }, moved_parts = { "PromptSelect", "pixelLL", "pixelLL0", "Image1", "Image10" } }

  local function motd_message()
    return {
      title = CoDxText("CODX_MOTD_TITLE"),
      content_long = CoDxText("CODX_MOTD"),
      content_short = "",
      image = "",
      action = "",
      actionContext = "",
      actionString = "",
      hasBanner = false,
      messageID = 0,
      motdVersion = 0,
      type = "motd",
      isValid = true,
      singleView = true,
      messageViewReported = true,
    }
  end

  local function lobby_menu()
    local roots = lui.roots
    if type(roots) ~= "table" then
      return nil
    end
    for _, root in pairs(roots) do
      local child = root:getFirstChild()
      while child ~= nil do
        if child.menuName == "Lobby" then
          return child
        end
        child = child:getNextSibling()
      end
    end
    return nil
  end

  motd.wrap_marketing = function()
    local original = engine.GetMarketingMessage
    if type(original) ~= "function" or original == motd.marketing_wrapped then
      return
    end
    local wrapped = function(controller, location, ...)
      if motd.showing and location == "motd" then
        return motd_message()
      end
      return original(controller, location, ...)
    end
    motd.marketing_wrapped = wrapped
    engine.GetMarketingMessage = wrapped
  end

  motd.wrap_navigate = function()
    local original = rawget(_G, "NavigateToLobby")
    if type(original) ~= "function" or original == motd.navigate_wrapped then
      return
    end
    local wrapped = function(menu, target, ...)
      local data = rawget(_G, "LobbyData")
      if type(target) == "string" and type(data) == "table" and type(data.GetLobbyNav) == "function" then
        local read, now = pcall(data.GetLobbyNav)
        if read then
          for _, each in pairs(Lobby.ui_targets()) do
            if type(each) == "table" and each.name == target and each.id == now then
              return
            end
          end
        end
      end
      return original(menu, target, ...)
    end
    motd.navigate_wrapped = wrapped
    rawset(_G, "NavigateToLobby", wrapped)
  end

  motd.dress = function(popup)
    local holder = popup.MOTDMainImgContainer
    if holder == nil then
      error("the popup has no picture area", 0)
    end
    if holder.PopupImage ~= nil then
      holder.PopupImage:setAlpha(0)
    end
    if holder.codxLogo == nil then
      local logo = lui.UIImage.new()
      logo:setLeftRight(true, true, 0, 0)
      logo:setTopBottom(true, true, 0, 0)
      logo:setImage(RegisterImage(motd.image))
      holder:addElement(logo)
      holder.codxLogo = logo
    end
    if popup.motdFooter ~= nil then
      popup.motdFooter:setAlpha(0)
    end
    for _, name in ipairs(motd.hidden_parts) do
      if popup[name] ~= nil then
        popup[name]:setAlpha(0)
      end
    end
    local card = popup.BlackBack
    local read, _, top, _, bottom = pcall(function()
      return card:getLocalRect()
    end)
    if not read or type(bottom) ~= "number" then
      error("the card size could not be read", 0)
    end
    local grow = motd.card_bottom - bottom
    card:setTopBottom(true, false, top, motd.card_bottom)
    card:setRGB(0, 0, 0)
    card:setAlpha(motd.card_alpha)
    local function clear_dimming()
      for _, name in ipairs(motd.clear_parts) do
        if popup[name] ~= nil then
          popup[name]:setAlpha(0)
        end
      end
    end
    clear_dimming()
    if lui.UITimer ~= nil and type(lui.UITimer.newElementTimer) == "function" then
      popup:addElement(lui.UITimer.newElementTimer(motd.card_refresh_ms, false, function()
        card:setAlpha(motd.card_alpha)
        clear_dimming()
      end))
    end
    if popup.FEFeaturedFrame0 ~= nil then
      popup.FEFeaturedFrame0:setTopBottom(true, false, top, motd.card_bottom)
    end
    for _, name in ipairs(motd.moved_parts) do
      local part = popup[name]
      if part ~= nil then
        local got, part_left, part_top, part_right, part_bottom = pcall(function()
          return part:getLocalRect()
        end)
        if got and type(part_top) == "number" and part_top > bottom - motd.near_bottom then
          part:setTopBottom(true, false, part_top + grow, part_bottom + grow)
          if part_left >= 0 then
            part:setLeftRight(true, false, part_left, part_right)
          end
        end
      end
    end
    local got, picture_left, picture_top, picture_right, picture_bottom = pcall(function()
      return holder:getLocalRect()
    end)
    if got and type(picture_bottom) == "number" and picture_left >= 0 then
      holder:setLeftRight(true, false, picture_left - grow, picture_right)
      holder:setTopBottom(true, false, picture_top, picture_bottom + grow)
    end
  end

  motd.wrap_accept = function()
    local original = rawget(_G, "MOTDPopupAcceptAction")
    if type(original) ~= "function" or original == motd.accept_wrapped then
      return
    end
    local wrapped = function(self, element, controller, ...)
      if self ~= nil and self.MOTDMainImgContainer ~= nil and self.MOTDMainImgContainer.codxLogo ~= nil then
        GoBack(self, controller)
        return
      end
      return original(self, element, controller, ...)
    end
    motd.accept_wrapped = wrapped
    rawset(_G, "MOTDPopupAcceptAction", wrapped)
  end

  motd.wrap_menu = function()
    local menus = lui.createMenu
    if type(menus) ~= "table" then
      return false
    end
    if type(menus.MOTD) ~= "function" then
      local loaded, err = try_require(motd.module)
      if not loaded or type(menus.MOTD) ~= "function" then
        warn("motd: the game's MOTD menu could not be loaded: " .. tostring(err))
        return false
      end
    end
    if menus.MOTD == motd.menu_wrapped then
      return true
    end
    local original = menus.MOTD
    local wrapped = function(...)
      local popup = original(...)
      if motd.showing and type(popup) == "table" then
        motd.showing = false
        local dressed, err = pcall(motd.dress, popup)
        if not dressed then
          warn("motd: setting the picture failed: " .. tostring(err))
        end
      end
      return popup
    end
    motd.menu_wrapped = wrapped
    menus.MOTD = wrapped
    return true
  end

  motd.search = function(element, depth)
    if element.MOTDMainImgContainer ~= nil then
      return element
    end
    if depth <= 0 then
      return nil
    end
    local child = element:getFirstChild()
    while child ~= nil do
      local found = motd.search(child, depth - 1)
      if found ~= nil then
        return found
      end
      child = child:getNextSibling()
    end
    return nil
  end

  motd.find_open = function()
    local roots = lui.roots
    if type(roots) ~= "table" then
      return nil
    end
    for _, root in pairs(roots) do
      local found = motd.search(root, motd.search_depth)
      if found ~= nil then
        return found
      end
    end
    return nil
  end

  motd.dress_open = function()
    if motd.pending == nil then
      return
    end
    local popup = motd.find_open()
    if popup == nil then
      motd.pending = motd.pending + 1
      if motd.pending > motd.pending_max then
        motd.pending = nil
        warn("motd: the open popup was not found")
      end
      return
    end
    motd.pending = nil
    local dressed, err = pcall(motd.dress, popup)
    if not dressed then
      warn("motd: setting the picture failed: " .. tostring(err))
    end
  end

  state.show_motd = function()
    motd.dress_open()
    if motd.done or engine.DvarString(nil, "codx_motd_due") ~= "1" then
      return
    end
    local menu = lobby_menu()
    if menu == nil then
      return
    end
    motd.done = true
    if not motd.wrap_menu() then
      return
    end
    motd.wrap_marketing()
    motd.wrap_navigate()
    motd.wrap_accept()
    motd.showing = true
    local controller = type(engine.GetPrimaryController) == "function" and engine.GetPrimaryController() or 0
    if type(sources.MtxCommsMOTD) == "table" and type(sources.MtxCommsMOTD.getModel) == "function" then
      local built, err = pcall(sources.MtxCommsMOTD.getModel, controller)
      if not built then
        warn("motd: filling the message failed: " .. tostring(err))
      end
    end
    local opened, err = pcall(OpenPopup, menu, "MOTD", controller)
    if opened then
      motd.pending = 0
      motd.dress_open()
      engine.SetDvar("codx_motd_due", "0")
      engine.SetDvar("codx_motd_seen", "1")
    else
      motd.showing = false
      warn("motd: opening the Message of the Day failed: " .. tostring(err))
    end
  end
end
