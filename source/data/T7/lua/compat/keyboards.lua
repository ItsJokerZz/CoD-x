do
  local names = { "KEYBOARD_TYPE_SERVER_NAME", "KEYBOARD_TYPE_SERVER_DESCRIPTION", "KEYBOARD_TYPE_SERVER_PASSWORD", "KEYBOARD_TYPE_SERVER_CLIENT_PASSWORD",
    "KEYBOARD_TYPE_SERVER_FILTER_KEYWORDS" }
  local added = {}
  local nextKind = 1000
  local pending = nil

  Compat.Add("text input", function()
    local engine = Compat.Engine()
    local lui = rawget(_G, "LUI")
    local enum = rawget(_G, "Enum")
    local element = type(lui) == "table" and rawget(lui, "UIElement") or nil
    local kinds = type(enum) == "table" and Compat.Inner(enum.KeyboardType) or nil
    if engine == nil or type(kinds) ~= "table" or type(element) ~= "table" then
      return false
    end
    local usual = kinds.KEYBOARD_TYPE_GROUP_SEARCH_NAME or kinds.KEYBOARD_TYPE_TEXT_MESSAGE
    local run = rawget(engine, "Exec")
    local register = rawget(element, "registerEventHandler")
    if type(usual) ~= "number" or type(run) ~= "function" or type(register) ~= "function" then
      return false
    end

    local function Kind(name)
      if rawget(kinds, name) == nil then
        local value = nextKind
        nextKind = nextKind + 1
        if pcall(rawset, kinds, name, value) then
          added[value] = name
        end
      end
      return rawget(kinds, name)
    end

    for i = 1, #names do
      Kind(names[i])
    end

    if getmetatable(kinds) == nil then
      pcall(setmetatable, kinds, { __index = function(holder, key)
        if type(key) == "string" and string.sub(key, 1, 14) == "KEYBOARD_TYPE_" then
          return Kind(key)
        end
        return nil
      end })
    end

    rawset(engine, "Exec", function(controller, command, ...)
      if type(command) == "string" then
        local kind = tonumber(string.match(command, "^%s*ui_keyboard_new%s+(%d+)"))
        if kind ~= nil and added[kind] ~= nil then
          pending = kind
          command = "ui_keyboard_new " .. usual
        elseif kind ~= nil then
          pending = nil
        end
      end
      return run(controller, command, ...)
    end)

    rawset(element, "registerEventHandler", function(self, name, handler, ...)
      if name == "ui_keyboard_input" and type(handler) == "function" then
        local original = handler
        handler = function(target, event, ...)
          if type(event) == "table" and pending ~= nil and event.type == usual then
            event.type = pending
          end
          return original(target, event, ...)
        end
      end
      return register(self, name, handler, ...)
    end)
    return true
  end)
end
