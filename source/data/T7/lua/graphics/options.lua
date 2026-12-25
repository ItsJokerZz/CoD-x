do
  function Graphics.DvarInt(name)
    if name == "r_aaTechnique" then
      local okHeld, held = pcall(engine.DvarInt, nil, "codx_aa_pending")
      if okHeld and type(held) == "number" and held >= 0 then
        return held
      end
    end
    local ok, value = pcall(engine.DvarInt, nil, name)
    if ok and type(value) == "number" then
      return value
    end
    return 0
  end

  local function SetNumber(name, value)
    local number = tonumber(value)
    if number == nil then
      return
    end
    number = math.floor(number + 0.5)
    if number == Graphics.DvarInt(name) then
      return
    end
    if name == "r_aaTechnique" and Graphics.DvarInt("codx_in_match") == 1 then
      engine.SetDvar("codx_aa_pending", number)
      return
    end
    engine.SetDvar(name, number)
    Graphics.MarkChanged(name)
  end

  Graphics.widgetProperties = {
    dropdown = rawget(Graphics.pcUtil, "OptionsGenericDropdownProperties"),
    checkbox = rawget(Graphics.pcUtil, "OptionsGenericCheckboxProperties"),
    slider = rawget(Graphics.pcUtil, "OptionsGenericSliderProperties"),
  }

  function Graphics.Spacer()
    return { models = { widgetType = "spacer", height = 32 } }
  end

  function Graphics.DvarOption(label, desc, dvarName, widgetType, low, high, source, integer)
    local models = {
      label = label,
      description = desc,
      profileVarName = dvarName,
      profileType = "function",
      getFunction = function()
        return Graphics.DvarInt(dvarName)
      end,
      setFunction = function(controller, value)
        SetNumber(dvarName, value)
      end,
      lowValue = low,
      highValue = high,
      widgetType = widgetType,
    }
    if source ~= nil then
      models.datasource = source
    end
    if integer then
      models.useIntegerDisplay = 1
    end
    return { models = models, properties = Graphics.widgetProperties[widgetType] }
  end

  function Graphics.ProfileOption(label, desc, profileVar, source, low, high)
    return {
      models = {
        label = label,
        description = desc,
        profileVarName = profileVar,
        profileType = "user",
        datasource = source,
        lowValue = low,
        highValue = high,
        widgetType = "dropdown",
      },
      properties = Graphics.widgetProperties.dropdown,
    }
  end

  function Graphics.BrightnessOption()
    return {
      models = {
        label = "MENU_BRIGHTNESS",
        description = "MENU_BRIGHTNESS_DESC",
        profileVarName = "r_sceneBrightness",
        profileType = "function",
        getFunction = function(controller)
          local ok, text = pcall(engine.ProfileValueAsString, controller, "r_sceneBrightness")
          return ok and tonumber(text) or 0
        end,
        setFunction = function(controller, value)
          local number = tonumber(value)
          if number == nil then
            return
          end
          pcall(engine.SetProfileVar, controller, "r_sceneBrightness", number)
          pcall(engine.Exec, controller, "updategamerprofile")
        end,
        lowValue = -1,
        highValue = 1,
        widgetType = "slider",
      },
      properties = Graphics.widgetProperties.slider,
    }
  end
end
