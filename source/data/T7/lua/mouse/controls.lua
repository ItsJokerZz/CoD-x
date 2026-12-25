do
  local sensitivityFallback = { 0.4, 0.6, 0.8, 1.0, 1.2, 1.4, 1.6, 1.8, 2.0, 2.25, 2.5, 3.0, 3.5, 4.0 }

  local function SensitivityLevel(value)
    local best, bestGap = 1, nil
    local live = LiveCod()
    for level, fallback in ipairs(sensitivityFallback) do
      local wanted = type(live) == "table" and rawget(live, "SENSITIVITY_" .. level) or nil
      if type(wanted) ~= "number" then
        wanted = fallback
      end
      local gap = Mouse.Magnitude(wanted - value)
      if bestGap == nil or gap < bestGap then
        best, bestGap = level, gap
      end
    end
    return best
  end

  local function LabelSlider(slider)
    local numeric = slider.numeric
    if numeric == nil or slider.codxLevels then
      return
    end
    slider.codxLevels = true
    local setText = numeric.setText
    numeric.setText = function(element, text, ...)
      local value = tonumber(text)
      if value ~= nil then
        text = string.format("%.2f (%d)", value, SensitivityLevel(value))
        if not element.codxFitted then
          element.codxFitted = true
          pcall(function()
            local left, top, right, bottom = element:getLocalRect()
            if type(left) == "number" and type(top) == "number" and type(right) == "number" and type(bottom) == "number" then
              element:setLeftRight(true, false, left - 10, right - 10)
              element:setTopBottom(true, false, top + 2, bottom - 2)
            end
          end)
        end
      end
      return setText(element, text, ...)
    end
    pcall(function()
      local current = numeric:getText()
      if type(current) == "string" and tonumber(current) ~= nil then
        numeric:setText(current)
      end
    end)
  end

  local removedCommands = { screenshotjpeg = true }
  local removedLabels = { MENU_RESET_CAMPAIGN = true }
  local sensitivityVars = { input_viewSensitivityHorizontal = true, input_viewSensitivityVertical = true }
  local filteredLists = {
    ["PC.OptionKeyBindings"] = true,
    OptionKeyBindings = true,
    ["PC.OptionGraphicContentPC"] = true,
    OptionGraphicContentPC = true,
  }
  local gamepadLists = { ["PC.OptionGamepadSettingsPC"] = true, OptionGamepadSettingsPC = true }
  local voiceLists = { ["PC.OptionVoiceVoice"] = true, OptionVoiceVoice = true, ["PC.OptionVoiceText"] = true,
    OptionVoiceText = true }
  local needsRange = { checkbox = true, dropdown = true }

  local function ChannelVar(channel)
    local list = type(Mouse.enum) == "table" and rawget(Mouse.enum, "chatChannel_e") or nil
    if type(list) ~= "table" then
      return nil
    end
    if channel == list.CHAT_CHANNEL_ALL then
      return "textchat_show_all"
    end
    if channel == list.CHAT_CHANNEL_TEAM then
      return "textchat_show_team"
    end
    if channel == list.CHAT_CHANNEL_PARTY then
      return "textchat_show_party"
    end
    return nil
  end

  local function LivePCUtil()
    local live = LiveCod()
    local util = type(live) == "table" and rawget(live, "PCUtil") or nil
    if type(util) == "table" then
      return util
    end
    return nil
  end

  local function VoiceRows(rows)
    local util = LivePCUtil()
    local generic = util ~= nil and util.OptionsGenericCheckboxProperties or nil
    for _, row in ipairs(rows) do
      local models = type(row) == "table" and row.models or nil
      if type(models) == "table" then
        local var = models.chatChannel ~= nil and type(generic) == "table" and ChannelVar(models.chatChannel) or nil
        if var ~= nil then
          models.chatChannel = nil
          models.profileVarName = var
          models.profileType = "user"
          models.lowValue = 0
          models.highValue = 1
          row.properties = generic
        elseif needsRange[models.widgetType] and models.chatChannel == nil
            and models.lowValue == nil and models.highValue == nil then
          models.lowValue = 0
          models.highValue = 1
        end
      end
    end
  end

  local function AddToggleRow(rows, var, label)
    for _, row in ipairs(rows) do
      local models = type(row) == "table" and row.models or nil
      if type(models) == "table" and models.profileVarName == var then
        return
      end
    end
    local util = LivePCUtil()
    local template = nil
    for _, row in ipairs(rows) do
      local models = type(row) == "table" and row.models or nil
      if type(models) == "table" and models.widgetType == "checkbox" and type(row.properties) == "table" then
        template = row
        break
      end
    end
    local properties = template ~= nil and template.properties or (util ~= nil and util.OptionsGenericCheckboxProperties or nil)
    if type(properties) ~= "table" then
      warn_once("controls " .. var, "controls: the " .. var .. " row could not be added")
      return
    end
    local models = {}
    if template ~= nil then
      for key, value in pairs(template.models) do
        models[key] = value
      end
    end
    models.label = label
    models.description = label .. "_DESC"
    models.profileVarName = var
    models.profileType = "user"
    models.widgetType = "checkbox"
    models.lowValue = 0
    models.highValue = 1
    models.command = nil
    models.chatChannel = nil
    local row = { models = models, properties = properties }
    if template ~= nil then
      for key, value in pairs(template) do
        if key ~= "models" and key ~= "properties" then
          row[key] = value
        end
      end
    end
    table.insert(rows, row)
  end

  local function MovementRows(rows)
    for _, row in ipairs(rows) do
      local models = type(row) == "table" and row.models or nil
      if type(models) == "table" and models.command == "+forward" then
        return true
      end
    end
    return false
  end

  local function ControlRows(name, rows)
    if type(rows) ~= "table" then
      return rows
    end
    if voiceLists[name] then
      VoiceRows(rows)
    elseif filteredLists[name] then
      for index = #rows, 1, -1 do
        local row = rows[index]
        local models = type(row) == "table" and row.models or nil
        if type(models) == "table" and (removedCommands[models.command] or removedLabels[models.label]) then
          table.remove(rows, index)
        end
      end
      if (name == "PC.OptionKeyBindings" or name == "OptionKeyBindings") and MovementRows(rows) then
        AddToggleRow(rows, "codx_autorun", "CODX_CONTROLS_AUTO_RUN")
        AddToggleRow(rows, "codx_automove", "CODX_CONTROLS_AUTO_MOVE")
        AddToggleRow(rows, "codx_slidecancel", "CODX_CONTROLS_SLIDE_CANCEL")
      end
    else
      AddToggleRow(rows, "codx_autorun", "CODX_CONTROLS_AUTO_RUN")
      AddToggleRow(rows, "codx_automove", "CODX_CONTROLS_AUTO_MOVE")
      AddToggleRow(rows, "codx_slidecancel", "CODX_CONTROLS_SLIDE_CANCEL")
    end
    return rows
  end

  local function WrapOptionInfo()
    local util = LivePCUtil()
    if util == nil or rawget(util, "codxRangeFilled") == true then
      return
    end
    local original = rawget(util, "GetOptionInfo")
    if type(original) ~= "function" then
      return
    end
    rawset(util, "GetOptionInfo", function(...)
      local info = original(...)
      if type(info) == "table" and type(info.currentValue) == "number" then
        if info.lowValue == nil then
          info.lowValue = 0
        end
        if info.highValue == nil then
          info.highValue = 1
        end
      end
      return info
    end)
    rawset(util, "codxRangeFilled", true)
  end

  local function SliderVar(slider)
    local model = slider:getModel()
    if model == nil then
      return nil
    end
    local field = Engine.GetModel(model, "profileVarName")
    if field == nil then
      return nil
    end
    return Engine.GetModelValue(field)
  end

  local function WrapSliders()
    local util = LivePCUtil()
    local properties = util ~= nil and rawget(util, "OptionsGenericSliderProperties") or nil
    if type(properties) ~= "table" or rawget(properties, "codxSliderLevels") == true then
      return
    end
    local refresh = rawget(properties, "sliderRefresh")
    if type(refresh) ~= "function" then
      return
    end
    rawset(properties, "sliderRefresh", function(controller, slider, ...)
      local result = refresh(controller, slider, ...)
      pcall(function()
        if sensitivityVars[SliderVar(slider)] then
          LabelSlider(slider)
        end
      end)
      return result
    end)
    rawset(properties, "codxSliderLevels", true)
  end

  local function PatchPCUtil()
    pcall(WrapOptionInfo)
    pcall(WrapSliders)
  end

  PatchPCUtil()

  local checkedStock = rawget(_G, "CheckBoxOptionChecked")

  if type(checkedStock) == "function" and rawget(_G, "CoDxCheckedStock") ~= checkedStock then
    local stock = checkedStock
    local wrapper = function(...)
      PatchPCUtil()
      return stock(...)
    end
    rawset(_G, "CoDxCheckedStock", wrapper)
    rawset(_G, "CheckBoxOptionChecked", wrapper)
  end

  local requireStock = rawget(_G, "require")

  if type(requireStock) == "function" and rawget(_G, "CoDxRequireStock") ~= requireStock then
    local stock = requireStock
    local wrapper = function(...)
      local result = stock(...)
      PatchPCUtil()
      return result
    end
    rawset(_G, "CoDxRequireStock", wrapper)
    rawset(_G, "require", wrapper)
  end

  do
    local hooks = list_hooks()
    for _, lists in ipairs({ filteredLists, gamepadLists, voiceLists }) do
      for name, _value in pairs(lists) do
        local listName = name
        hooks[listName] = function(rows)
          ControlRows(listName, rows)
        end
      end
    end
  end

  list_hooks_ensure()
end
