do
  local function TitleSet()
    local set = {}
    for _, map in ipairs(Tabs.AllCustom()) do
      if type(map) == "table" then
        local title = Tabs.TitleOf(map)
        if type(title) == "string" and title ~= "" then
          set[title] = true
          set[string.upper(title)] = true
        end
      end
    end
    local mods = rawget(_G, "CoDxMods")
    if type(mods) == "table" then
      for _, mod in ipairs(mods) do
        local title = type(mod) == "table" and (mod.title or mod.name) or nil
        if type(title) == "string" and title ~= "" then
          set[string.upper((string.gsub(title, "%^%d", "")))] = true
        end
      end
    end
    return set
  end

  local function Chars(text)
    local list = {}
    local index = 1
    local length = string.len(text)
    while index <= length do
      local lead = string.byte(text, index)
      local size = 1
      if lead >= 240 then
        size = 4
      elseif lead >= 224 then
        size = 3
      elseif lead >= 192 then
        size = 2
      end
      list[#list + 1] = string.sub(text, index, index + size - 1)
      index = index + size
    end
    return list
  end

  local MarkStart = "\21"
  local MarkEnd = "\20"

  local function SplitMarkers(text)
    local prefix = ""
    local suffix = ""
    local body = text
    if string.sub(body, 1, 1) == MarkStart then
      prefix = MarkStart
      body = string.sub(body, 2)
    end
    if string.sub(body, -1) == MarkEnd then
      suffix = MarkEnd
      body = string.sub(body, 1, -2)
    end
    return prefix, body, suffix
  end

  function Tabs.TextWidth(label)
    local ok, width = pcall(label.getTextWidth, label)
    if ok and type(width) == "number" then
      return width
    end
    return 0
  end

  local function InFocus(element)
    if type(element.isInFocus) ~= "function" then
      return true
    end
    local ok, focused = pcall(element.isInFocus, element)
    return not ok or focused == true
  end

  local function NoScale()
  end

  local function Quietly(fn, ...)
    local scale = rawget(_G, "ScaleWidgetToLabel")
    local left = rawget(_G, "ScaleWidgetToLabelLeftJustify")
    rawset(_G, "ScaleWidgetToLabel", NoScale)
    rawset(_G, "ScaleWidgetToLabelLeftJustify", NoScale)
    local ok, err = pcall(fn, ...)
    rawset(_G, "ScaleWidgetToLabel", scale)
    rawset(_G, "ScaleWidgetToLabelLeftJustify", left)
    return ok, err
  end

  local function MarqueeWrite(state, text, keepWidth)
    state.writing = true
    if keepWidth then
      Quietly(state.set, state.label, text)
    else
      pcall(state.set, state.label, text)
    end
    if state.twin ~= nil then
      pcall(state.twinSet, state.twin, text)
    end
    state.writing = false
    state.shown = text
  end

  local function OneLine(label, room)
    if type(label.getTextHeightForWidth) ~= "function" then
      return true
    end
    local okRoom, inRoom = pcall(label.getTextHeightForWidth, label, room)
    local okWide, wide = pcall(label.getTextHeightForWidth, label, 4000)
    if okRoom and okWide and type(inRoom) == "number" and type(wide) == "number" and wide > 0 then
      return inRoom <= wide + 1
    end
    return true
  end

  local function MarqueeFits(state, text)
    state.writing = true
    Quietly(state.set, state.label, text)
    state.writing = false
    return Tabs.TextWidth(state.label) <= state.room and OneLine(state.label, state.room)
  end

  local function Marked(state, body)
    return state.prefix .. body .. state.suffix
  end

  local function MarqueeFit(state, list, first, tail)
    local low = 1
    local high = #list - first + 1
    local best = 1
    while low <= high do
      local middle = math.floor((low + high) / 2)
      if MarqueeFits(state, Marked(state, table.concat(list, "", first, first + middle - 1) .. tail)) then
        best = middle
        low = middle + 1
      else
        high = middle - 1
      end
    end
    return best
  end

  local MarqueeStep

  local function MarqueeSchedule(state, delay)
    local ticker = state.ticker
    if ticker == nil then
      ticker = LUI.UIElement.new()
      ticker:setLeftRight(true, false, 0, 1)
      ticker:setTopBottom(true, false, 0, 1)
      ticker:setAlpha(0)
      state.owner:addElement(ticker)
      ticker:registerEventHandler("transition_complete_codx_marquee", function(element, event)
        if type(event) == "table" and event.interrupted then
          return
        end
        Try("marquee step", MarqueeStep, state)
      end)
      state.ticker = ticker
    end
    ticker:beginAnimation("codx_marquee", delay, false, false, CoD.TweenType.Linear)
    ticker:setAlpha(0)
  end

  local function MarqueeWindow(state)
    local count = MarqueeFit(state, state.loop, state.position, "")
    return Marked(state, table.concat(state.loop, "", state.position, state.position + count - 1))
  end

  MarqueeStep = function(state)
    if state.full == nil then
      return
    end
    if not state.always and not InFocus(state.owner) then
      if state.scrolling then
        state.scrolling = false
        MarqueeWrite(state, state.idle)
      end
      MarqueeSchedule(state, Tabs.Marquee.poll)
      return
    end
    if not state.scrolling then
      state.scrolling = true
      state.position = 1
      MarqueeWrite(state, MarqueeWindow(state))
      MarqueeSchedule(state, Tabs.Marquee.hold)
      return
    end
    state.position = state.position + 1
    if state.position > state.cycle then
      state.position = 1
    end
    MarqueeWrite(state, MarqueeWindow(state), true)
    if state.position == 1 then
      MarqueeSchedule(state, Tabs.Marquee.hold)
    else
      MarqueeSchedule(state, Tabs.Marquee.step)
    end
  end

  local function MarqueeCheck(state, text)
    state.full = nil
    state.scrolling = false
    if type(text) ~= "string" or text == "" then
      return
    end
    local prefix, body, suffix = SplitMarkers(text)
    if not state.always and not TitleSet()[body] then
      return
    end
    state.prefix = prefix
    state.suffix = suffix
    if MarqueeFits(state, text) then
      return
    end
    local chars = Chars(body)
    if string.find(body, "^", 1, true) ~= nil then
      local colored = {}
      local color = ""
      local index = 1
      while index <= #chars do
        local char = chars[index]
        if char == "^" and index < #chars and string.match(chars[index + 1], "^%d$") then
          color = "^" .. chars[index + 1]
          index = index + 2
        else
          colored[#colored + 1] = color .. char
          index = index + 1
        end
      end
      chars = colored
    end
    if #chars < 2 then
      return
    end
    local loop = {}
    for index = 1, #chars do
      loop[#loop + 1] = chars[index]
    end
    for index = 1, Tabs.Marquee.gap do
      loop[#loop + 1] = " "
    end
    for index = 1, #chars do
      loop[#loop + 1] = chars[index]
    end
    state.loop = loop
    state.cycle = #chars + Tabs.Marquee.gap
    state.idle = Marked(state, table.concat(chars, "", 1, MarqueeFit(state, chars, 1, "...")) .. "...")
    state.full = text
    if state.always then
      state.scrolling = true
      state.position = 1
      MarqueeWrite(state, MarqueeWindow(state))
      MarqueeSchedule(state, Tabs.Marquee.hold)
      return
    end
    MarqueeWrite(state, state.idle)
    MarqueeSchedule(state, Tabs.Marquee.poll)
  end

  local function CurrentText(owner, label)
    if type(label.getText) == "function" then
      local ok, text = pcall(label.getText, label)
      if ok and type(text) == "string" and text ~= "" then
        return text
      end
    end
    if type(owner.getModel) ~= "function" then
      return nil
    end
    local ok, model = pcall(owner.getModel, owner)
    if not ok or model == nil then
      return nil
    end
    local okChild, child = pcall(Engine.GetModel, model, "displayText")
    if not okChild or child == nil then
      return nil
    end
    local okValue, value = pcall(Engine.GetModelValue, child)
    if not okValue or type(value) ~= "string" or value == "" then
      return nil
    end
    local okText, text = pcall(Engine.Localize, value)
    if okText and type(text) == "string" and text ~= "" then
      return text
    end
    return value
  end

  function Tabs.AttachMarquee(owner, label, twin, room, always)
    if not IsElement(owner) or not IsElement(label) or label.codxMarquee ~= nil then
      return
    end
    if type(label.setText) ~= "function" or type(label.getTextWidth) ~= "function" then
      return
    end
    local state = { owner = owner, label = label, room = room, always = always == true, set = label.setText,
      prefix = "", suffix = "" }
    if IsElement(twin) and type(twin.setText) == "function" then
      state.twin = twin
      state.twinSet = twin.setText
    end
    label.codxMarquee = state
    label.setText = function(self, text, ...)
      if state.writing then
        return state.set(self, text, ...)
      end
      local result = state.set(self, text, ...)
      if not Try("marquee check", MarqueeCheck, state, text) then
        state.full = nil
      end
      return result
    end
    if state.twin ~= nil then
      twin.setText = function(self, text, ...)
        if not state.writing and state.full ~= nil and text == state.full and state.shown ~= nil then
          return state.twinSet(self, state.shown, ...)
        end
        return state.twinSet(self, text, ...)
      end
    end
    local current = CurrentText(owner, label)
    if current ~= nil then
      Try("marquee check", MarqueeCheck, state, current)
    end
  end

  Tabs.ButtonRoom = 254
  local TileRoom = 708
  local TileLabelLeft = 6
  local TitleBarRoom = 560
  Tabs.CardRoom = 290

  function Tabs.AttachTileTitle(menu)
    local tile = IsElement(menu) and menu.ZMMissionTile or nil
    local label = IsElement(tile) and tile.MapName or nil
    if not IsElement(label) then
      WarnOnce("tile title missing", "the zm map title bar was not found")
      return
    end
    if label.codxMarquee == nil then
      pcall(label.setLeftRight, label, true, false, TileLabelLeft, TileLabelLeft + TileRoom + 8)
      Tabs.AttachMarquee(tile, label, nil, TileRoom, true)
    end
  end

  function Tabs.AttachTitleBar(menu)
    local info = IsElement(menu) and menu.mapInfo or nil
    local title = IsElement(info) and info.TitleBox or nil
    local box = IsElement(title) and title.TitleBox or nil
    local label = IsElement(box) and box.ScorestreaksLabel or nil
    if not IsElement(label) then
      WarnOnce("title bar missing", "the map title bar was not found")
      return
    end
    if label.codxMarquee == nil then
      Tabs.AttachMarquee(title, label, nil, TitleBarRoom, true)
    end
  end
end
