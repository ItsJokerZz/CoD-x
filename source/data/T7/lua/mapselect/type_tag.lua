do
  local Badge = { inkShift = 0.02, inkUp = 0.07, mpScale = 1.3, mpDrop = 9, mpText = 0.84, edge = 4, height = 26, padX = 10, inset = 3, minWidth = 56, charWidth = 9, grey = 0.5, alpha = 0.55, warnWidth = 640,
    warnHeight = 18, warnGap = 6, depth = 8, font = "fonts/RefrigeratorDeluxe-Regular.ttf", outline = 0.8, outlineAlpha = 0.35 }

  local function Alignment(name)
    local alignments = Enum ~= nil and Enum.LUIAlignment or nil
    return type(alignments) == "table" and alignments[name] or nil
  end

  function Tabs.LargestImage(parent, depth)
    if depth > Badge.depth or not IsElement(parent) or type(parent.getFirstChild) ~= "function" then
      return nil, 0
    end
    local best, area = nil, 0
    local child = parent:getFirstChild()
    while child ~= nil do
      if type(child.setImage) == "function" and type(child.getLocalRect) == "function" then
        local ok, left, top, right, bottom = pcall(child.getLocalRect, child)
        if ok and type(left) == "number" and type(top) == "number" and type(right) == "number" and type(bottom) == "number" then
          local size = math.abs((right - left) * (bottom - top))
          if size > area then
            best, area = child, size
          end
        end
      end
      local found, foundArea = Tabs.LargestImage(child, depth + 1)
      if found ~= nil and foundArea > area then
        best, area = found, foundArea
      end
      child = child:getNextSibling()
    end
    return best, area
  end

  local function MapImageOf(menu, kind)
    if not IsElement(menu) then
      return nil
    end
    if kind == "mp" then
      local info = menu.mapInfo
      if IsElement(info) and IsElement(info.image) then
        return info.image
      end
      return (Tabs.LargestImage(info, 0))
    end
    if IsElement(menu.MapPreview) then
      return menu.MapPreview
    end
    return nil
  end

  local function ImageRect(image)
    local ok, left, top, right, bottom = pcall(image.getLocalRect, image)
    if ok and type(left) == "number" and type(top) == "number" and type(right) == "number" and type(bottom) == "number" and
      left >= 0 and top >= 0 and right > left + 64 and bottom > top + 32 then
      return left, top, right, bottom
    end
    return nil
  end

  local function MakeOutline()
    local outline = LUI.UIElement.new()
    local register = rawget(_G, "RegisterImage")
    for _, side in ipairs({ { true, true, 0, 0, true, false, 0, 1 }, { true, true, 0, 0, false, true, -1, 0 },
      { true, false, 0, 1, true, true, 0, 0 }, { false, true, -1, 0, true, true, 0, 0 } }) do
      local line = LUI.UIImage.new()
      if type(register) == "function" then
        pcall(function()
          line:setImage(register("white"))
        end)
      end
      line:setRGB(Badge.outline, Badge.outline, Badge.outline)
      line:setAlpha(Badge.outlineAlpha)
      line:setLeftRight(side[1], side[2], side[3], side[4])
      line:setTopBottom(side[5], side[6], side[7], side[8])
      outline:addElement(line)
    end
    return outline
  end

  local function PlaceBadges(badges)
    local left, top, right, bottom = ImageRect(badges.image)
    if badges.outline ~= nil and badges.sibling and left ~= nil then
      badges.outline:setLeftRight(true, false, left - 1, right + 1)
      badges.outline:setTopBottom(true, false, top - 1, bottom + 1)
    end
    if badges.sibling and left ~= nil then
      badges.holder:setLeftRight(true, false, left, right)
      badges.holder:setTopBottom(true, false, top, bottom)
    end
  end

  local function LabelSize(badges)
    local label = badges.label
    local sub = label.SubTitle
    local back = label.StartMenuIdentitySubtitleBG00
    local top, right, bottom = 0, 0, 0
    local okL, _, t, r, b = pcall(label.getLocalRect, label)
    if okL and type(r) == "number" then
      top, right, bottom = t, r, b
    end
    if IsElement(back) then
      local okB, _, bt, br, bb = pcall(back.getLocalRect, back)
      if okB and type(br) == "number" and br > right then
        right = br
      end
      if okB and type(bt) == "number" and type(bb) == "number" and bb > bt then
        top, bottom = bt, bb
      end
    end
    local pad = badges.pad
    if badges.padText ~= badges.text or pad == nil then
      local okS, sl = pcall(sub.getLocalRect, sub)
      pad = okS and type(sl) == "number" and sl >= 0 and sl <= 40 and sl or 0
      badges.pad = pad
      badges.padText = badges.text
    end
    local needed = math.floor(Tabs.TextWidth(sub) + 2 * pad + 0.5)
    if needed > right then
      right = needed
      if IsElement(back) then
        local okB, bl = pcall(back.getLocalRect, back)
        back:setLeftRight(true, false, okB and type(bl) == "number" and bl or 0, right)
      end
    end
    local height = (type(top) == "number" and type(bottom) == "number" and bottom > top) and (bottom - top) or Badge.height
    return right, height, pad
  end

  local function CenterTagText(badges, pad)
    local sub = badges.label.SubTitle
    local okS, sl, st, _, sb = pcall(sub.getLocalRect, sub)
    local width = Tabs.TextWidth(sub)
    if not okS or type(sl) ~= "number" or type(st) ~= "number" or type(sb) ~= "number" or width <= 0 then
      return
    end
    if badges.subTop == nil then
      badges.subTop = st
      badges.subBottom = sb
    end
    local full = badges.subBottom - badges.subTop
    local tall = badges.corner == "left" and full * Badge.mpText or full
    local lift = tall * Badge.inkUp
    local top = badges.subTop + (full - tall) / 2 - lift
    local left = pad + width * Badge.inkShift
    if badges.corner == "left" and type(badges.boxWidth) == "number" and badges.boxWidth > width then
      left = (badges.boxWidth - width) / 2 + width * Badge.inkShift
    end
    if math.abs(sl - left) < 0.5 and math.abs(st - top) < 0.5 then
      return
    end
    sub:setLeftRight(true, false, left, left + width)
    sub:setTopBottom(true, false, top, top + tall)
  end

  local function SizeTag(badges, text)
    if badges.label ~= nil then
      local width, height, pad = LabelSize(badges)
      if width <= 0 then
        return
      end
      Try("tag center", CenterTagText, badges, pad)
      local shift = badges.shift or 0
      local corner = badges.corner
      if badges.boxWidth ~= width or badges.boxHeight ~= height or badges.boxShift ~= shift or badges.boxCorner ~= corner then
        badges.boxWidth = width
        badges.boxHeight = height
        badges.boxShift = shift
        badges.boxCorner = corner
        if corner == "left" then
          local grow = (Badge.mpScale - 1) / 2
          local drop = Badge.mpDrop
          badges.box:setLeftRight(true, false, width * grow, width * grow + width)
          badges.box:setTopBottom(true, false, height * grow + drop, height * grow + drop + height)
          pcall(badges.box.setScale, badges.box, Badge.mpScale)
        else
          pcall(badges.box.setScale, badges.box, 1)
          badges.box:setLeftRight(false, true, -Badge.edge - width + shift, -Badge.edge + shift)
          badges.box:setTopBottom(true, false, Badge.edge, Badge.edge + height)
        end
      end
      return
    end
    local width = Tabs.TextWidth(badges.tag)
    if width <= 0 then
      width = #text * Badge.charWidth
    end
    width = math.floor(width + 2 * Badge.padX + 0.5)
    if width < Badge.minWidth then
      width = Badge.minWidth
    end
    local right = -Badge.edge + (badges.shift or 0)
    local left = right - width
    local top = Badge.edge
    local bottom = top + Badge.height
    local fromRight = true
    if badges.corner == "left" then
      left = Badge.edge
      right = left + width
      fromRight = false
    end
    badges.back:setLeftRight(not fromRight, fromRight, left, right)
    badges.back:setTopBottom(true, false, top, bottom)
    badges.tag:setLeftRight(not fromRight, fromRight, left, right)
    badges.tag:setTopBottom(true, false, top + Badge.inset, bottom - Badge.inset)
  end

  local function BadgeText(parent, alignment, r, g, b)
    local text = LUI.UIText.new()
    text:setTTF(Badge.font)
    local align = Alignment(alignment)
    if align ~= nil then
      text:setAlignment(align)
    end
    text:setRGB(r, g, b)
    text:setText("")
    parent:addElement(text)
    return text
  end

  local function GameLabel(menu, controller)
    local class = type(CoD) == "table" and rawget(CoD, "MapVoteLabelLower") or nil
    if type(class) ~= "table" or type(class.new) ~= "function" then
      return nil
    end
    local ok, label = pcall(class.new, menu, controller or 0)
    if ok and IsElement(label) and IsElement(label.SubTitle) then
      return label
    end
    return nil
  end

  function Tabs.MakeBadges(image, menu, controller)
    if type(LUI.UIText) ~= "table" or type(LUI.UIImage) ~= "table" then
      return nil
    end
    local okParent, parent = pcall(image.getParent, image)
    local sibling = okParent and IsElement(parent) and type(parent.addElement) == "function" and ImageRect(image) ~= nil
    if not sibling and type(image.addElement) ~= "function" then
      return nil
    end
    local holder = LUI.UIElement.new()
    holder:setLeftRight(true, true, 0, 0)
    holder:setTopBottom(true, true, 0, 0)
    local outline = MakeOutline()
    outline:setLeftRight(true, true, 0, 0)
    outline:setTopBottom(true, true, 0, 0)
    if sibling then
      parent:addElement(outline)
      parent:addElement(holder)
    else
      image:addElement(outline)
      image:addElement(holder)
    end
    local label = GameLabel(menu, controller)
    local back, tag, box = nil, nil, nil
    if label ~= nil then
      box = LUI.UIElement.new()
      box:setLeftRight(false, true, -Badge.edge - Badge.minWidth, -Badge.edge)
      box:setTopBottom(true, false, Badge.edge, Badge.edge + Badge.height)
      holder:addElement(box)
      box:addElement(label)
      tag = label.SubTitle
      tag:setRGB(1, 0.85, 0.1)
    else
      WarnOnce("tag game label", "the map location label is missing, the type tag uses a plain box")
      back = LUI.UIImage.new()
      local register = rawget(_G, "RegisterImage")
      if type(register) == "function" then
        pcall(function()
          back:setImage(register("white"))
        end)
      end
      back:setRGB(Badge.grey, Badge.grey, Badge.grey)
      back:setAlpha(Badge.alpha)
      back:setLeftRight(false, true, -Badge.edge - Badge.minWidth, -Badge.edge)
      back:setTopBottom(true, false, Badge.edge, Badge.edge + Badge.height)
      holder:addElement(back)
      tag = BadgeText(holder, "LUI_ALIGNMENT_CENTER", 1, 0.85, 0.1)
      tag:setLeftRight(false, true, -Badge.warnWidth, -Badge.edge)
      tag:setTopBottom(true, false, Badge.edge + Badge.inset, Badge.edge + Badge.height - Badge.inset)
    end
    local warn = BadgeText(holder, "LUI_ALIGNMENT_RIGHT", 1, 0.2, 0.2)
    warn:setLeftRight(false, true, -Badge.warnWidth, 0)
    warn:setTopBottom(true, false, -Badge.warnGap - Badge.warnHeight, -Badge.warnGap)
    local badges = { image = image, holder = holder, back = back, tag = tag, label = label, box = box, warn = warn, sibling = sibling, outline = outline }
    if LUI.UITimer ~= nil and type(LUI.UITimer.newElementTimer) == "function" then
      outline:addElement(LUI.UITimer.newElementTimer(250, false, function()
        Try("outline place", PlaceBadges, badges)
      end))
    end
    if label ~= nil and LUI.UITimer ~= nil and type(LUI.UITimer.newElementTimer) == "function" then
      holder:addElement(LUI.UITimer.newElementTimer(100, false, function()
        if badges.text ~= nil then
          Try("tag size", SizeTag, badges, badges.text)
        end
      end))
    end
    PlaceBadges(badges)
    return badges
  end

  function Tabs.SetBadges(badges, ported, usb, official, key)
    badges.holder:setAlpha(1)
    local shown = CoDxText(key or (official == true and "CODX_PS4_OFFICIAL_CAPS" or (ported == true and "CODX_PORTED_CAPS" or "CODX_PC_VERSION_CAPS")))
    if badges.text ~= shown then
      badges.text = shown
      badges.tag:setText(shown)
      badges.boxWidth = nil
      SizeTag(badges, shown)
    end
    PlaceBadges(badges)
    if usb ~= nil then
      badges.warn:setText(usb == true and CoDxText("CODX_USB_SLOW") or "")
    end
  end

  Tabs.OfficialDlc = function(id)
    local info = type(id) == "string" and type(CoD.mapsTable) == "table" and CoD.mapsTable[id] or nil
    local pack = type(info) == "table" and info.codx_custom ~= true and tonumber(info.dlc_pack) or nil
    if pack ~= nil and pack > 0 then
      return { id = id, official = true }
    end
    return nil
  end

  function Tabs.ShowBadges(menu, watch, element)
    Tabs.focusedId = nil
    local map = Tabs.FocusedCustom(element, menu, watch.kind, watch.controller)
    if map == nil then
      map = Tabs.OfficialDlc(Tabs.focusedId)
    end
    local image = MapImageOf(menu, watch.kind)
    local badges = watch.badges
    if badges ~= nil and badges.image ~= image then
      pcall(badges.holder.close, badges.holder)
      badges = nil
      watch.badges = nil
    end
    if map == nil then
      if badges ~= nil then
        badges.holder:setAlpha(0)
      end
      return
    end
    if badges == nil then
      if not IsElement(image) then
        WarnOnce("badge image " .. watch.kind, "the " .. watch.kind .. " map picture was not found, no type tag")
        return
      end
      badges = Tabs.MakeBadges(image, menu, watch.controller)
      if badges == nil then
        WarnOnce("badge make " .. watch.kind, "the " .. watch.kind .. " type tag could not be built")
        return
      end
      watch.badges = badges
    end
    Tabs.SetBadges(badges, map.ported, map.official ~= true and map.usb == true, map.official == true)
  end
end
