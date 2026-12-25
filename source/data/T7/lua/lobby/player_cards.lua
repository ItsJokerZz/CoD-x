do
  local Players = Lobby.players
  local Tag = { row = 62, half = 8, pad = 6, every = 500 }
  local red = { 1, 0.3, 0.25 }
  local orange = { 1, 0.6, 0.1 }

  local function child_value(model, name)
    local child = engine.GetModel(model, name)
    return child ~= nil and engine.GetModelValue(child) or nil
  end

  local function row_value(widget)
    if type(widget.getModel) ~= "function" or not Players.in_lan() then
      return nil
    end
    local model = widget:getModel()
    if model == nil then
      return nil
    end
    local name = Players.plain(child_value(model, "gamertag")) or Players.plain(child_value(model, "clanTagAndGamertag"))
    local map = Players.map()
    if name == nil or map == "" then
      return nil
    end
    local owned = child_value(model, "dlcBits")
    if type(owned) ~= "number" or owned == 0 then
      owned = nil
    end
    return Players.card(name, map, owned)
  end

  local function row_text(value)
    if value == 1 then
      return CoDxText("CODX_LOBBY_MISSING_MAP_CAPS"), red
    elseif value == 2 then
      return CoDxText("CODX_LOBBY_MISSING_DLC_CAPS"), red
    elseif type(value) == "number" and value >= 100 then
      return CoDxText("CODX_LOBBY_DOWNLOADING_CAPS", math.floor(value - 99.5)), orange
    end
    return nil
  end

  local function fit(card)
    local width = 0
    if type(card.tag.getTextWidth) == "function" then
      local ok, measured = pcall(card.tag.getTextWidth, card.tag)
      width = ok and type(measured) == "number" and measured or 0
    end
    if width <= 0 then
      width = string.len(card.text) * 8
    end
    width = math.floor(width + 0.5)
    if width == card.width then
      return
    end
    card.width = width
    card.back:setLeftRight(true, false, -Tag.row - width - 2 * Tag.pad, -Tag.row)
    card.tag:setLeftRight(true, false, -Tag.row - width - Tag.pad, -Tag.row - Tag.pad + 2)
  end

  local function show(widget, card)
    local text, color = row_text(row_value(widget))
    if text ~= nil then
      if text ~= card.text then
        card.text = text
        card.tag:setText(text)
        card.tag:setRGB(color[1], color[2], color[3])
      end
      fit(card)
    end
    if (text ~= nil) ~= card.shown then
      card.shown = text ~= nil
      card.tag:setAlpha(card.shown and 1 or 0)
      card.back:setAlpha(card.shown and 0.8 or 0)
    end
  end

  local function attach(widget)
    if widget == nil or widget.codxCard ~= nil or widget.gamertag == nil then
      return
    end
    local card = { shown = false, width = -1, text = "" }
    widget.codxCard = card
    card.back = lui.UIImage.new()
    card.back:setLeftRight(true, false, -Tag.row - 100, -Tag.row)
    card.back:setTopBottom(false, false, -Tag.half - 3, Tag.half + 3)
    card.back:setRGB(0.05, 0.05, 0.05)
    card.back:setAlpha(0)
    widget:addElement(card.back)
    card.tag = lui.UIText.new()
    card.tag:setLeftRight(true, false, -Tag.row - 94, -Tag.row - 4)
    card.tag:setTopBottom(false, false, -Tag.half, Tag.half)
    card.tag:setTTF(Lobby.font)
    if enum ~= nil and enum.LUIAlignment ~= nil then
      card.tag:setAlignment(enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
    end
    card.tag:setAlpha(0)
    card.tag:setText("")
    widget:addElement(card.tag)

    local ticker = lui.UIElement.new()
    ticker:setLeftRight(true, false, 0, 1)
    ticker:setTopBottom(true, false, 0, 1)
    ticker:setAlpha(0)
    widget:addElement(ticker)
    local function schedule()
      ticker:beginAnimation("codx_card", Tag.every, false, false, cod.TweenType.Linear)
      ticker:setAlpha(0)
    end
    ticker:registerEventHandler("transition_complete_codx_card", function()
      local ok, problem = pcall(show, widget, card)
      if not ok then
        warn_once("card " .. tostring(problem), "lobby: a player's map card failed: " .. tostring(problem))
      end
      schedule()
    end)
    schedule()
  end

  local function try_attach(widget)
    local ok, problem = pcall(attach, widget)
    if not ok then
      warn_once("card attach " .. tostring(problem), "lobby: a player's map card could not be added: " .. tostring(problem))
    end
  end

  function Players.wrap_names()
    local class = rawget(cod, "LobbyMemberGamertag")
    if type(class) == "table" and type(class.new) == "function" and rawget(class, "codxCards") == nil and not mod_owns("LobbyMemberGamertag") then
      local make = class.new
      rawset(class, "codxCards", true)
      class.new = function(...)
        local widget = make(...)
        try_attach(widget)
        return widget
      end
    end
    local original = rawget(_G, "ShowClientInRedForMissingDLC")
    if type(original) == "function" and original ~= Players.red_check then
      Players.red_check = function(element, controller)
        try_attach(element)
        if Players.in_lan() then
          return false
        end
        return original(element, controller)
      end
      rawset(_G, "ShowClientInRedForMissingDLC", Players.red_check)
    end
  end
end
