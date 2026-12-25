do
  local function chat_entry_layout(entry)
    local left, _, right = entry:getLocalRect()
    local x = left
    for _, name in ipairs(Game.chat_config.columns) do
      local text = entry[name]
      if text ~= nil then
        local width = text:getTextWidth()
        text:setLeftRight(true, false, x, x + width)
        x = x + width + 2
      end
    end
    local body = entry.entryBodyText
    if body == nil then
      return
    end
    body:setLeftRight(true, false, x, right)
    local width, height = body:getTextWidthAndHeight()
    if width > 0 then
      entry:setTopBottom(true, false, 0, height)
    else
      entry:setTopBottom(true, false, 0, 0)
    end
  end

  local function chat_marks()
    local marks = rawget(_G, "CoDxChatMarks")
    if type(marks) ~= "table" then
      marks = {}
      pcall(setmetatable, marks, { __mode = "k" })
      rawset(_G, "CoDxChatMarks", marks)
    end
    return marks
  end

  function Game.chat_entry_attach(entry)
    local cod = rawget(_G, "CoD")
    local marks = chat_marks()
    if entry == nil or marks[entry] then
      return
    end
    if type(cod) == "table" and rawget(cod, "isPC") == true then
      return
    end
    local read, register = pcall(Game.chat_field, entry, "registerEventHandler")
    if not read or type(register) ~= "function" then
      return
    end
    marks[entry] = true
    local handlers = entry.m_eventHandlers
    local original = type(handlers) == "table" and handlers.update_state or nil
    entry:registerEventHandler("update_state", function(element, event)
      pcall(chat_entry_layout, element)
      if type(original) == "function" then
        return original(element, event)
      end
    end)
    pcall(chat_entry_layout, entry)
  end

  local function chat_entry_wrap()
    local cod = rawget(_G, "CoD")
    local class = type(cod) == "table" and rawget(cod, "ChatClientChatEntry") or nil
    local make = type(class) == "table" and rawget(class, "new") or nil
    if type(make) ~= "function" or make == rawget(class, "codxChat") then
      return
    end
    local wrapped = function(menu, controller, ...)
      local widget = make(menu, controller, ...)
      pcall(Game.chat_entry_attach, widget)
      return widget
    end
    rawset(class, "new", wrapped)
    rawset(class, "codxChat", wrapped)
  end

  local function chat_box_make(container, menu, controller)
    local lui = rawget(_G, "LUI")
    local inner = Game.chat_field(container, "ChatClient")
    if inner == nil or type(lui) ~= "table" then
      return nil, "it has no inner chat part"
    end
    local list = Game.chat_field(inner, "ChatEntriesList")
    if list ~= nil then
      list:setAlpha(0)
    end
    local input = Game.chat_field(inner, "InputText")
    if input ~= nil then
      pcall(function()
        input:setModel(engine.CreateModel(engine.GetGlobalModel(), "ChatClientGlobal"), controller)
      end)
    end
    local holder = lui.UIElement.new()
    holder:setLeftRight(false, false, -180, 162)
    holder:setTopBottom(false, true, -144, -36)
    inner:addElement(holder)
    local box = { container = container, inner = inner, menu = menu, controller = controller, holder = holder, rows = {}, synced = -1 }
    table.insert(Game.chat_store().boxes, box)
    return box
  end

  function Game.chat_adopt(container, menu, controller)
    local marks = chat_marks()
    if container == nil then
      return
    end
    local known = marks[container]
    if type(known) == "table" then
      local store = Game.chat_store()
      for _, box in ipairs(store.boxes) do
        if box == known then
          return
        end
      end
      table.insert(store.boxes, known)
      return
    elseif known ~= nil then
      return
    end
    marks[container] = true
    if menu == nil then
      local found, parent_menu = pcall(function()
        return container:getParentMenu()
      end)
      if found then
        menu = parent_menu
      end
    end
    local ok, box, why = pcall(chat_box_make, container, menu, tonumber(controller) or 0)
    if ok and box ~= nil then
      marks[container] = box
    else
      warn("chat: the chat rows could not go in the game's chat box: " .. tostring(ok and why or box))
    end
  end

  local function chat_container_wrap()
    local cod = rawget(_G, "CoD")
    local class = type(cod) == "table" and rawget(cod, "IngameChatClientContainer") or nil
    local make = type(class) == "table" and rawget(class, "new") or nil
    if type(make) ~= "function" or make == rawget(class, "codxChat") then
      return
    end
    local wrapped = function(menu, controller, ...)
      local widget = make(menu, controller, ...)
      pcall(Game.chat_adopt, widget, menu, controller)
      return widget
    end
    rawset(class, "new", wrapped)
    rawset(class, "codxChat", wrapped)
  end

  function Game.chat_classes()
    pcall(chat_container_wrap)
    pcall(chat_entry_wrap)
  end

  function Game.chat_require_wrap()
    local original = rawget(_G, "require")
    if type(original) ~= "function" or original == rawget(_G, "CoDxRequire") then
      return
    end
    local wrapped = function(name, ...)
      local ok, result = pcall(original, name, ...)
      if not ok then
        if type(name) == "string" and string.find(name, "^ui%.uieditor%.menus%.hud%.") and type(result) == "string" and string.find(result, "unable to load module", 1, true) then
          warn_once("missing hud " .. name, "the map's HUD script " .. name .. " is missing, the game's HUD is used")
          return nil
        end
        error(result, 0)
      end
      Game.chat_classes()
      return result
    end
    rawset(_G, "CoDxRequire", wrapped)
    rawset(_G, "require", wrapped)
  end
end
