function Mouse.FixKeyPrompt(prompt)
  local keyPrompt = prompt ~= nil and prompt.keyPrompt or nil
  if keyPrompt == nil or keyPrompt.keybind == nil then
    return
  end
  local keybind = keyPrompt.keybind
  keybind:setLeftRight(false, false, -65, 65)
  local filling = false
  local function Refresh()
    local text = keybind:getText()
    if not filling and (type(text) ~= "string" or not string.find(text, "%w")) then
      local ok, wanted = pcall(function()
        local model = prompt:getModel()
        local shortcut = model and engine.GetModel(model, "KeyShortcut")
        return shortcut and engine.GetModelValue(shortcut)
      end)
      if ok and type(wanted) == "string" and wanted ~= "" then
        filling = true
        keybind:setText(string.len(wanted) > 1 and engine.Localize("KEY_" .. wanted) or wanted)
        filling = false
        text = keybind:getText()
      end
    end
    local alpha = 0
    if type(text) == "string" and text ~= "" and not engine.LastInput_Gamepad() then
      alpha = 1
    end
    keybind:setAlpha(alpha)
    if keyPrompt.Border ~= nil then
      keyPrompt.Border:setAlpha(alpha)
    end
    pcall(prompt.processEvent, prompt, { name = "resize_prompt" })
  end
  lui.OverrideFunction_CallOriginalFirst(keybind, "setText", function()
    Refresh()
  end)
  pcall(Refresh)
  if prompt.label ~= nil then
    lui.OverrideFunction_CallOriginalFirst(prompt.label, "setText", function()
      pcall(prompt.processEvent, prompt, { name = "resize_prompt" })
    end)
  end
  local handlers = prompt.m_eventHandlers
  local previous = handlers ~= nil and handlers.input_source_changed or nil
  prompt:registerEventHandler("input_source_changed", function(self, event)
    local result = nil
    if previous ~= nil then
      result = previous(self, event)
    end
    Refresh()
    return result
  end)
  Refresh()
end

function Mouse.FixContainerPrompt(prompt)
  local keybind = prompt ~= nil and prompt.keybind or nil
  if keybind == nil or prompt.keyPrompt ~= nil then
    return
  end
  local function Refresh()
    local text = keybind:getText()
    local alpha = nil
    if type(text) ~= "string" or text == "" then
      alpha = 0
    elseif prompt.currentState == "EnabledPC" or prompt.currentState == "DisabledPC" then
      alpha = 1
    end
    if alpha ~= nil then
      keybind:setAlpha(alpha)
      if prompt.Border ~= nil then
        prompt.Border:setAlpha(alpha)
      end
    end
  end
  lui.OverrideFunction_CallOriginalFirst(keybind, "setText", function()
    Refresh()
  end)
  lui.OverrideFunction_CallOriginalFirst(prompt, "setState", function()
    Refresh()
  end)
  Refresh()
end

Mouse.handledKeys = {
  ENTER = true, ESCAPE = true, BACKSPACE = true, UPARROW = true, DOWNARROW = true, LEFTARROW = true, RIGHTARROW = true,
}

Mouse.pcOnlyButtons = {}

if Mouse.enum ~= nil and Mouse.enum.LUIButton ~= nil then
  for index = 0, 9 do
    local ok, value = pcall(function()
      return Mouse.enum.LUIButton["LUI_KEY_PCKEY_" .. index]
    end)
    if ok and value ~= nil then
      Mouse.pcOnlyButtons[value] = true
    end
  end
end
