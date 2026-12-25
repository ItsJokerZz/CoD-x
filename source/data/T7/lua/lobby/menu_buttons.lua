state.black_market = { wrapped = nil, building = false }

state.wrap_menu_buttons = function()
  local book = state.black_market
  local menu_class = cod.Menu
  if type(menu_class) ~= "table" then
    return false
  end
  if menu_class.codxSquareWrapped ~= true and type(menu_class.AddButtonCallbackFunction) == "function" then
    local add = menu_class.AddButtonCallbackFunction
    menu_class.codxSquareWrapped = true
    menu_class.AddButtonCallbackFunction = function(self, ...)
      local key = select(3, ...)
      if (book.building and key == enum.LUIButton.LUI_KEY_XBX_PSSQUARE) or (book.lobby and key == enum.LUIButton.LUI_KEY_XBY_PSTRIANGLE) then
        return
      end
      return add(self, ...)
    end
  end
  if menu_class.codxLabelWrapped ~= true and type(menu_class.SetButtonLabel) == "function" then
    local label = menu_class.SetButtonLabel
    menu_class.codxLabelWrapped = true
    menu_class.SetButtonLabel = function(...)
      for index = 1, select("#", ...) do
        if select(index, ...) == "MENU_SOCIAL" and not mod_owns("Lobby", "StartMenu_Main") then
          return
        end
      end
      return label(...)
    end
  end
  return menu_class.codxSquareWrapped == true
end

state.drop_social_glyph = function(menu)
  local footer, right
  pcall(function()
    footer = menu.feFooterContainer
    right = footer.feRightContainer
  end)
  if right == nil then
    return
  end
  state.drop_widget(right, "feFooterButtonPromptWithContainer0")
end

state.wrap_lobby_menu = function()
  local book = state.black_market
  if mod_owns("Lobby") then
    return
  end
  local original = lui.createMenu.Lobby
  if type(original) ~= "function" or book.lobby_wrapped == original or not state.wrap_menu_buttons() then
    return
  end
  local wrapped = function(...)
    book.lobby = true
    local built, menu = pcall(original, ...)
    book.lobby = false
    if not built then
      error(menu, 0)
    end
    if type(menu) == "table" then
      menu.codxSocialDropped = true
    end
    pcall(state.drop_social_glyph, menu)
    return menu
  end
  book.lobby_wrapped = wrapped
  lui.createMenu.Lobby = wrapped
end

state.fix_open_lobby = function()
  if mod_owns("Lobby") then
    return
  end
  local roots = lui.roots
  if type(roots) ~= "table" then
    return
  end
  for _, root in pairs(roots) do
    local child = root:getFirstChild()
    while child ~= nil do
      if child.menuName == "Lobby" and child.codxSocialDropped ~= true then
        child.codxSocialDropped = true
        pcall(state.drop_social_glyph, child)
      end
      child = child:getNextSibling()
    end
  end
end

state.release_flyout = function()
  local root_model = engine.GetGlobalModel()
  local stuck = {}
  for _, name in ipairs({ "GameSettingsFlyoutOpen", "BonusModesFlyoutOpen" }) do
    local model = engine.GetModel(root_model, name)
    if model ~= nil and engine.GetModelValue(model) == true then
      stuck[#stuck + 1] = model
    end
  end
  if #stuck == 0 or type(lui.roots) ~= "table" then
    return
  end
  local lobby = false
  for _, root in pairs(lui.roots) do
    local child = root:getFirstChild()
    while child ~= nil do
      if child.menuName == "Lobby" then
        lobby = true
      elseif type(child.menuName) == "string" and child.menuName ~= "main" then
        return
      end
      child = child:getNextSibling()
    end
  end
  if not lobby then
    return
  end
  for _, model in ipairs(stuck) do
    engine.SetModelValue(model, false)
  end
end

state.drop_widget = function(owner, name)
  if owner == nil then
    return
  end
  local read, child = pcall(function()
    return owner[name]
  end)
  if not read or child == nil then
    return
  end
  local written = pcall(function()
    owner[name] = setmetatable({}, {
      __index = function()
        return function()
          return nil
        end
      end
    })
  end)
  if not written then
    pcall(function()
      child:setAlpha(0)
    end)
    return
  end
  pcall(function()
    child:close()
  end)
end
