do
  local function chat_typing_show(store)
    local typing = store.typing == true
    local who = store.typing_who
    local matched = false
    if typing and who ~= nil then
      for _, box in ipairs(store.boxes) do
        if box.controller == who then
          matched = true
        end
      end
    end
    local shown = 0
    for _, box in ipairs(store.boxes) do
      local mine = typing and (not matched or box.controller == who)
      local want = mine and "Chatting" or "DefaultState"
      if box.typing_state ~= want then
        box.typing_state = want
        pcall(function()
          box.inner:setState(want)
        end)
      end
      if mine then
        local input = Game.chat_field(box.inner, "InputText")
        if input ~= nil and pcall(function()
          input:setAlpha(1)
        end) then
          shown = shown + 1
        end
      end
    end
    local flag = (typing and shown > 0) and "1" or "0"
    if engine.DvarString(nil, Game.chat_config.shown) ~= flag then
      engine.SetDvar(Game.chat_config.shown, flag)
    end
  end

  local function chat_typing()
    local raw = engine.DvarString(nil, Game.chat_config.typing)
    if type(raw) ~= "string" then
      raw = ""
    end
    local store = Game.chat_store()
    if raw ~= store.typing_raw then
      store.typing_raw = raw
      local typing = raw ~= ""
      local who = nil
      if typing then
        local parts = Game.chat_split(raw, Game.chat_config.field)
        local global = engine.GetGlobalModel()
        engine.SetModelValue(engine.CreateModel(global, "ChatClientGlobal.inputChannelText"), Game.chat_channel_text(tonumber(parts[1]) or 0))
        engine.SetModelValue(engine.CreateModel(global, "ChatClientGlobal.inputChannelColor"), parts[2] or Game.chat_config.white)
        engine.SetModelValue(engine.CreateModel(global, "ChatClientGlobal.inputText"), parts[3] or "")
        who = tonumber(parts[4])
      end
      if store.typing ~= typing or store.typing_who ~= who then
        store.typing = typing
        store.typing_who = who
        Game.chat_bump()
      end
    end
    chat_typing_show(store)
  end

  rawset(_G, "CoDxChatTyping", function()
    pcall(chat_typing)
  end)

  local function chat_boxes()
    local store = Game.chat_store()
    local alive = false
    for index = #store.boxes, 1, -1 do
      local box = store.boxes[index]
      local ok, parent = pcall(Game.chat_parent, box.container)
      if not ok or parent == nil then
        table.remove(store.boxes, index)
      elseif not box.broken then
        local _, state = pcall(Game.chat_field, box.container, "currentState")
        if state == "Hidden" then
          pcall(function()
            box.container:setState("DefaultState")
          end)
        end
        local synced, problem = pcall(Game.chat_box_sync, box)
        if synced then
          alive = alive or not box.broken
        else
          box.broken = true
          pcall(function()
            box.holder:setAlpha(0)
          end)
          warn_once("chat sync " .. tostring(problem), "chat: the chat rows could not be updated: " .. tostring(problem))
        end
      end
    end
    return alive and Game.chat_in_game()
  end

  local function chat_walk()
    local store = Game.chat_store()
    if not Game.chat_in_game() then
      store.walks = 0
      store.walk_ticks = 0
      return
    end
    if #store.boxes > 0 or store.walks >= Game.chat_config.walk_limit then
      return
    end
    store.walk_ticks = store.walk_ticks + 1
    if store.walk_ticks % Game.chat_config.walk_every ~= 1 then
      return
    end
    store.walks = store.walks + 1
    local lui = rawget(_G, "LUI")
    local roots = type(lui) == "table" and rawget(lui, "roots") or nil
    if type(roots) ~= "table" then
      return
    end
    local stack = {}
    for _, node in pairs(roots) do
      if node ~= nil then
        stack[#stack + 1] = node
      end
    end
    local visited = 0
    while #stack > 0 and visited < Game.chat_config.walk_budget do
      local node = table.remove(stack)
      visited = visited + 1
      local _, id = pcall(Game.chat_field, node, "id")
      if id == "IngameChatClientContainer" then
        Game.chat_adopt(node, nil, 0)
      end
      local ok, child = pcall(Game.chat_first_child, node)
      while ok and child ~= nil do
        stack[#stack + 1] = child
        ok, child = pcall(Game.chat_next_sibling, child)
      end
    end
    if store.walks == Game.chat_config.walk_limit and #store.boxes == 0 then
      local _, map = pcall(engine.GetCurrentMap)
      warn_once("chat no box " .. tostring(map), "chat: no game chat box on " .. tostring(map) .. ", using the CoD-x chat feed")
    end
  end

  local function chat_native_flag(alive)
    local value = alive and "1" or "0"
    if engine.DvarString(nil, Game.chat_config.native) ~= value then
      engine.SetDvar(Game.chat_config.native, value)
    end
  end

  function Game.chat_tick()
    pcall(Game.chat_require_wrap)
    Game.chat_classes()
    pcall(Game.chat_conditions)
    pcall(Game.chat_natives)
    pcall(Game.chat_colors)
    pcall(Game.chat_pull)
    pcall(chat_typing)
    pcall(chat_walk)
    local ok, alive = pcall(chat_boxes)
    pcall(chat_native_flag, ok and alive == true)
  end
end
