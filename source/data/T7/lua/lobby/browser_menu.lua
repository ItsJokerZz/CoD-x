do
  local function pc_patch_rows()
    Lobby.pc_wrap_new(CoD.ServerBrowserRowInternal, "codxBots", Lobby.pc_add_bot_count, "bot count of a server row")
    Lobby.pc_wrap_new(CoD.ServerBrowserRowInternal, "codxTrim", Lobby.pc_trim_row, "icon columns of a server row")
    Lobby.pc_wrap_new(CoD.ServerBrowserHeader, "codxHeader", Lobby.pc_trim_header, "icon columns of the header")
    Lobby.pc_wrap_new(CoD.ServerBrowserRow, "codxBox", state.pc_row_box, "highlight box and stripes of a server row")
    if CoD.ServerBrowserDetails == nil then
      try_require("ui.uieditor.widgets.PC.ServerBrowser.ServerBrowserDetails")
    end
    if CoD.ServerBrowserDetails == nil then
      warn_once("title_marquee_class", "browser: the details panel class is not loaded, its map title can not scroll")
    end
    Lobby.pc_wrap_new(CoD.ServerBrowserDetails, "codxTitle", Lobby.pc_title_marquee, "map title of the details panel")
    Lobby.pc_wrap_new(CoD.ServerBrowserDetails, "codxFlow", state.pc_details_flow, "description and mods rows of the details panel")
    Lobby.pc_wrap_new(CoD.ServerBrowserDetails, "codxDrop", Lobby.pc_drop_buttons, "join, refresh and favorite buttons of the details panel")
    Lobby.pc_wrap_new(CoD.ServerBrowserDetails, "codxBand", state.pc_details_band, "map label band of the details panel")
  end

  local pc_step_ms = 130

  local function pc_after_create(menu, controller)
    state.pc = menu
    state.controller = controller
    state.tab = 1
    pcall(Lobby.pc_paint_header)
    if LUI.UITimer ~= nil and type(LUI.UITimer.newElementTimer) == "function" then
      menu:addElement(LUI.UITimer.newElementTimer(pc_step_ms, false, function()
        if state.pc == menu then
          pcall(state.pc_scroll_step)
          Lobby.pc_step()
          pcall(Lobby.pc_fill)
        end
      end))
    end
    local counted, count_err = pcall(state.pc_counter_make, menu)
    if not counted then
      warn_once("counter_failed", "browser: the server counter could not be added: " .. tostring(count_err))
    end
    local clicks, click_err = pcall(Lobby.pc_add_header_clicks)
    if not clicks then
      warn_once("header_clicks_failed", "browser: the header click handlers could not be added: " .. tostring(click_err))
    end
    local ordered, order_err = pcall(state.pc_footer_order, menu)
    if not ordered then
      warn_once("footer_order_failed", "browser: the footer prompts could not be reordered: " .. tostring(order_err))
    end
    pcall(function()
      local servers = menu.Servers
      if servers == nil then
        return
      end
      servers.loopEdges = true
      menu:AddButtonCallbackFunction(
        servers,
        controller,
        Enum.LUIButton.LUI_KEY_XBA_PSCROSS,
        "ENTER",
        function(element, owner, pressed_by)
          JoinServerBrowser(element, owner, pressed_by or controller)
          return true
        end,
        function(element, owner)
          CoD.Menu.SetButtonLabel(owner, Enum.LUIButton.LUI_KEY_XBA_PSCROSS, "CODX_JOIN_GAME_CAPS")
          return true
        end,
        false
      )
      menu:AddButtonCallbackFunction(
        servers,
        controller,
        Enum.LUIButton.LUI_KEY_XBX_PSSQUARE,
        "J",
        function(element, owner, pressed_by)
          RefreshLobbyServerBrowser(element, owner, pressed_by or controller)
          return true
        end,
        function(element, owner)
          CoD.Menu.SetButtonLabel(owner, Enum.LUIButton.LUI_KEY_XBX_PSSQUARE, "CODX_REFRESH_SERVERS_CAPS")
          return true
        end,
        false
      )
      local sorted, sort_err = pcall(Lobby.pc_add_sort_keys, menu, servers, controller)
      if not sorted then
        warn_once("sort_keys_failed", "browser: the sort buttons could not be added: " .. tostring(sort_err))
      end
    end)
    pcall(Lobby.pc_fill, true)
    LUI.OverrideFunction_CallOriginalSecond(menu, "close", function(element)
      state.pc_scrolling = {}
      state.pc = nil
      Lobby.pc_active_list = nil
      Lobby.pc_focus_address = nil
    end)
  end

  function Lobby.pc_prepare()
    Lobby.pc_define_enums()
    Lobby.pc_define_natives()
    Lobby.pc_define_globals()
    Lobby.pc_define_map_images()
    local loaded, load_err = try_require("ui.uieditor.menus.Lobby.Common.LobbyServerBrowserOnline")
    if not loaded then
      warn("browser: the PC server browser file could not be loaded: " .. tostring(load_err))
      return false
    end
    pc_patch_rows()
    local create = lui.createMenu[Lobby.pc_menu_name]
    if type(create) ~= "function" then
      warn("browser: the PC server browser menu is not registered")
      return false
    end
    Lobby.pc_install_source()
    if not Lobby.pc_install_tabs() then
      warn("browser: the tab list helper was not found")
      return false
    end
    lui.createMenu[Lobby.pc_menu_name] = function(controller)
      Lobby.pc_set("serverListSortType", state.sort_type or -1)
      local tabs = rawget(_G, "CoDxMapTabs")
      if type(tabs) == "table" and type(tabs.WrapStockBar) == "function" then
        try_require("ui.uieditor.widgets.Scrollbars.verticalScrollbar")
        pcall(tabs.WrapStockBar)
      end
      local menu_class = CoD.Menu
      local add_callback = menu_class.AddButtonCallbackFunction
      local keys = Enum.LUIButton
      local dropped = { [keys.LUI_KEY_START] = true, [keys.LUI_KEY_RSTICK_PRESSED] = true }
      local favorite_key = keys.LUI_KEY_XBY_PSTRIANGLE
      menu_class.AddButtonCallbackFunction = function(owner, element, pad, button, ...)
        if dropped[button] then
          return
        end
        if button == favorite_key then
          return add_callback(owner, element, pad, button, "F",
            function(_, menu_owner)
              local row = Lobby.pc_focus_address ~= nil and Lobby.pc_row_of(Lobby.pc_focus_address) or nil
              if row ~= nil then
                engine.SetDvar("codx_fav_cmd", (row.fav and "-" or "+") .. row.address)
              end
              return true
            end,
            function(_, menu_owner)
              CoD.Menu.SetButtonLabel(menu_owner, favorite_key, Lobby.pc_favorite_key())
              return true
            end,
            false)
        end
        return add_callback(owner, element, pad, button, ...)
      end
      local list_class = LUI.UIList
      local set_widget_type = list_class.setWidgetType
      local set_vertical_count = list_class.setVerticalCount
      local set_vertical_counter = list_class.setVerticalCounter
      list_class.setWidgetType = function(list, widget, ...)
        list.codxServerRows = widget == CoD.ServerBrowserRow
        return set_widget_type(list, widget, ...)
      end
      list_class.setVerticalCount = function(list, count, ...)
        if list.codxServerRows and type(count) == "number" and count > 1 then
          count = count - 1
        end
        return set_vertical_count(list, count, ...)
      end
      list_class.setVerticalCounter = function(list, counter, ...)
        if list.codxServerRows and type(counter) == "table" and type(counter.new) == "function" then
          local counter_class = counter
          local hidden = setmetatable({}, { __index = counter_class })
          hidden.new = function(...)
            local widget = counter_class.new(...)
            if widget ~= nil and type(widget.setAlpha) == "function" then
              local set_alpha = widget.setAlpha
              set_alpha(widget, 0)
              widget.setAlpha = function(self)
                return set_alpha(self, 0)
              end
            end
            return widget
          end
          counter = hidden
        end
        return set_vertical_counter(list, counter, ...)
      end
      local made, menu = pcall(create, controller)
      menu_class.AddButtonCallbackFunction = add_callback
      list_class.setWidgetType = set_widget_type
      list_class.setVerticalCount = set_vertical_count
      list_class.setVerticalCounter = set_vertical_counter
      if made and menu ~= nil then
        pcall(pc_after_create, menu, controller)
        return menu
      end
      warn("browser: the PC server browser failed to build: " .. tostring(menu))
      flush()
      error(menu)
    end
    return true
  end
end
