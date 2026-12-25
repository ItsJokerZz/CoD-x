do
  local pc_title_room = 280
  local pc_map_room = 250
  local pc_title_height = 25
  local pc_title_width = 376
  local pc_line_height = 20

  function Lobby.pc_title_marquee(details)
    local tabs = rawget(_G, "CoDxMapTabs")
    local attach = type(tabs) == "table" and tabs.AttachMarquee or nil
    if type(attach) ~= "function" then
      warn_once("title_marquee", "browser: the details map title can not scroll (marquee " .. type(attach) .. ")")
      return
    end
    local found = {}
    local function field(element, name)
      local ok, value = pcall(function() return element[name] end)
      return ok and value or nil
    end
    local function walk(element, depth)
      if element == nil or depth > 4 or #found >= 4 then
        return
      end
      local stroke = field(element, "btnDisplayTextStroke")
      local fill = field(element, "btnDisplayText")
      if stroke ~= nil or fill ~= nil then
        found[#found + 1] = { owner = element, label = stroke or fill, twin = stroke ~= nil and fill or nil }
        return
      end
      local ok, child = pcall(function() return element:getFirstChild() end)
      while ok and child ~= nil do
        walk(child, depth + 1)
        ok, child = pcall(function() return child:getNextSibling() end)
      end
    end
    walk(details, 0)
    for _, entry in ipairs(found) do
      attach(entry.owner, entry.label, entry.twin, pc_title_room, true)
    end
  end

  function state.pc_details_flow(details)
    local text = details.description
    local label = details.modLabel
    local mod = details.mod
    if text == nil or label == nil or mod == nil or type(text.getTextHeightForWidth) ~= "function" then
      warn_once("details_flow", "browser: the details panel has no description or mods row to move")
      return
    end
    for _, name in ipairs({ "description", "descriptionLabel", "mod", "modLabel" }) do
      local line = details[name]
      if line ~= nil then
        local _, line_top = line:getLocalRect()
        line:setTopBottom(true, false, line_top + 4, line_top + 4 + pc_line_height)
      end
    end
    local tl, tt, tr = text:getLocalRect()
    local _, lt, _, lb = label:getLocalRect()
    local _, mt, _, mb = mod:getLocalRect()
    local gap = lt - (tt + (lb - lt))
    local set = text.setText
    text.setText = function(self, value, ...)
      local result = set(self, value, ...)
      local ok, height = pcall(text.getTextHeightForWidth, text, tr - tl)
      if ok and type(height) == "number" then
        local top = math.max(lt, tt + height + gap)
        label:setTopBottom(true, false, top, top + (lb - lt))
        mod:setTopBottom(true, false, top + (mt - lt), top + (mt - lt) + (mb - mt))
      end
      return result
    end
  end

  local pc_dropped_buttons = { "joinButton", "refreshButton", "favoriteButton" }

  function Lobby.pc_drop_buttons(details)
    for _, name in ipairs(pc_dropped_buttons) do
      local button = details[name]
      if button ~= nil then
        local set_alpha = button.setAlpha
        set_alpha(button, 0)
        button.setAlpha = function(self)
          return set_alpha(self, 0)
        end
        pcall(button.makeNotFocusable, button)
        pcall(button.setHandleMouse, button, false)
      end
    end
  end

  function state.pc_details_band(details)
    local image = details.mapImage
    if image == nil then
      warn_once("details_band", "browser: the details panel has no map picture, its label band is unchanged")
      return
    end
    local keep = {}
    for _, name in ipairs({ "mapImage", "description", "descriptionLabel", "mod", "modLabel", "name", "playersList", "joinButton", "refreshButton", "favoriteButton" }) do
      if details[name] ~= nil then
        keep[details[name]] = true
      end
    end
    local ok, child = pcall(function() return details:getFirstChild() end)
    while ok and child ~= nil do
      if not keep[child] then
        local set_alpha = child.setAlpha
        set_alpha(child, 0)
        child.setAlpha = function(self)
          return set_alpha(self, 0)
        end
      end
      ok, child = pcall(function() return child:getNextSibling() end)
    end
    local band = LUI.UIImage.new()
    band:setLeftRight(true, true, 0, 0)
    band:setTopBottom(false, true, -54, 0)
    band:setRGB(0, 0, 0)
    band:setAlpha(0.6)
    image:addElement(band)
    local function text(top, height, align, from, to)
      local element = LUI.UIText.new()
      element:setLeftRight(true, true, from, to)
      element:setTopBottom(false, true, top, top + height)
      element:setTTF("fonts/RefrigeratorDeluxe-Regular.ttf")
      element:setAlignment(align)
      element:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_TOP)
      image:addElement(element)
      return element
    end
    local map = text(-51, 24, Enum.LUIAlignment.LUI_ALIGNMENT_LEFT, 10, -10)
    local mode = text(-24, 18, Enum.LUIAlignment.LUI_ALIGNMENT_LEFT, 10, -170)
    local address = text(-24, 18, Enum.LUIAlignment.LUI_ALIGNMENT_RIGHT, 170, -10)
    mode:setRGB(1, 0.53, 0)
    local tag = text(-46, 18, Enum.LUIAlignment.LUI_ALIGNMENT_RIGHT, 170, -10)
    tag:setRGB(1, 0.53, 0)
    tag:setText(Engine.Localize("CODX_FAVORITE_CAPS"))
    tag:setAlpha(0)
    state.pc_fav_tag = tag
    local function localized(fn, key)
      local helper = rawget(_G, fn)
      local done, value = pcall(function()
        local result = type(helper) == "function" and helper(key) or key
        return Engine.Localize(result)
      end)
      if done and type(value) == "string" and value ~= "" then
        return value
      end
      return tostring(key or "")
    end
    map:linkToElementModel(details, "mapName", true, function(model)
      local value = Engine.GetModelValue(model)
      if value ~= nil then
        map:setText(localized("MapNameToLocalizedMapName", value))
      end
    end)
    mode:linkToElementModel(details, "gameType", true, function(model)
      local value = Engine.GetModelValue(model)
      if value ~= nil then
        mode:setText(localized("GetGameTypeDisplayString", value))
      end
    end)
    address:linkToElementModel(details, "connectAddr", true, function(model)
      local value = Engine.GetModelValue(model)
      if value ~= nil then
        address:setText(tostring(value))
      end
    end)
    map:setLeftRight(true, false, 10, 10 + pc_map_room)
    mode:setLeftRight(true, false, 10, 210)
    local tabs = rawget(_G, "CoDxMapTabs")
    local attach = type(tabs) == "table" and tabs.AttachMarquee or nil
    if type(attach) == "function" then
      attach(image, map, nil, pc_map_room, true)
      attach(image, mode, nil, 200, true)
    else
      warn_once("band_marquee", "browser: the details titles can not scroll (marquee " .. type(attach) .. ")")
    end
    if details.name ~= nil then
      details.name:setTopBottom(true, false, 0, pc_title_height)
      state.pc_scroll_attach(details.name, pc_title_width, true)
    end
    local set_alpha = image.setAlpha
    local set_image = image.setImage
    local wanted = 1
    local ready = false
    local function show()
      set_alpha(image, ready and wanted or 0)
      for _, name in ipairs({ "descriptionLabel", "modLabel" }) do
        if details[name] ~= nil and not ready then
          details[name]:setAlpha(0)
        end
      end
    end
    image.setAlpha = function(self, alpha)
      wanted = alpha
      show()
    end
    image.setImage = function(self, ...)
      local result = set_image(self, ...)
      if not ready then
        ready = true
        show()
        for _, name in ipairs({ "descriptionLabel", "modLabel" }) do
          if details[name] ~= nil then
            details[name]:setAlpha(1)
          end
        end
      end
      return result
    end
    show()
    details.codxBand = band
  end
end
