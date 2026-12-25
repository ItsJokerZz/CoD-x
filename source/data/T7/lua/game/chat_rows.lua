do
  local function chat_row_make(box, entry)
    local lui = rawget(_G, "LUI")
    local cod = rawget(_G, "CoD")
    local class = type(cod) == "table" and rawget(cod, "ChatClientChatEntryContainerNew") or nil
    if type(class) ~= "table" or type(class.new) ~= "function" then
      error("the game's chat row widget is not loaded")
    end
    local row = class.new(box.menu, box.controller)
    local inner = Game.chat_field(row, "ChatClientChatEntry")
    if inner ~= nil then
      Game.chat_entry_attach(inner)
    end
    local slot = lui.UIElement.new()
    slot:setLeftRight(true, true, 0, 0)
    slot:setTopBottom(false, true, -18, 0)
    slot:addElement(row)
    box.holder:addElement(slot)
    row:setModel(Game.chat_slot_model(entry.slot), box.controller)
    row:processEvent({ name = "update_state", menu = box.menu })
    return { serial = entry.serial, row = row, slot = slot }
  end

  local function chat_row_height(record)
    local _, top, _, bottom = record.row:getLocalRect()
    if type(top) == "number" and type(bottom) == "number" and bottom > top then
      return bottom - top
    end
    return 0
  end

  local function chat_box_stack(box)
    local y = 0
    for index = #box.rows, 1, -1 do
      local record = box.rows[index]
      local height = chat_row_height(record)
      if height <= 0 and (record.retries or 0) < Game.chat_config.retries then
        record.retries = (record.retries or 0) + 1
        record.row:processEvent({ name = "update_state", menu = box.menu })
        height = chat_row_height(record)
      end
      if record.y ~= y or record.height ~= height then
        record.y = y
        record.height = height
        record.slot:setTopBottom(false, true, -(y + height), -y)
      end
      y = y + height
    end
  end

  function Game.chat_box_sync(box)
    local store = Game.chat_store()
    if box.synced ~= store.serial then
      box.synced = store.serial
      local entries = store.entries
      local first = math.max(1, #entries - Game.chat_config.rows + 1)
      local wanted = {}
      for index = first, #entries do
        wanted[entries[index].serial] = true
      end
      for index = #box.rows, 1, -1 do
        local record = box.rows[index]
        if not wanted[record.serial] then
          pcall(function()
            record.slot:close()
          end)
          table.remove(box.rows, index)
        end
      end
      local newest = box.rows[#box.rows]
      local after = newest and newest.serial or 0
      for index = first, #entries do
        local entry = entries[index]
        if entry.serial > after then
          local made, record = pcall(chat_row_make, box, entry)
          if made and record ~= nil then
            table.insert(box.rows, record)
          else
            box.broken = true
            pcall(function()
              box.holder:setAlpha(0)
            end)
            warn_once("chat row " .. tostring(record), "chat: a chat row could not be built: " .. tostring(record))
            return
          end
        end
      end
    end
    chat_box_stack(box)
  end
end
