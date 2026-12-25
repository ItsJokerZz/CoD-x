do
  local Description = { left = 469.38, right = 1169.34, top = 503.23, bottom = 675, line = 22, speed = 24, hold = 3000,
    stickSpeed = 260, deadzone = 0.25, resume = 3000, mpVisible = 174, mpMatch = 24, barGap = 8, barWidth = 5, thumbMin = 18,
    mpImageRight = 604 }
  Description.width = Description.right - Description.left

  local function Now()
    local ok, value = pcall(Engine.milliseconds)
    if ok and type(value) == "number" then
      return value
    end
    return 0
  end

  local function DescriptionAt(state)
    if state.animTo == nil or state.animDuration == nil or state.animDuration <= 0 then
      return state.offset or 0
    end
    local done = math.min(1, math.max(0, (Now() - state.animStart) / state.animDuration))
    return state.animFrom + (state.animTo - state.animFrom) * done
  end

  local function Place(state, top, bottom)
    state.own = true
    state.text:setTopBottom(true, false, top, bottom)
    state.own = false
  end

  local function MoveThumb(state, offset, duration)
    local thumb = state.thumb
    if thumb == nil then
      return
    end
    local travel = state.thumbTravel or 0
    local y = 0
    if state.distance > 1 and travel > 0 then
      y = travel * math.max(0, math.min(1, offset / state.distance))
    end
    thumb:beginAnimation("codx_bar", math.max(1, math.floor(duration or 1)), false, false, CoD.TweenType.Linear)
    thumb:setTopBottom(true, false, y, y + (state.thumbHeight or Description.thumbMin))
  end

  local function SizeThumb(state)
    if state.bar == nil then
      return
    end
    local visible = state.box.bottom - state.box.top
    local total = visible + state.distance
    local track = visible - 2 * (state.barInset or 0)
    state.thumbHeight = math.max(Description.thumbMin, math.floor(track * visible / math.max(total, 1)))
    state.thumbTravel = math.max(0, track - state.thumbHeight)
    state.bar:setAlpha(state.distance > 1 and 1 or 0)
    MoveThumb(state, 0, 1)
  end

  local function DescriptionAnimate(state, duration, offset)
    state.animation = state.generation
    state.animFrom = DescriptionAt(state)
    state.animTo = offset
    state.animStart = Now()
    state.animDuration = math.max(1, math.floor(duration))
    state.offset = offset
    state.text:beginAnimation("codx_scroll", state.animDuration, false, false, CoD.TweenType.Linear)
    Place(state, -offset, state.box.line - offset)
    MoveThumb(state, offset, state.animDuration)
  end

  local function DescriptionMove(state, offset)
    state.offset = offset
    state.animTo = nil
    state.text:beginAnimation("codx_manual", 1, false, false, CoD.TweenType.Linear)
    Place(state, -offset, state.box.line - offset)
    MoveThumb(state, offset, 1)
  end

  local function StickY(state)
    if state.stick == nil then
      local controller = Engine.GetPrimaryController()
      local stick = Engine.GetModel(Engine.GetModelForController(controller), "RightStick")
      state.stick = stick and Engine.GetModel(stick, "Y") or false
    end
    if not state.stick then
      return 0
    end
    local value = Engine.GetModelValue(state.stick)
    return type(value) == "number" and value or 0
  end

  local function DescriptionStick(state, event)
    if state.distance <= 1 then
      return
    end
    local y = StickY(state)
    local now = Now()
    if math.abs(y) > Description.deadzone then
      if not state.manual then
        state.manual = true
        state.offset = DescriptionAt(state)
        state.generation = state.generation + 1
      end
      local elapsed = type(event) == "table" and tonumber(event.timeElapsed) or 16
      local offset = state.offset - y * Description.stickSpeed * math.min(elapsed, 100) / 1000
      DescriptionMove(state, math.max(0, math.min(state.distance, offset)))
      state.touched = now
      return
    end
    if state.manual and not state.dragging and now - (state.touched or 0) >= Description.resume then
      state.manual = false
      state.generation = state.generation + 1
      if state.offset >= state.distance - 1 then
        state.phase = "bottom"
        DescriptionAnimate(state, Description.hold, state.distance)
      else
        state.phase = "down"
        DescriptionAnimate(state, (state.distance - state.offset) / Description.speed * 1000, state.distance)
      end
    end
  end

  local function DescriptionReset(state)
    state.generation = state.generation + 1
    local text = state.text
    if type(text.completeAnimation) == "function" then
      pcall(text.completeAnimation, text)
    end
    state.offset = 0
    state.animTo = nil
    state.manual = false
    Place(state, 0, state.box.line)
    local ok, height = pcall(text.getTextHeightForWidth, text, state.box.width)
    local visible = state.box.bottom - state.box.top
    state.distance = 0
    if ok and type(height) == "number" then
      state.distance = math.max(0, height - visible + 6)
    end
    SizeThumb(state)
    state.phase = "top"
    if state.distance > 1 then
      DescriptionAnimate(state, Description.hold, 0)
    end
  end

  local function DescriptionStep(state)
    if state.animation ~= state.generation or state.distance <= 1 then
      return
    end
    if state.phase == "top" then
      state.phase = "down"
      DescriptionAnimate(state, state.distance / Description.speed * 1000, state.distance)
    elseif state.phase == "down" then
      state.phase = "bottom"
      DescriptionAnimate(state, Description.hold, state.distance)
    else
      state.phase = "top"
      Place(state, 0, state.box.line)
      MoveThumb(state, 0, 1)
      state.offset = 0
      state.animTo = nil
      DescriptionAnimate(state, Description.hold, 0)
    end
  end

  local function TuneDescription(menu)
    local brief = menu.MissionBriefText
    if not IsElement(brief) or brief.autoScrollStartDelay == nil then
      return false
    end
    brief.autoScrollStartDelay = 2500
    brief.autoScrollEndDelay = 2500
    brief.allowAutoScrolling = true
    brief.allowRightStickScrolling = true
    return true
  end

  local function BarDrag(state, bar, event, start)
    if type(event) ~= "table" or type(event.y) ~= "number" or state.distance <= 1 then
      return false
    end
    if not start and not state.dragging then
      return false
    end
    local ok, _, top, _, bottom = pcall(bar.getRect, bar)
    if not ok or type(top) ~= "number" or type(bottom) ~= "number" or bottom <= top then
      return false
    end
    state.dragging = true
    if not state.manual then
      state.manual = true
      state.generation = state.generation + 1
    end
    local share = math.max(0, math.min(1, (event.y - top) / (bottom - top)))
    DescriptionMove(state, share * state.distance)
    state.touched = Now()
    return true
  end

  local function AddScrollBar(state, parent, box)
    local fromRight = box.fromRight == true
    local fromBottom = box.fromBottom == true
    local bar = LUI.UIElement.new()
    local barLeft = box.barLeft or (box.right + Description.barGap)
    bar:setLeftRight(not fromRight, fromRight, barLeft, barLeft + Description.barWidth)
    bar:setTopBottom(not fromBottom, fromBottom, box.top, box.bottom)
    bar:setAlpha(0)
    local track = LUI.UIImage.new()
    track:setLeftRight(true, true, 0, 0)
    track:setTopBottom(true, true, 0, 0)
    track:setRGB(1, 1, 1)
    track:setAlpha(0.2)
    bar:addElement(track)
    local thumb = LUI.UIImage.new()
    thumb:setLeftRight(true, true, 0, 0)
    thumb:setTopBottom(true, false, 0, Description.thumbMin)
    thumb:setRGB(1, 0.5, 0.15)
    bar:addElement(thumb)
    if type(Tabs.StockFrame) == "function" then
      local okFrame, framed = pcall(Tabs.StockFrame, bar)
      if okFrame and framed then
        Tabs.TrackLook(track)
        state.barInset = Tabs.BarStyle.frameInset
        bar:setTopBottom(not fromBottom, fromBottom, box.top + state.barInset, box.bottom - state.barInset)
      end
    end
    parent:addElement(bar)
    state.bar = bar
    state.thumb = thumb
    if type(bar.setHandleMouse) == "function" then
      bar:setHandleMouse(true)
      bar:registerEventHandler("leftmousedown", function(element, event)
        return BarDrag(state, element, event, true)
      end)
      bar:registerEventHandler("mousedrag", function(element, event)
        return BarDrag(state, element, event, false)
      end)
      bar:registerEventHandler("leftmouseup", function(element, event)
        state.dragging = false
        state.touched = Now()
        return true
      end)
    end
  end

  local function ScrollDescriptionIn(menu, parent, text, box)
    if text.codxScroll ~= nil then
      return
    end
    if type(text.getTextHeightForWidth) ~= "function" or type(parent.removeElement) ~= "function" or type(text.setText) ~= "function" then
      WarnOnce("description scroll", "the map description cannot scroll")
      return
    end
    local holder = LUI.UIElement.new()
    holder:setLeftRight(box.fromRight ~= true, box.fromRight == true, box.left, box.right)
    holder:setTopBottom(box.fromBottom ~= true, box.fromBottom == true, box.top, box.bottom)
    holder:setUseStencil(true)
    parent:removeElement(text)
    holder:addElement(text)
    parent:addElement(holder)
    text:setLeftRight(true, false, 0, box.width)
    text:setTopBottom(true, false, 0, box.line)
    menu.CodxDescriptionBox = holder
    local state = { text = text, box = box, generation = 0, animation = -1, distance = 0, offset = 0, phase = "top", own = false }
    text.codxScroll = state
    local ownTopBottom = text.setTopBottom
    local ownLeftRight = text.setLeftRight
    text.setTopBottom = function(self, ...)
      if state.own then
        return ownTopBottom(self, ...)
      end
    end
    text.setLeftRight = function(self, ...)
      if state.own then
        return ownLeftRight(self, ...)
      end
    end
    Try("description bar", AddScrollBar, state, parent, box)
    local set = text.setText
    text.setText = function(self, value, ...)
      if value ~= nil and value == state.lastText then
        return
      end
      state.lastText = value
      local result = set(self, value, ...)
      Try("description reset", DescriptionReset, state)
      return result
    end
    text:registerEventHandler("transition_complete_codx_scroll", function(element, event)
      if type(event) == "table" and event.interrupted then
        return
      end
      Try("description step", DescriptionStep, state)
    end)
    if LUI.UITimer ~= nil and type(LUI.UITimer.newElementTimer) == "function" then
      holder:addElement(LUI.UITimer.newElementTimer(16, false, function(event)
        Try("description stick", DescriptionStick, state, event)
      end))
    end
    Try("description reset", DescriptionReset, state)
  end

  function Tabs.ScrollDescription(menu)
    local text = menu.MissionBriefText
    if not IsElement(text) then
      return
    end
    if text.codxScroll ~= nil or TuneDescription(menu) then
      return
    end
    local box = Description
    local preview = menu.MapPreview
    if IsElement(preview) then
      local ok, left, _, right = pcall(preview.getLocalRect, preview)
      if ok and type(left) == "number" and type(right) == "number" and left >= 0 and right > left + 200 then
        box = {}
        for key, value in pairs(Description) do
          box[key] = value
        end
        box.left = left
        box.right = right - Description.barWidth - Description.barGap
        box.width = box.right - box.left
        box.barLeft = right - Description.barWidth
      end
    end
    ScrollDescriptionIn(menu, menu, text, box)
  end

  local function FindDescription(parent, wanted, depth)
    if depth > 12 or not IsElement(parent) or type(parent.getFirstChild) ~= "function" then
      return nil, nil
    end
    local child = parent:getFirstChild()
    while child ~= nil do
      if type(child.getText) == "function" and type(child.getTextHeightForWidth) == "function" then
        local ok, shown = pcall(child.getText, child)
        if ok and type(shown) == "string" and string.sub(shown, 1, #wanted) == wanted then
          return child, parent
        end
      end
      local found, owner = FindDescription(child, wanted, depth + 1)
      if found ~= nil then
        return found, owner
      end
      child = child:getNextSibling()
    end
    return nil, nil
  end

  local function MapDescriptionText(menu)
    local info = menu.mapInfo
    if not IsElement(info) then
      return nil, nil
    end
    local text = info.Description
    if not IsElement(text) then
      return nil, nil
    end
    local inner = text.textBox
    if IsElement(inner) then
      return inner, text
    end
    return text, info
  end

  function Tabs.ScrollMapDescription(menu, watch)
    if not IsElement(menu) or menu.CodxDescriptionBox ~= nil or watch.kind ~= "mp" then
      return
    end
    local text, parent = MapDescriptionText(menu)
    if text == nil then
      local map = Tabs.FocusedCustom(nil, menu, watch.kind, watch.controller)
      if map == nil or type(map.desc) ~= "string" or #map.desc < 8 then
        return
      end
      text, parent = FindDescription(menu, string.sub(map.desc, 1, Description.mpMatch), 0)
    end
    if text == nil or type(text.getLocalRect) ~= "function" then
      return
    end
    local left, top, right, bottom = text:getLocalRect()
    if type(left) ~= "number" or type(top) ~= "number" or type(right) ~= "number" or type(bottom) ~= "number" or right <= left then
      return
    end
    local line = bottom - top
    if line < 8 then
      line = Description.line
    end
    local edge = Description.mpImageRight
    local image = menu.mapInfo ~= nil and menu.mapInfo.image or nil
    if IsElement(image) and type(image.getLocalRect) == "function" then
      local okI, imageLeft, _, imageRight = pcall(image.getLocalRect, image)
      if okI and type(imageLeft) == "number" and type(imageRight) == "number" and imageLeft >= 0 and imageRight > left + 200 then
        edge = imageRight
      end
    end
    local fromRight = left < 0 and right <= 0
    if not fromRight and edge > right then
      right = edge - Description.barWidth - Description.barGap
    end
    local box = { left = left, right = right, top = top, bottom = top + Description.mpVisible, line = line, width = right - left,
      fromBottom = top < 0 and bottom <= 0, fromRight = fromRight }
    if not fromRight then
      box.barLeft = edge - Description.barWidth
    end
    ScrollDescriptionIn(menu, parent, text, box)
  end
end
