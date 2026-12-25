function Tabs.ListBar(menu, list, idsOf, focusedOf, rowHeight, fixed)
  if not IsElement(list) then
    return
  end
  try_require("ui.uieditor.widgets.Scrollbars.verticalScrollbar")
  Try("stock bar tint", Tabs.WrapStockBar)
  list.loopEdges = true
  local ok, l, t, _, b = pcall(list.getLocalRect, list)
  if type(fixed) == "table" and fixed.top ~= nil then
    t, b = fixed.top, fixed.bottom
  elseif not ok or type(t) ~= "number" or type(b) ~= "number" or b <= t then
    WarnOnce("list bar rect", "list scrollbar: the list has no usable rect")
    return
  end
  local offsetX, offsetY = Tabs.OffsetIn(list, menu)
  local rows = math.max(1, math.floor((Tabs.MpLook.listBottom - offsetY - t) / rowHeight))
  local style = Tabs.BarStyle
  local listLeft = type(l) == "number" and l or 40
  list:setTopBottom(true, false, t, t + rows * rowHeight)
  list:setLeftRight(true, false, listLeft, style.left - style.listGap - offsetX)
  pcall(list.setVerticalCount, list, rows)
  Tabs.stockBar = nil
  if CoD.verticalScrollbar ~= nil then
    pcall(list.setVerticalScrollbar, list, CoD.verticalScrollbar)
  end
  local bar = Tabs.stockBar
  if IsElement(bar) then
    local okBar, bl, _, br = pcall(bar.getLocalRect, bar)
    if okBar and type(bl) == "number" then
      local base = offsetX + listLeft
      bar:setLeftRight(true, false, style.left - base, style.left - base + (br - bl))
    end
  end
  local counter = Tabs.Counter(menu, offsetX + listLeft, style.left - style.counterGap, offsetY + t + rows * rowHeight + style.counterGap, list, idsOf, focusedOf)
  local framed = Tabs.FramedBar(menu, style.left, offsetY + t, offsetY + t + rows * rowHeight)
  menu:addElement(LUI.UITimer.newElementTimer(100, false, function()
    local okIds, ids = pcall(idsOf)
    local okFocus, focused = pcall(focusedOf)
    Tabs.CounterUpdate(counter, okIds and ids or nil, okFocus and focused or nil)
    local total = (okIds and type(ids) == "table") and #ids or 0
    local fits = total > 0 and total <= rows
    if framed.shown ~= fits then
      framed.shown = fits
      framed.bar:setAlpha(fits and 1 or 0)
    end
  end))
end

Tabs.BarStyle = { left = 436, listGap = 8, frameInset = 12, thumbWidth = 5, trackGrey = 0.75, trackAlpha = 0.25, r = 1, g = 0.5, b = 0.15, counterGap = 10, counterHeight = 22, arrowWidth = 14, arrowHeight = 8, arrowGap = 20 }

function Tabs.OffsetIn(element, root)
  local x, y = 0, 0
  local okParent, parent = pcall(element.getParent, element)
  for _ = 1, 8 do
    if not okParent or parent == nil or parent == root then
      return x, y
    end
    local okRect, pl, pt = pcall(parent.getLocalRect, parent)
    if okRect and type(pl) == "number" then
      x = x + pl
      y = y + pt
    end
    okParent, parent = pcall(parent.getParent, parent)
  end
  return x, y
end

function Tabs.TintStockBar(bar)
  local style = Tabs.BarStyle
  local okFirst, child = pcall(bar.getFirstChild, bar)
  while okFirst and child ~= nil do
    pcall(child.setRGB, child, style.r, style.g, style.b)
    okFirst, child = pcall(child.getNextSibling, child)
  end
  local okHead, head = pcall(bar.getFirstChild, bar)
  local track = LUI.UIImage.new()
  track:setLeftRight(true, true, 2, -2)
  track:setTopBottom(true, true, style.frameInset, -style.frameInset)
  Tabs.TrackLook(track)
  if okHead and head ~= nil then
    LUI.UIElement.addElementBefore(track, head)
  else
    bar:addElement(track)
  end
  bar.codxTrack = track
end

function Tabs.TrackLook(track)
  local style = Tabs.BarStyle
  track:setRGB(style.trackGrey, style.trackGrey, style.trackGrey)
  track:setAlpha(style.trackAlpha)
end

function Tabs.FramedBar(parent, left, top, bottom)
  local style = Tabs.BarStyle
  local bar = LUI.UIElement.new()
  bar:setLeftRight(true, false, left + 2, left + 2 + style.thumbWidth)
  bar:setTopBottom(true, false, top + style.frameInset, bottom - style.frameInset)
  bar:setAlpha(0)
  local track = LUI.UIImage.new()
  track:setLeftRight(true, true, 0, 0)
  track:setTopBottom(true, true, 0, 0)
  Tabs.TrackLook(track)
  bar:addElement(track)
  local thumb = LUI.UIImage.new()
  thumb:setLeftRight(true, true, 0, 0)
  thumb:setTopBottom(true, true, 0, 0)
  thumb:setRGB(style.r, style.g, style.b)
  bar:addElement(thumb)
  pcall(Tabs.StockFrame, bar)
  parent:addElement(bar)
  return { bar = bar, thumb = thumb, shown = false }
end

function Tabs.StockFrame(bar)
  try_require("ui.uieditor.widgets.Scrollbars.verticalScrollbar")
  Tabs.WrapStockBar()
  if CoD.verticalScrollbar == nil then
    return false
  end
  local okNew, frame = pcall(CoD.verticalScrollbar.new, nil, 0)
  if not okNew or frame == nil then
    return false
  end
  frame:setLeftRight(true, true, -2, 2)
  frame:setTopBottom(true, true, -12, 12)
  if frame.codxTrack ~= nil then
    frame.codxTrack:setAlpha(0)
  end
  local last = nil
  local okFirst, child = pcall(frame.getFirstChild, frame)
  while okFirst and child ~= nil do
    last = child
    okFirst, child = pcall(child.getNextSibling, child)
  end
  if last ~= nil then
    last:setAlpha(0)
  end
  bar:addElement(frame)
  return true
end

function Tabs.WrapStockBar()
  local class = CoD.verticalScrollbar
  if type(class) ~= "table" or class.codxTinted then
    return
  end
  class.codxTinted = true
  local create = class.new
  class.new = function(...)
    local bar = create(...)
    if bar ~= nil then
      Tabs.stockBar = bar
      pcall(Tabs.TintStockBar, bar)
    end
    return bar
  end
end

function Tabs.ScrollArrow(parent, x, y, up, onClick)
  local style = Tabs.BarStyle
  local holder = LUI.UIElement.new()
  holder:setLeftRight(true, false, x, x + style.arrowWidth)
  holder:setTopBottom(true, false, y, y + style.arrowHeight)
  holder:setUseStencil(true)
  local half = style.arrowWidth / 2
  local side = style.arrowWidth / math.sqrt(2)
  local centerY = up and style.arrowHeight or 0
  local square = LUI.UIImage.new()
  square:setLeftRight(true, false, half - side / 2, half + side / 2)
  square:setTopBottom(true, false, centerY - side / 2, centerY + side / 2)
  square:setRGB(style.r, style.g, style.b)
  square:setZRot(45)
  holder:addElement(square)
  parent:addElement(holder)
  local hit = LUI.UIElement.new()
  hit:setLeftRight(true, false, x - 8, x + style.arrowWidth + 8)
  hit:setTopBottom(true, false, y - 8, y + style.arrowHeight + 8)
  if type(hit.setHandleMouse) == "function" then
    hit:setHandleMouse(true)
    hit:registerEventHandler("leftmouseup", function()
      pcall(onClick)
      return true
    end)
    hit:registerEventHandler("leftmousedown", function()
      return true
    end)
  end
  parent:addElement(hit)
  return holder
end

function Tabs.StepList(list, idsOf, focusedOf, delta)
  local ids = idsOf()
  local focused = focusedOf()
  local total = #(ids or {})
  local index = 1
  for position, id in ipairs(ids or {}) do
    if id == focused then
      index = position
    end
  end
  if total < 2 then
    return
  end
  local target = (index + delta - 1) % total + 1
  local okItem, item = pcall(list.getItemAtPosition, list, target, 1, true)
  if okItem and item ~= nil then
    pcall(list.setActiveItem, list, item)
  end
end

function Tabs.NoStockCounter(build, ...)
  local listClass = LUI.UIList
  local original = listClass ~= nil and listClass.setVerticalCounter or nil
  if type(original) ~= "function" then
    return build(...)
  end
  listClass.setVerticalCounter = function(list, counter, ...)
    if type(counter) == "table" and type(counter.new) == "function" then
      local counterClass = counter
      local hidden = setmetatable({}, { __index = counterClass })
      hidden.new = function(...)
        local widget = counterClass.new(...)
        if widget ~= nil and type(widget.setAlpha) == "function" then
          local setAlpha = widget.setAlpha
          setAlpha(widget, 0)
          widget.setAlpha = function(self)
            return setAlpha(self, 0)
          end
        end
        return widget
      end
      counter = hidden
    end
    return original(list, counter, ...)
  end
  local results = { pcall(build, ...) }
  listClass.setVerticalCounter = original
  if not results[1] then
    error(results[2])
  end
  return unpack(results, 2)
end

function Tabs.Counter(parent, left, right, top, list, idsOf, focusedOf)
  local style = Tabs.BarStyle
  local middle = (left + right) / 2
  local text = LUI.UIText.new()
  text:setLeftRight(true, false, middle - 60, middle + 60)
  text:setTopBottom(true, false, top, top + style.counterHeight)
  text:setTTF("fonts/default.ttf")
  text:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_CENTER)
  text:setRGB(0.85, 0.85, 0.85)
  text:setText("")
  parent:addElement(text)
  local arrowTop = top + (style.counterHeight - style.arrowHeight) / 2
  local down = Tabs.ScrollArrow(parent, middle - 60 - style.arrowGap, arrowTop, false, function()
    Tabs.StepList(list, idsOf, focusedOf, 1)
  end)
  local up = Tabs.ScrollArrow(parent, middle + 60 + style.arrowGap - style.arrowWidth, arrowTop, true, function()
    Tabs.StepList(list, idsOf, focusedOf, -1)
  end)
  down:setAlpha(0)
  up:setAlpha(0)
  return { text = text, up = up, down = down }
end

function Tabs.CounterUpdate(counter, ids, focused)
  local total = type(ids) == "table" and #ids or 0
  if total == 0 then
    counter.text:setText("")
    counter.up:setAlpha(0)
    counter.down:setAlpha(0)
    return
  end
  local index = 1
  if focused ~= nil then
    for position, id in ipairs(ids) do
      if id == focused then
        index = position
      end
    end
  end
  if counter.index ~= index or counter.total ~= total then
    counter.index = index
    counter.total = total
    counter.text:setText(index .. " / " .. total)
  end
  counter.up:setAlpha(total > 1 and 1 or 0.3)
  counter.down:setAlpha(total > 1 and 1 or 0.3)
end
