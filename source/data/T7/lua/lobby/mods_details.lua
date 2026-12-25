do
  local mods_menu = Lobby.mods_menu

  function mods_menu.scroll_at(scroll)
    if scroll.anim_to == nil or scroll.anim_duration == nil or scroll.anim_duration <= 0 then
      return scroll.offset or 0
    end
    local done = math.min(1, math.max(0, (mods_menu.now() - scroll.anim_start) / scroll.anim_duration))
    return scroll.anim_from + (scroll.anim_to - scroll.anim_from) * done
  end

  function mods_menu.place_thumb(scroll, offset, duration)
    local thumb = scroll.thumb
    if not mods_menu.element(thumb) then
      return
    end
    if scroll.distance <= 1 or scroll.visible <= 0 then
      thumb:setAlpha(0)
      return
    end
    local track = scroll.visible - 2 * (mods_menu.details.bar_inset or 0)
    local size = math.max(mods_menu.details.thumb_min, track * scroll.visible / (scroll.visible + scroll.distance))
    local top = (track - size) * math.min(1, math.max(0, offset / scroll.distance))
    thumb:setAlpha(1)
    thumb:beginAnimation("codx_thumb", math.max(1, math.floor(duration)), false, false, CoD.TweenType.Linear)
    thumb:setTopBottom(true, false, top, top + size)
  end

  function mods_menu.animate(scroll, duration, offset)
    scroll.animation = scroll.generation
    scroll.anim_from = mods_menu.scroll_at(scroll)
    scroll.anim_to = offset
    scroll.anim_start = mods_menu.now()
    scroll.anim_duration = math.max(1, math.floor(duration))
    scroll.offset = offset
    scroll.text:beginAnimation("codx_scroll", scroll.anim_duration, false, false, CoD.TweenType.Linear)
    scroll.text:setTopBottom(true, false, -offset, mods_menu.details.line - offset)
    mods_menu.place_thumb(scroll, offset, scroll.anim_duration)
  end

  function mods_menu.move(scroll, offset)
    scroll.offset = offset
    scroll.anim_to = nil
    scroll.text:beginAnimation("codx_manual", 1, false, false, CoD.TweenType.Linear)
    scroll.text:setTopBottom(true, false, -offset, mods_menu.details.line - offset)
    mods_menu.place_thumb(scroll, offset, 1)
  end

  function mods_menu.stick_y(scroll)
    if scroll.stick == nil then
      local stick = engine.GetModel(engine.GetModelForController(state.controller or 0), "RightStick")
      scroll.stick = stick and engine.GetModel(stick, "Y") or false
    end
    if not scroll.stick then
      return 0
    end
    local value = engine.GetModelValue(scroll.stick)
    return type(value) == "number" and value or 0
  end

  function mods_menu.stick(scroll, event)
    local d = mods_menu.details
    if scroll.distance <= 1 then
      return
    end
    local y = mods_menu.stick_y(scroll)
    local now = mods_menu.now()
    if math.abs(y) > d.deadzone then
      if not scroll.manual then
        scroll.manual = true
        scroll.offset = mods_menu.scroll_at(scroll)
        scroll.generation = scroll.generation + 1
      end
      local elapsed = type(event) == "table" and tonumber(event.timeElapsed) or 16
      local offset = scroll.offset - y * d.stick_speed * math.min(elapsed, 100) / 1000
      mods_menu.move(scroll, math.max(0, math.min(scroll.distance, offset)))
      scroll.touched = now
      return
    end
    if scroll.manual and now - (scroll.touched or 0) >= d.resume then
      scroll.manual = false
      scroll.generation = scroll.generation + 1
      if scroll.offset >= scroll.distance - 1 then
        scroll.phase = "bottom"
        mods_menu.animate(scroll, d.hold, scroll.distance)
      else
        scroll.phase = "down"
        mods_menu.animate(scroll, (scroll.distance - scroll.offset) / d.speed * 1000, scroll.distance)
      end
    end
  end

  function mods_menu.reset(scroll, visible)
    local d = mods_menu.details
    scroll.generation = scroll.generation + 1
    if type(scroll.text.completeAnimation) == "function" then
      pcall(scroll.text.completeAnimation, scroll.text)
    end
    scroll.offset = 0
    scroll.anim_to = nil
    scroll.manual = false
    scroll.visible = visible
    scroll.text:setTopBottom(true, false, 0, d.line)
    local ok, height = pcall(scroll.text.getTextHeightForWidth, scroll.text, scroll.width or d.width)
    scroll.distance = 0
    if ok and type(height) == "number" then
      scroll.distance = math.max(0, height - visible + 6)
    end
    scroll.phase = "top"
    mods_menu.place_thumb(scroll, 0, 1)
    if scroll.distance > 1 then
      mods_menu.animate(scroll, d.hold, 0)
    end
  end

  function mods_menu.step(scroll)
    local d = mods_menu.details
    if scroll.animation ~= scroll.generation or scroll.distance <= 1 then
      return
    end
    if scroll.phase == "top" then
      scroll.phase = "down"
      mods_menu.animate(scroll, scroll.distance / d.speed * 1000, scroll.distance)
    elseif scroll.phase == "down" then
      scroll.phase = "bottom"
      mods_menu.animate(scroll, d.hold, scroll.distance)
    else
      scroll.phase = "top"
      scroll.text:setTopBottom(true, false, 0, d.line)
      scroll.offset = 0
      scroll.anim_to = nil
      mods_menu.animate(scroll, d.hold, 0)
    end
  end

  function mods_menu.white(image)
    local register = rawget(_G, "RegisterImage")
    if type(register) == "function" then
      pcall(function()
        image:setImage(register("white"))
      end)
    end
  end

  function mods_menu.box(parent, left, top, right, bottom, r, g, b, alpha)
    local image = LUI.UIImage.new()
    mods_menu.white(image)
    image:setLeftRight(true, false, left, right)
    image:setTopBottom(true, false, top, bottom)
    image:setRGB(r, g, b)
    image:setAlpha(alpha)
    parent:addElement(image)
    return image
  end

  function mods_menu.chip(panel, text)
    local d = mods_menu.details
    panel.title:setText(text)
    local ok, width = pcall(panel.title.getTextWidth, panel.title)
    if not ok or type(width) ~= "number" or width <= 0 then
      width = 300
    end
    panel.chip:setLeftRight(true, false, d.chip_left, d.chip_left + width + d.chip_pad * 2)
    panel.chip:setAlpha(text ~= "" and 1 or 0)
    panel.title:setAlpha(text ~= "" and 1 or 0)
  end

  function mods_menu.add_tag(panel, menu, image)
    local d = mods_menu.details
    local warn = LUI.UIText.new()
    warn:setTTF("fonts/RefrigeratorDeluxe-Regular.ttf")
    warn:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_RIGHT)
    warn:setRGB(1, 0.2, 0.2)
    warn:setLeftRight(true, false, d.image_right - 640, d.image_right)
    warn:setTopBottom(true, false, d.image_top - 17, d.image_top - 1)
    warn:setText("")
    panel:addElement(warn)
    panel.tag_warn = warn
    local tabs = rawget(_G, "CoDxMapTabs")
    if type(tabs) ~= "table" or type(tabs.MakeBadges) ~= "function" or type(tabs.SetBadges) ~= "function" then
      warn_once("mods tag missing", "mods: the map list's type tag is not loaded, mods show no type tag")
      return
    end
    local badges = tabs.MakeBadges(image, menu, state.controller or 0)
    if badges == nil then
      warn_once("mods tag make", "mods: the type tag could not be built over the preview picture")
      return
    end
    badges.holder:setAlpha(0)
    panel.badges = badges
  end

  function mods_menu.show_tag(panel, mod)
    local badges = panel.badges
    if mod == nil then
      if badges ~= nil then
        badges.holder:setAlpha(0)
      end
      panel.tag_warn:setText("")
      return
    end
    if badges ~= nil then
      local key = nil
      if mod.scripts == true then
        key = mod.raw == true and "CODX_RAW_SCRIPT_CAPS" or "CODX_COMPILED_CAPS"
      end
      CoDxMapTabs.SetBadges(badges, mod.ported == true, nil, nil, key)
    end
    panel.tag_warn:setText(mod.usb == true and mods_menu.text("CODX_USB_SLOW") or "")
  end

  function mods_menu.show_details(panel, folder)
    local d = mods_menu.details
    local mod = mods_menu.find(folder)
    panel.folder = folder
    mods_menu.chip(panel, mod ~= nil and mods_menu.plain(mod.title or mod.name) or "")
    local register = rawget(_G, "RegisterImage")
    local picture = false
    if mod ~= nil and type(register) == "function" then
      local name = type(mod.image) == "string" and mod.image ~= "" and mod.image or d.missing_image
      picture = pcall(function()
        panel.image:setImage(register(name))
      end)
    end
    panel.image:setAlpha(picture and 1 or 0)
    panel.header:setAlpha(mod ~= nil and 1 or 0)
    mods_menu.show_tag(panel, mod)
    local description = mod ~= nil and type(mod.description) == "string" and mod.description ~= "" and mod.description or
      (mod ~= nil and mods_menu.text("CODX_MODS_NO_DESCRIPTION") or "")
    panel.text:setText(description)
    mods_menu.reset(panel.scroll, d.text_bottom - d.text_top)
    panel.bar:setAlpha(panel.scroll.distance > 1 and 1 or 0)
  end

  function mods_menu.add_details(menu)
    local d = mods_menu.details
    for _, name in ipairs({ "VersionText", "ModNameText", "DetailsTextBox" }) do
      if mods_menu.element(menu[name]) then
        menu[name]:setAlpha(0)
      end
    end
    local panel = LUI.UIElement.new()
    panel:setLeftRight(true, true, 0, 0)
    panel:setTopBottom(true, true, 0, 0)
    mods_menu.box(panel, d.image_left, d.image_top, d.image_right, d.image_bottom, 0, 0, 0, 0.45)
    local image = mods_menu.box(panel, d.image_left, d.image_top, d.image_right, d.image_bottom, 1, 1, 1, 0)
    mods_menu.add_tag(panel, menu, image)
    mods_menu.box(panel, d.image_left, d.band_top, d.image_right, d.image_bottom, 0, 0, 0, 0.35)
    local chip = mods_menu.box(panel, d.chip_left, d.chip_top, d.chip_left + 300, d.chip_bottom, 1, 1, 1, 0)
    local title = LUI.UIText.new()
    title:setLeftRight(true, false, d.chip_left + d.chip_pad, d.image_right)
    title:setTopBottom(true, false, d.chip_top + 2, d.chip_bottom - 2)
    title:setTTF("fonts/RefrigeratorDeluxe-Regular.ttf")
    title:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
    title:setRGB(0.08, 0.08, 0.08)
    title:setAlpha(0)
    panel:addElement(title)
    local header = LUI.UIText.new()
    header:setLeftRight(true, false, d.text_left, d.text_right)
    header:setTopBottom(true, false, d.header_top, d.header_bottom)
    header:setTTF("fonts/default.ttf")
    header:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
    header:setText(mods_menu.text("CODX_MODS_DESCRIPTION_CAPS"))
    header:setAlpha(0)
    panel:addElement(header)
    local holder = LUI.UIElement.new()
    holder:setLeftRight(true, false, d.text_left, d.text_right)
    holder:setTopBottom(true, false, d.text_top, d.text_bottom)
    holder:setUseStencil(true)
    local text = LUI.UIText.new()
    text:setLeftRight(true, false, 0, d.width)
    text:setTopBottom(true, false, 0, d.line)
    text:setTTF("fonts/default.ttf")
    text:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
    text:setRGB(0.9, 0.9, 0.9)
    text:setText("")
    holder:addElement(text)
    panel:addElement(holder)
    local bar = LUI.UIElement.new()
    bar:setLeftRight(true, false, d.bar_left, d.bar_left + d.bar)
    bar:setTopBottom(true, false, d.text_top, d.text_bottom)
    bar:setAlpha(0)
    local track = mods_menu.box(bar, 0, 0, d.bar, d.text_bottom - d.text_top, 1, 1, 1, 0.2)
    local thumb = mods_menu.box(bar, 0, 0, d.bar, d.thumb_min, 1, 0.5, 0.15, 0)
    local tabs = rawget(_G, "CoDxMapTabs")
    if type(tabs) == "table" and type(tabs.StockFrame) == "function" then
      local framed_ok, framed = pcall(tabs.StockFrame, bar)
      if framed_ok and framed then
        pcall(tabs.TrackLook, track)
        d.bar_inset = 12
        bar:setTopBottom(true, false, d.text_top + d.bar_inset, d.text_bottom - d.bar_inset)
        track:setTopBottom(true, false, 0, d.text_bottom - d.text_top - 2 * d.bar_inset)
      end
    end
    panel:addElement(bar)
    panel.title = title
    panel.chip = chip
    panel.image = image
    panel.header = header
    panel.text = text
    panel.bar = bar
    panel.scroll = { text = text, thumb = thumb, generation = 0, animation = -1, distance = 0, offset = 0, visible = 0, phase = "top" }
    text:registerEventHandler("transition_complete_codx_scroll", function(element, event)
      if type(event) == "table" and event.interrupted then
        return
      end
      local ok, err = pcall(mods_menu.step, panel.scroll)
      if not ok then
        warn_once("mods scroll " .. tostring(err), "mods: details scroll failed: " .. tostring(err))
      end
    end)
    panel:addElement(LUI.UITimer.newElementTimer(16, false, function(event)
      local ok, err = pcall(function()
        local folder = mods_menu.focused_folder(menu)
        if folder ~= panel.folder then
          mods_menu.show_details(panel, folder)
        end
        mods_menu.stick(panel.scroll, event)
      end)
      if not ok then
        warn_once("mods details " .. tostring(err), "mods: details update failed: " .. tostring(err))
      end
    end))
    menu:addElement(panel)
    return panel
  end
end
