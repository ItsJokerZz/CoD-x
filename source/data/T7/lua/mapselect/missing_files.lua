do
  local Lack = { left = 288, right = 380, half = 8, every = 500 }

  local function StockLacking(map)
    local lobby = rawget(_G, "CoDxLobbyMaps")
    if type(lobby) ~= "table" or type(lobby.stockLacking) ~= "function" then
      return 0
    end
    local ok, count = pcall(lobby.stockLacking, map)
    if ok and type(count) == "number" then
      return count
    end
    return 0
  end

  local function LackCount(owner)
    local lobby = rawget(_G, "CoDxLobbyMaps")
    if type(lobby) ~= "table" or type(lobby.ask) ~= "function" or type(lobby.hosting) ~= "function" or not lobby.hosting() then
      return 0
    end
    local id = Tabs.ItemMapId(owner)
    if type(id) ~= "string" then
      return 0
    end
    if lobby.ask("stock:" .. id) == 1 then
      return StockLacking(id)
    end
    return math.floor(lobby.ask("lacking:" .. id) + 0.5)
  end

  local function LackUpdate(state)
    local count = LackCount(state.owner)
    if count == state.count then
      return
    end
    state.count = count
    if count > 0 then
      state.text:setText(CoDxText("CODX_MAPS_MISSING_CAPS", tostring(count)))
      state.text:setAlpha(1)
    else
      state.text:setAlpha(0)
    end
  end

  local function LackSchedule(state)
    state.ticker:beginAnimation("codx_lack", Lack.every, false, false, CoD.TweenType.Linear)
    state.ticker:setAlpha(0)
  end

  Tabs.AttachLack = function(owner)
    if not IsElement(owner) or owner.codxLack ~= nil or type(LUI.UIText) ~= "table" then
      return
    end
    local text = LUI.UIText.new()
    text:setLeftRight(true, false, Lack.left, Lack.right)
    text:setTopBottom(false, false, -Lack.half, Lack.half)
    text:setTTF("fonts/RefrigeratorDeluxe-Regular.ttf")
    if Enum ~= nil and Enum.LUIAlignment ~= nil and Enum.LUIAlignment.LUI_ALIGNMENT_LEFT ~= nil then
      text:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
    end
    text:setRGB(1, 0.3, 0.25)
    text:setAlpha(0)
    text:setText("")
    owner:addElement(text)
    local ticker = LUI.UIElement.new()
    ticker:setLeftRight(true, false, 0, 1)
    ticker:setTopBottom(true, false, 0, 1)
    ticker:setAlpha(0)
    owner:addElement(ticker)
    local state = { owner = owner, text = text, ticker = ticker, count = 0 }
    owner.codxLack = state
    ticker:registerEventHandler("transition_complete_codx_lack", function(element, event)
      Try("lack update", LackUpdate, state)
      LackSchedule(state)
    end)
    LackSchedule(state)
    Try("lack update", LackUpdate, state)
  end
end
