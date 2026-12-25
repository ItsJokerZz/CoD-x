do
  Game.chat_config = {
    rows = 6,
    keep = 32,
    slots = 10,
    feed = "codx_chat_feed",
    typing = "codx_chat_typing",
    native = "codx_chat_native",
    shown = "codx_chat_typing_shown",
    colors = "codx_chat_colors",
    record = "\30",
    field = "\31",
    white = "255 255 255",
    channel_keys = { [0] = "PLATFORM_CHAT_ALL", [1] = "PLATFORM_CHAT_TEAM", [2] = "PLATFORM_CHAT_PARTY" },
    columns = { "entryTimestampText", "entryChannelText", "entryNameText" },
    row_fields = { "xuid", "fullname", "text", "timestamp", "timeMs", "chText", "chColor" },
    walk_every = 30,
    walk_limit = 6,
    walk_budget = 4000,
    retries = 30,
  }

  function Game.chat_store()
    local store = rawget(_G, "CoDxChat")
    if type(store) ~= "table" or type(store.boxes) ~= "table" then
      store = { entries = {}, boxes = {}, colors = {}, typing = false, serial = 0, walks = 0, walk_ticks = 0 }
      rawset(_G, "CoDxChat", store)
    end
    return store
  end

  function Game.chat_typing_for(controller)
    local store = Game.chat_store()
    if store.typing ~= true then
      return false
    end
    local who = store.typing_who
    if who == nil or type(controller) ~= "number" then
      return true
    end
    for _, box in ipairs(store.boxes) do
      if box.controller == who then
        return controller == who
      end
    end
    return true
  end

  function Game.chat_split(text, mark)
    local parts = {}
    local from = 1
    while true do
      local at = string.find(text, mark, from, true)
      if at == nil then
        table.insert(parts, string.sub(text, from))
        return parts
      end
      table.insert(parts, string.sub(text, from, at - 1))
      from = at + 1
    end
  end

  function Game.chat_in_game()
    local ok, yes = pcall(engine.IsInGame)
    if ok and yes and yes ~= 0 then
      return true
    end
    return engine.DvarString(nil, "codx_joined") == "1"
  end

  function Game.chat_field(node, key)
    return node[key]
  end

  function Game.chat_first_child(node)
    return node:getFirstChild()
  end

  function Game.chat_next_sibling(node)
    return node:getNextSibling()
  end

  function Game.chat_parent(node)
    return node:getParent()
  end

  function Game.chat_channel_text(channel)
    local key = Game.chat_config.channel_keys[channel]
    if key == nil then
      return ""
    end
    return "[" .. CoDxText(key) .. "]"
  end

  local function chat_update_model()
    local cod = rawget(_G, "CoD")
    local util = type(cod) == "table" and rawget(cod, "ChatClientUtility") or nil
    if type(util) == "table" and type(util.GetUpdateModel) == "function" then
      local ok, model = pcall(util.GetUpdateModel)
      if ok and model ~= nil then
        return model
      end
    end
    return engine.CreateModel(engine.GetGlobalModel(), "ChatClientGlobal.update")
  end

  function Game.chat_bump()
    local model = chat_update_model()
    if model ~= nil then
      engine.SetModelValue(model, (tonumber(engine.GetModelValue(model)) or 0) + 1)
    end
  end

  function Game.chat_colors()
    local raw = engine.DvarString(nil, Game.chat_config.colors)
    local store = Game.chat_store()
    if type(raw) ~= "string" or raw == "" or raw == store.colors_raw then
      return
    end
    store.colors_raw = raw
    local parts = Game.chat_split(raw, Game.chat_config.field)
    for channel = 0, 2 do
      store.colors[channel] = parts[channel + 1] or Game.chat_config.white
    end
  end

  function Game.chat_slot_model(slot)
    return engine.CreateModel(engine.GetGlobalModel(), "CoDxChatRows.slot" .. tostring(slot))
  end

  function Game.chat_pull()
    local raw = engine.DvarString(nil, Game.chat_config.feed)
    if type(raw) ~= "string" or raw == "" then
      return
    end
    engine.SetDvar(Game.chat_config.feed, "")
    local store = Game.chat_store()
    local now = engine.milliseconds()
    for _, record in ipairs(Game.chat_split(raw, Game.chat_config.record)) do
      if record ~= "" then
        local fields = Game.chat_split(record, Game.chat_config.field)
        local channel = tonumber(fields[1]) or -1
        store.serial = store.serial + 1
        local entry = {
          serial = store.serial,
          slot = (store.serial - 1) % Game.chat_config.slots + 1,
          xuid = 0,
          chText = fields[2] == "1" and Game.chat_channel_text(channel) or "",
          chColor = fields[3] or Game.chat_config.white,
          fullname = fields[4] or "",
          text = fields[5] or "",
          timestamp = fields[6] or "",
          timeMs = now,
        }
        local model = Game.chat_slot_model(entry.slot)
        for _, name in ipairs(Game.chat_config.row_fields) do
          engine.SetModelValue(engine.CreateModel(model, name), entry[name])
        end
        table.insert(store.entries, entry)
      end
    end
    while #store.entries > Game.chat_config.keep do
      table.remove(store.entries, 1)
    end
  end
end
