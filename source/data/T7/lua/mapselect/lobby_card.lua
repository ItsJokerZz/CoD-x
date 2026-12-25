do
  function Tabs.LobbyMenu()
    local roots = type(LUI) == "table" and rawget(LUI, "roots") or nil
    if type(roots) ~= "table" then
      return nil
    end
    for _, root in pairs(roots) do
      local okC, child = pcall(function() return root:getFirstChild() end)
      child = okC and child or nil
      while child ~= nil do
        local okI, id = pcall(function() return child.id end)
        local okN, name = pcall(function() return child.menuName end)
        if (okI and id == "Menu.Lobby") or (okN and name == "Lobby") then
          return child
        end
        local okS, nextChild = pcall(function() return child:getNextSibling() end)
        child = okS and nextChild or nil
      end
    end
    return nil
  end

  local function LobbyCard(menu)
    if Tabs.CardOwned() then
      return nil
    end
    local ok, card = pcall(function() return menu.MapVote.MapVoteItemVoteDecided end)
    if ok and IsElement(card) then
      return card
    end
    return nil
  end

  function Tabs.CardOwned()
    return mod_owns("Lobby", "MapVote", "MapVoteItem", "MapVoteItemVoteDecided")
  end

  function Tabs.CurrentMap()
    local dvars = rawget(_G, "Dvar")
    if type(dvars) ~= "table" then
      return nil
    end
    local ok, map = pcall(function() return dvars.ui_mapname:get() end)
    if ok and type(map) == "string" and map ~= "" then
      return map
    end
    return nil
  end

  local function LocationOf(map)
    local custom = Tabs.CustomById(map)
    if custom ~= nil and custom.stock ~= true then
      return CoDxText("CODX_MAPS_CUSTOM_MAP_CAPS")
    end
    if map == "zm_genesis" then
      return CoDxText("CODX_MAPS_LOC_ZM_GENESIS")
    end
    local get = type(CoD) == "table" and rawget(CoD, "GetMapValue") or nil
    if type(get) ~= "function" then
      return nil
    end
    local ok, value = pcall(get, map, "mapLocation", "")
    if not ok or type(value) ~= "string" or value == "" then
      return nil
    end
    local okL, text = pcall(Engine.Localize, value)
    if okL and type(text) == "string" then
      return (string.gsub(text, "[\20\21]", ""))
    end
    return value
  end

  function Tabs.SyncMapLocation()
    local map = Tabs.CurrentMap()
    local text = map ~= nil and LocationOf(map) or nil
    if text == nil or text == "" then
      return
    end
    local dvars = rawget(_G, "Dvar")
    local okD, shown = pcall(function() return dvars.ls_maplocation:get() end)
    if okD and shown ~= text then
      pcall(Engine.SetDvar, "ls_maplocation", text)
    end
    local okG, root = pcall(Engine.GetGlobalModel)
    if not okG or root == nil then
      return
    end
    local okM, model = pcall(Engine.GetModel, root, "MapInfo.location")
    if okM and model ~= nil then
      local okV, current = pcall(Engine.GetModelValue, model)
      if okV and current ~= text then
        pcall(Engine.SetModelValue, model, text)
      end
    end
  end

  local function CardLocation()
    local map = Tabs.CurrentMap()
    if map == nil or string.sub(map, 1, 3) ~= "zm_" then
      return nil
    end
    local text = LocationOf(map)
    if text == nil or text == "" then
      return nil
    end
    return text
  end

  local function HoldCardText(subtitle)
    if subtitle.codxCardSet ~= nil or type(subtitle.setText) ~= "function" then
      return
    end
    local set = subtitle.setText
    subtitle.codxCardSet = set
    subtitle.setText = function(self, value, ...)
      local ok, text = pcall(CardLocation)
      if ok and text ~= nil then
        return set(self, text, ...)
      end
      return set(self, value, ...)
    end
  end

  function Tabs.SyncMapCard(menu)
    local map = Tabs.CurrentMap()
    if map == nil or string.sub(map, 1, 3) ~= "zm_" then
      return
    end
    local text = LocationOf(map)
    local card = LobbyCard(menu)
    if text == nil or text == "" or card == nil then
      return
    end
    local okS, subtitle = pcall(function() return card.GameModeNew.SubTitle end)
    if not okS or not IsElement(subtitle) then
      WarnOnce("card subtitle", "the lobby map card has no subtitle to fill")
      return
    end
    Try("card subtitle hold", HoldCardText, subtitle)
    local okT, shown = pcall(function() return subtitle:getText() end)
    if okT and type(shown) == "string" and string.gsub(shown, "[\20\21]", "") == text then
      return
    end
    pcall(function() subtitle:setText(text) end)
  end

  function Tabs.AttachCardTitle(menu)
    local card = LobbyCard(menu)
    if card == nil then
      return
    end
    local okU, upper = pcall(function() return card.MapNameNew end)
    if not okU or not IsElement(upper) then
      WarnOnce("card title", "the lobby map card has no title widget")
      return
    end
    local okL, label = pcall(function() return upper.btnDisplayTextStroke end)
    if not okL or not IsElement(label) then
      WarnOnce("card label", "the lobby map card has no title label")
      return
    end
    if label.codxMarquee == nil then
      Tabs.AttachMarquee(upper, label, nil, Tabs.CardRoom, true)
    end
  end

  Tabs.CardTag = function(menu)
    local card = LobbyCard(menu)
    local okI, image = pcall(function() return card.MapImage end)
    if card == nil or not okI or not IsElement(image) then
      WarnOnce("card tag image", "the lobby map card has no picture for the PS4 ported or PC version tag")
      return
    end
    local map = Tabs.CustomById(Tabs.CurrentMap()) or Tabs.OfficialDlc(Tabs.CurrentMap())
    local badges = card.codxBadges
    if badges ~= nil and badges.image ~= image then
      pcall(badges.holder.close, badges.holder)
      badges = nil
      card.codxBadges = nil
    end
    if map == nil then
      if badges ~= nil then
        badges.holder:setAlpha(0)
      end
      return
    end
    if badges == nil then
      badges = Tabs.MakeBadges(image, menu, 0)
      if badges == nil then
        WarnOnce("card tag make", "the lobby map card tag could not be built")
        return
      end
      card.codxBadges = badges
      badges.warn:setText("")
    end
    local corner = (CoD.isMultiplayer == true and string.sub(map.id or "", 1, 3) == "mp_") and "left" or nil
    if badges.corner ~= corner or badges.shift ~= 0 then
      badges.corner = corner
      badges.shift = 0
      badges.text = nil
    end
    Tabs.SetBadges(badges, map.ported, nil, map.official == true)
  end

  Tabs.CardPicture = function(menu)
    local okNow, now = pcall(Engine.milliseconds)
    if not okNow or type(now) ~= "number" or now < (Tabs.cardPictureAt or 0) then
      return
    end
    Tabs.cardPictureAt = now + 2000
    local card = LobbyCard(menu)
    local okI, image = pcall(function() return card.MapImage end)
    local id = Tabs.CurrentMap()
    local info = type(CoD.mapsTable) == "table" and type(id) == "string" and CoD.mapsTable[id] or nil
    if card == nil or not okI or not IsElement(image) or not Tabs.IsCustom(info) or type(info.previewImage) ~= "string" or info.previewImage == "" then
      return
    end
    image:setImage(RegisterImage(info.previewImage))
  end
end
