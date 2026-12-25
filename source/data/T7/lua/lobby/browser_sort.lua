do
  local pc_sort_cycle = { "NAME", "MAP", "GAMETYPE", "PLAYERS", "PING", "PROTECTED" }
  local pc_sort_columns = { NAME = "name", MAP = "map", GAMETYPE = "mode", PLAYERS = "players", PING = "ping", PROTECTED = "protected" }

  function Lobby.pc_paint_header()
    local menu = state.pc
    local header = menu ~= nil and menu.ServerBrowserHeader or nil
    if header == nil then
      return
    end
    for position, name in ipairs(pc_sort_cycle) do
      local column = header[pc_sort_columns[name]]
      if column ~= nil then
        local active = state.sort_position == position
        local background = column.background
        local arrow = column.arrow
        if background ~= nil then
          if active then
            background:setRGB(1, 0.53, 0)
          else
            background:setRGB(0.2, 0.2, 0.2)
          end
        end
        if arrow ~= nil then
          arrow:setAlpha(active and 1 or 0)
          arrow:setZRot((active and state.sort_descending) and 180 or 0)
        end
      end
    end
  end

  Lobby.pc_after_sort = function(sort_type)
    state.sort_position = nil
    state.sort_descending = false
    local types = Enum.SteamServerSortType
    for position, name in ipairs(pc_sort_cycle) do
      if types["STEAM_SERVER_SORT_TYPE_" .. name .. "_ASCENDING"] == sort_type then
        state.sort_position = position
      elseif types["STEAM_SERVER_SORT_TYPE_" .. name .. "_DESCENDING"] == sort_type then
        state.sort_position = position
        state.sort_descending = true
      end
    end
    Lobby.pc_paint_header()
  end

  local function pc_sort_step(flip)
    local types = Enum.SteamServerSortType
    local position = state.sort_position
    local descending = state.sort_descending == true
    if flip then
      if position == nil then
        return
      end
      descending = not descending
    else
      if position == nil then
        position = 1
      elseif position >= #pc_sort_cycle then
        position = nil
      else
        position = position + 1
      end
      descending = false
    end
    state.sort_position = position
    state.sort_descending = descending
    if position == nil then
      engine.SteamServerBrowser_Sort(-1)
    else
      local name = pc_sort_cycle[position]
      engine.SteamServerBrowser_Sort(types["STEAM_SERVER_SORT_TYPE_" .. name .. (descending and "_DESCENDING" or "_ASCENDING")])
    end
    local painted, paint_err = pcall(Lobby.pc_paint_header)
    if not painted then
      warn_once("header_paint", "browser: drawing the sort arrow failed: " .. tostring(paint_err))
    end
  end

  local pc_sort_last = {}

  local function pc_sort_accept(name)
    local ok, now = pcall(Engine.milliseconds)
    if not ok or type(now) ~= "number" then
      return true
    end
    local last = pc_sort_last[name]
    pc_sort_last[name] = now
    return last == nil or now < last or now - last >= 200
  end

  function Lobby.pc_add_sort_keys(menu, servers, controller)
    local keys = Enum.LUIButton
    local next_key = keys.LUI_KEY_RTRIG
    local order_key = keys.LUI_KEY_LTRIG
    if next_key == nil or order_key == nil then
      warn_once("sort_keys_missing", "browser: this game has no trigger buttons for sorting")
      return
    end
    menu:AddButtonCallbackFunction(
      servers,
      controller,
      next_key,
      "S",
      function(element, owner, pressed_by)
        if pc_sort_accept("next") then
          pc_sort_step(false)
        end
        return true
      end,
      function(element, owner)
        CoD.Menu.SetButtonLabel(owner, next_key, Engine.Localize("CODX_SORT_BY"))
        return true
      end,
      false
    )
    menu:AddButtonCallbackFunction(
      servers,
      controller,
      order_key,
      nil,
      function(element, owner, pressed_by)
        if pc_sort_accept("order") then
          pc_sort_step(true)
        end
        return true
      end,
      function(element, owner)
        CoD.Menu.SetButtonLabel(owner, order_key, Engine.Localize("CODX_SORT_ORDER"))
        return true
      end,
      false
    )
  end

  local function pc_sort_column(position)
    local types = Enum.SteamServerSortType
    local descending = state.sort_position == position and state.sort_descending ~= true
    state.sort_position = position
    state.sort_descending = descending
    engine.SteamServerBrowser_Sort(types["STEAM_SERVER_SORT_TYPE_" .. pc_sort_cycle[position] .. (descending and "_DESCENDING" or "_ASCENDING")])
    pcall(Lobby.pc_paint_header)
  end

  function Lobby.pc_add_header_clicks()
    local menu = state.pc
    local header = menu ~= nil and menu.ServerBrowserHeader or nil
    if header == nil then
      return
    end
    for position, name in ipairs(pc_sort_cycle) do
      local column = header[pc_sort_columns[name]]
      if column ~= nil and not column.codxClick then
        column.codxClick = true
        column:setHandleMouse(true)
        local function click(element, event)
          if pc_sort_accept("click") then
            pc_sort_column(position)
          end
          return true
        end
        column:registerEventHandler("mouse_left_click", click)
        local handlers = column.m_eventHandlers
        if type(handlers) ~= "table" or rawget(handlers, "leftmouseup") == nil then
          column:registerEventHandler("leftmouseup", click)
        end
      end
    end
  end
end
