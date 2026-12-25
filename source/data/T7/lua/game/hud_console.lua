function Game.hud_console_tick()
  local config = { every = 30, every_after = 600, budget = 6000, left = 39, right = 809, top = 30, bottom = 170, x_rot = 15, y_rot = 40, center_left = -370, center_right = 370, center_top = 68.5, center_bottom = 166.5 }
  local store = rawget(_G, "CoDxHudConsole")
  if type(store) ~= "table" then
    store = { ticks = 0, finished = false, done = setmetatable({}, { __mode = "k" }) }
    rawset(_G, "CoDxHudConsole", store)
  end
  local cod = rawget(_G, "CoD")
  local okGame, inGame = pcall(engine.IsInGame)
  if type(cod) ~= "table" or not okGame or not inGame or inGame == 0 or not cod.isZombie then
    store.finished = false
    store.ticks = 0
    store.misses = 0
    return
  end
  store.ticks = store.ticks + 1
  if store.ticks % (store.finished and config.every_after or config.every) ~= 1 then
    return
  end
  local lui = rawget(_G, "LUI")
  local roots = type(lui) == "table" and rawget(lui, "roots") or nil
  if type(roots) ~= "table" then
    return
  end
  local huds = {}
  local has = {}
  local stack = {}
  local markers = { IngameChatClientContainer = "marker", ConsoleCenter = "center", CenterConsole = "center", Console = "console" }
  local listed = {}
  for _, node in pairs(roots) do
    if node ~= nil then
      stack[#stack + 1] = { node = node, depth = 0 }
    end
  end
  local visited = 0
  while #stack > 0 and visited < config.budget do
    local item = table.remove(stack)
    local node = item.node
    visited = visited + 1
    local _, id = pcall(function() return node.id end)
    local top = item.depth == 1 and node or item.top
    local hud = nil
    local kind = type(id) == "string" and markers[id] or nil
    if type(id) == "string" and string.find(string.lower(id), "^t7hud_zm") then
      hud = node
    elseif kind ~= nil then
      local okMenu, menu = pcall(function() return node:getParentMenu() end)
      hud = okMenu and menu or top
    end
    if hud ~= nil then
      has[hud] = has[hud] or {}
      if not listed[hud] then
        listed[hud] = true
        huds[#huds + 1] = hud
      end
      local real = kind == "center" or (kind == "console" and node.ConsoleEntry0 ~= nil)
      if real then
        has[hud][kind] = true
      end
    end
    local ok, child = pcall(function() return node:getFirstChild() end)
    while ok and child ~= nil do
      stack[#stack + 1] = { node = child, depth = item.depth + 1, top = top }
      ok, child = pcall(function() return child:getNextSibling() end)
    end
  end
  if #huds > 0 then
    store.finished = true
  else
    store.misses = (store.misses or 0) + 1
    if store.misses == 20 then
      local _, map = pcall(engine.GetCurrentMap)
      warn("hud: no Zombies HUD found on " .. tostring(map) .. ", iprintln lines cannot show")
    end
  end
  for _, hud in ipairs(huds) do
    if not store.done[hud] then
      local controller = tonumber(hud.controller) or tonumber(hud.m_ownerController) or 0
      local okConsole, console = pcall(function() return cod.Console end)
      console = okConsole and console or nil
      if console == nil and not has[hud].console then
        try_require("ui.uieditor.widgets.HUD.Console.Console")
        okConsole, console = pcall(function() return cod.Console end)
        console = okConsole and console or nil
      end
      if not has[hud].console and type(console) == "table" and type(console.new) == "function" then
        local ok, widget = pcall(console.new, hud, controller)
        if ok and widget ~= nil then
          widget:setLeftRight(true, false, config.left, config.right)
          widget:setTopBottom(true, false, config.top, config.bottom)
          pcall(function() widget:setXRot(config.x_rot) end)
          pcall(function() widget:setYRot(config.y_rot) end)
          hud:addElement(widget)
          hud.Console = widget
        else
          warn_once("hud console " .. tostring(widget), "hud: the Zombies HUD could not get the game's iprintln widget: " .. tostring(widget))
        end
      elseif not has[hud].console then
        warn_once("hud console missing", "hud: the game's iprintln widget is not loaded, iprintln lines cannot show")
      end
      local okCenter, center = pcall(function() return cod.CenterConsole end)
      center = okCenter and center or nil
      if not has[hud].center and type(center) == "table" and type(center.new) == "function" then
        local ok, widget = pcall(center.new, hud, controller)
        if ok and widget ~= nil then
          widget:setLeftRight(false, false, config.center_left, config.center_right)
          widget:setTopBottom(true, false, config.center_top, config.center_bottom)
          hud:addElement(widget)
          hud.ConsoleCenter = widget
        end
      end
      store.done[hud] = true
    end
  end
end
