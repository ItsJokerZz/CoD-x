do
  local tabs_unpack = rawget(_G, "unpack") or table.unpack

  local function tab_value(model, name)
    local ok, value = pcall(function()
      local child = engine.GetModel(model, name)
      if child ~= nil then
        return engine.GetModelValue(child)
      end
      return nil
    end)
    if ok then
      return value
    end
    return nil
  end

  local hidden_tabs = {
    { source = "StartMenuTabs", menu = "StartMenu_Main", words = { "MEDIA", "SOCIAL" }, label = "Media and Social" },
    { source = "CombatRecordMPTabs", menu = "CombatRecordMP", words = { "ARENA", "SUMMARY" }, label = "Arena and Summary" },
    { source = "BlackMarketList", menu = "BlackMarket", words = {}, label = "Black Market", order = { "MPUI_BM_CONTRACTS", "MPUI_BM_RECENT", "MPUI_BM_DUPLICATES" } }
  }

  local function tab_has_word(value, word)
    return type(value) == "string" and string.find(string.upper(value), word, 1, true) ~= nil
  end

  local function tab_rank(controller, list, index, item, order)
    local ok, model = pcall(item, controller, list, index)
    if not ok or model == nil then
      return #order + 1
    end
    local text = tab_value(model, "displayText")
    for position, name in ipairs(order) do
      if text == name then
        return position
      end
    end
    return #order + 1
  end

  local function tab_is_hidden(controller, list, index, item, words)
    local ok, model = pcall(item, controller, list, index)
    if not ok or model == nil then
      return false
    end
    local name = tab_value(model, "tabName")
    local widget = tab_value(model, "tabWidget")
    for _, word in ipairs(words) do
      if tab_has_word(name, word) or tab_has_word(widget, word) then
        return true
      end
    end
    return false
  end

  local function tab_arguments(...)
    local args = { ... }
    local count = select("#", ...)
    local owner = nil
    local at = nil
    for position = 1, count do
      local value = args[position]
      if type(value) == "number" then
        at = position
      elseif owner == nil and value ~= nil then
        owner = value
      end
    end
    return args, count, owner, at
  end

  local function wrap_tab_source(entry)
    local source = sources[entry.source]
    if type(source) ~= "table" or source.codxWrapped == true or mod_owns(entry.menu) then
      return
    end
    local prepare = source.prepare
    local count = source.getCount
    local item = source.getItem
    local props = source.getCustomPropertiesForItem
    source.codxWrapped = true
    if type(prepare) ~= "function" or type(count) ~= "function" or type(item) ~= "function" then
      warn("lobby: the " .. entry.source .. " list has an unexpected shape, " .. entry.label .. " stays")
      return
    end
    source.prepare = function(controller, list, filter)
      local result = prepare(controller, list, filter)
      local ok, err = pcall(function()
        local total = count(list)
        local visible = {}
        for index = 1, total do
          if not tab_is_hidden(controller, list, index, item, entry.words) then
            table.insert(visible, index)
          end
        end
        if entry.order ~= nil then
          local ranks = {}
          for _, index in ipairs(visible) do
            ranks[index] = tab_rank(controller, list, index, item, entry.order)
          end
          table.sort(visible, function(left, right)
            if ranks[left] ~= ranks[right] then
              return ranks[left] < ranks[right]
            end
            return left < right
          end)
        end
        list.codxVisible = visible
      end)
      if not ok then
        warn_once("tabs " .. tostring(err), "lobby: preparing the " .. entry.source .. " tabs failed: " .. tostring(err))
      end
      return result
    end
    source.getCount = function(list)
      local visible = list.codxVisible
      if visible ~= nil then
        return #visible
      end
      return count(list)
    end
    source.getItem = function(controller, list, index)
      local visible = list.codxVisible
      if visible == nil then
        return item(controller, list, index)
      end
      local mapped = visible[index]
      if mapped == nil then
        return nil
      end
      return item(controller, list, mapped)
    end
    if type(props) == "function" then
      source.getCustomPropertiesForItem = function(...)
        local args, total, owner, at = tab_arguments(...)
        local visible = owner ~= nil and owner.codxVisible or nil
        if at ~= nil and visible ~= nil and visible[args[at]] ~= nil then
          args[at] = visible[args[at]]
        end
        return props(tabs_unpack(args, 1, total))
      end
    end
  end

  function Lobby.wrap_tabs()
    for _, entry in ipairs(hidden_tabs) do
      wrap_tab_source(entry)
    end
  end
end
