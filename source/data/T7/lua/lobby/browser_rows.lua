do
  local pc_max_width = 16
  local pc_bots_width = 43

  function Lobby.pc_add_bot_count(row)
    local anchor = row.ping
    if anchor == nil then
      warn_once("rowbots_host", "browser: the server row has no ping text, the bot count is not shown")
      return
    end
    local bots = LUI.UIText.new()
    local shown_text = nil
    local shown_alpha = nil
    bots:setLeftRight(true, false, 0, pc_bots_width)
    bots:setTopBottom(true, false, 2, 20)
    bots:setTTF("fonts/RefrigeratorDeluxe-Regular.ttf")
    bots:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
    bots:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_TOP)
    bots:setRGB(1, 1, 1)
    bots:linkToElementModel(row, "botCount", true, function(model)
      local count = Engine.GetModelValue(model)
      if count ~= nil then
        local text = count > 0 and "[" .. tostring(count) .. "]" or ""
        if text ~= shown_text then
          shown_text = text
          bots:setText(text)
        end
      end
    end)
    bots:linkToElementModel(row, "zombies", true, function(model)
      local zombies = Engine.GetModelValue(model)
      if zombies ~= nil then
        local alpha = zombies and 0 or 1
        if alpha ~= shown_alpha then
          shown_alpha = alpha
          bots:setAlpha(alpha)
        end
      end
    end)
    LUI.UIElement.addElementBefore(bots, anchor)
    row.botCount = bots
  end

  local pc_icon_width = 28
  local pc_name_left = 90
  local pc_name_right = 330
  local pc_players_left = 582
  local pc_players_right = 650
  local pc_max_left = 626
  local pc_map_extra = 42
  local pc_name_width = pc_name_right + 2 * pc_icon_width - pc_name_left - pc_map_extra
  local pc_name_room = pc_name_width - 10
  local pc_row_map_width = 105 + pc_map_extra
  local pc_header_map_width = 108 + pc_map_extra
  local pc_row_mode_width = 119
  local pc_header_mode_width = 108
  local pc_multiplayer = { name = 0, map = -30, mode = 30, count = 0 }
  local pc_zombies = { name = 39, map = -25, mode = -14, count = 22 }
  local pc_header_text = 18
  local pc_scroll_hold = 10
  local pc_count_width = 20
  local pc_slash_box = 9
  local pc_slash_width = 6
  local pc_short_names = {}
  state.pc_scrolling = {}

  local function pc_columns()
    return state.mode == Lobby.zombies_mode and pc_zombies or pc_multiplayer
  end

  local function pc_collapse(element)
    if element ~= nil then
      element:setLeftRight(true, false, 0, 0)
      element:setAlpha(0)
    end
  end

  local function pc_widen_name(element, extra)
    if element ~= nil then
      element:setLeftRight(true, false, pc_name_left, pc_name_left + pc_name_width + extra)
    end
  end

  local function pc_letters(value)
    local letters = {}
    local color = ""
    local place = 1
    while place <= #value do
      if string.find(value, "^%^%d", place) ~= nil then
        color = string.sub(value, place, place + 1)
        place = place + 2
      else
        local last = place
        while last < #value and string.byte(value, last + 1) >= 128 and string.byte(value, last + 1) < 192 do
          last = last + 1
        end
        letters[#letters + 1] = { char = string.sub(value, place, last), color = color }
        place = last + 1
      end
    end
    return letters
  end

  local function pc_join_letters(letters, first, last, plain)
    local parts = {}
    local color = ""
    for index = first, last do
      local letter = letters[index]
      if not plain and letter.color ~= color then
        color = letter.color
        parts[#parts + 1] = color
      end
      parts[#parts + 1] = letter.char
    end
    return table.concat(parts)
  end

  local function pc_plain_width(entry, value)
    entry.set(entry.text, value)
    local ok, width = pcall(entry.text.getTextWidth, entry.text)
    return ok and type(width) == "number" and width or 0
  end

  local function pc_last_letter(entry, first, tail)
    local letters = entry.letters
    local low = first
    local high = #letters
    while low < high do
      local middle = math.ceil((low + high) / 2)
      if pc_plain_width(entry, pc_join_letters(letters, first, middle, true) .. tail) <= entry.room then
        low = middle
      else
        high = middle - 1
      end
    end
    return low
  end

  local function pc_scroll_window(entry)
    local last = pc_last_letter(entry, entry.first, "")
    entry.ended = last >= #entry.letters
    entry.set(entry.text, pc_join_letters(entry.letters, entry.first, last))
  end

  local function pc_scroll_rest(entry)
    entry.first = 1
    entry.ended = false
    entry.hold = pc_scroll_hold
  end

  local function pc_scroll_measure(entry, value)
    entry.letters = pc_letters(value)
    local key = entry.room .. "|" .. value
    local short = pc_short_names[key]
    if short == nil then
      local width = pc_plain_width(entry, pc_join_letters(entry.letters, 1, #entry.letters, true))
      short = false
      if width > entry.room then
        local last = pc_last_letter(entry, 1, "...")
        while last > 1 and string.find(entry.letters[last].char, "^[%s|%-]$") ~= nil do
          last = last - 1
        end
        short = pc_join_letters(entry.letters, 1, last) .. "..."
      end
      if width > 0 then
        pc_short_names[key] = short
      end
    end
    entry.short = short
  end

  local function pc_scroll_show(entry)
    pc_scroll_rest(entry)
    if not entry.short then
      entry.set(entry.text, entry.value)
    elseif entry.active then
      pc_scroll_window(entry)
    else
      entry.set(entry.text, entry.short)
    end
  end

  function state.pc_scroll_attach(text, room, active)
    if text == nil or type(text.setText) ~= "function" or type(text.getTextWidth) ~= "function" then
      warn_once("scroll_attach", "browser: a long title can not scroll, its text was not found")
      return nil
    end
    local entry = { text = text, set = text.setText, room = room, active = active == true, value = "", letters = {}, short = false }
    pc_scroll_rest(entry)
    text.setText = function(self, value, ...)
      if type(value) ~= "string" then
        return entry.set(self, value, ...)
      end
      if value ~= entry.value then
        entry.value = value
        pc_scroll_measure(entry, value)
        pc_scroll_show(entry)
      end
    end
    if entry.active then
      state.pc_scrolling[entry] = true
    end
    return entry
  end

  function state.pc_scroll_focus(entry, active)
    if entry == nil or entry.active == active then
      return
    end
    entry.active = active
    state.pc_scrolling[entry] = active or nil
    pc_scroll_show(entry)
  end

  function state.pc_scroll_step()
    for entry, _ in pairs(state.pc_scrolling) do
      if entry.short then
        if entry.hold > 0 then
          entry.hold = entry.hold - 1
        elseif entry.ended then
          pc_scroll_rest(entry)
          pc_scroll_window(entry)
        else
          entry.first = entry.first + 1
          pc_scroll_window(entry)
          if entry.ended then
            entry.hold = pc_scroll_hold
          end
        end
      end
    end
  end

  local function pc_inner_text(element)
    return element ~= nil and (element.textBox or element) or nil
  end

  local function pc_close_up_slash(row)
    if row.slash == nil or row.playerCount == nil then
      return
    end
    row.slash:setLeftRight(true, false, 0, pc_slash_width)
    row.playerCount:setLeftRight(true, false, 0, pc_count_width + pc_slash_box - pc_slash_width)
  end

  function Lobby.pc_trim_row(row)
    local columns = pc_columns()
    pc_close_up_slash(row)
    pc_collapse(row.dedicatedFlag)
    pc_collapse(row.rankedFlag)
    pc_collapse(row.hardcoreFlag)
    pc_widen_name(row.name, columns.name)
    if row.map ~= nil then
      row.map:setLeftRight(true, false, 0, pc_row_map_width + columns.map)
    end
    if row.gametype ~= nil then
      row.gametype:setLeftRight(true, false, 0, pc_row_mode_width + columns.mode - columns.count)
    end
    if row.botCount ~= nil then
      row.botCount:setLeftRight(true, false, 0, pc_bots_width + columns.count)
    end
    row.codxScroll = {
      state.pc_scroll_attach(pc_inner_text(row.name), pc_name_room + columns.name),
      state.pc_scroll_attach(pc_inner_text(row.map), pc_row_map_width + columns.map - 14),
    }
    if row.maxPlayers ~= nil then
      row.maxPlayers:setLeftRight(true, false, pc_max_left, pc_max_left + pc_max_width)
    end
  end

  function Lobby.pc_trim_header(header)
    local columns = pc_columns()
    pc_collapse(header.dedicated)
    pc_collapse(header.ranked)
    pc_collapse(header.skull)
    pc_widen_name(header.name, columns.name)
    if header.map ~= nil then
      header.map:setLeftRight(true, false, 0, pc_header_map_width + columns.map)
    end
    if header.mode ~= nil then
      header.mode:setLeftRight(true, false, 0, pc_header_mode_width + columns.mode)
    end
    for _, name in ipairs({ "name", "map", "mode", "players", "ping" }) do
      local column = header[name]
      local box = column ~= nil and (column.name or column.textBox) or nil
      if box ~= nil then
        local top = (28 - pc_header_text) / 2
        box:setTopBottom(true, false, top, top + pc_header_text)
        if box.textBox ~= nil then
          box.textBox:setTopBottom(true, false, 0, pc_header_text)
        end
      end
    end
    if header.players ~= nil then
      header.players:setLeftRight(true, false, pc_players_left, pc_players_right + pc_icon_width)
    end
  end

  function Lobby.pc_wrap_new(class, marker, apply, label)
    if type(class) ~= "table" or type(class.new) ~= "function" or class[marker] == true then
      return
    end
    local original = class.new
    class[marker] = true
    class.new = function(menu, controller)
      local widget = original(menu, controller)
      if widget ~= nil then
        local done, failure = pcall(apply, widget)
        if not done then
          warn_once(marker, "browser: the " .. label .. " could not be changed: " .. tostring(failure))
        end
      end
      return widget
    end
  end

  function state.pc_row_box(row)
    local top_bar = row.FocusBarT
    local bottom_bar = row.FocusBarB
    if top_bar == nil or bottom_bar == nil then
      warn_once("row_box", "browser: the server row has no focus bars, its highlight is unchanged")
      return
    end
    local stripe = LUI.UIImage.new()
    stripe:setLeftRight(true, true, 0, 0)
    stripe:setTopBottom(true, true, 0, 0)
    stripe:setRGB(0, 0, 0)
    stripe:setAlpha(0)
    if row.rowItems ~= nil then
      LUI.UIElement.addElementBefore(stripe, row.rowItems)
    else
      row:addElement(stripe)
    end
    stripe:linkToElementModel(row, "codxOdd", true, function(model)
      stripe:setAlpha(Engine.GetModelValue(model) == true and 0.35 or 0)
    end)
    local edges = {}
    local function edge(left_anchor, right_anchor, left, right, top_anchor, bottom_anchor, top, bottom)
      local line = LUI.UIImage.new()
      line:setLeftRight(left_anchor, right_anchor, left, right)
      line:setTopBottom(top_anchor, bottom_anchor, top, bottom)
      line:setRGB(1, 0.53, 0)
      line:setAlpha(0)
      row:addElement(line)
      edges[#edges + 1] = line
    end
    local items = row.rowItems
    local texts = {}
    if items ~= nil then
      for _, name in ipairs({ "map", "gametype", "playerCount", "maxPlayers", "botCount", "ping" }) do
        local element = items[name]
        if element ~= nil and element.textBox ~= nil then
          element = element.textBox
        end
        if element ~= nil and type(element.setRGB) == "function" then
          texts[#texts + 1] = element
        end
      end
    end
    edge(true, true, 0, 0, true, false, 0, 2)
    edge(true, true, 0, 0, false, true, -2, 0)
    edge(true, false, 0, 2, true, true, 0, 0)
    edge(false, true, -2, 0, true, true, 0, 0)
    for _, bar in ipairs({ top_bar, bottom_bar }) do
      local set_alpha = bar.setAlpha
      set_alpha(bar, 0)
      bar.setAlpha = function(self, alpha, ...)
        if type(alpha) == "number" then
          for _, line in ipairs(edges) do
            line:setAlpha(alpha)
          end
          local focused = alpha > 0
          for _, entry in pairs(items ~= nil and items.codxScroll or {}) do
            state.pc_scroll_focus(entry, focused)
          end
          for _, text in ipairs(texts) do
            if focused then
              text:setRGB(1, 0.53, 0)
            else
              text:setRGB(1, 1, 1)
            end
          end
        end
        return set_alpha(self, 0)
      end
    end
  end
end
