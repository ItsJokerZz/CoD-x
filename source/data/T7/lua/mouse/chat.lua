do
  local channelDvars = { [0] = "textchat_show_all", [1] = "textchat_show_team", [2] = "textchat_show_party" }

  rawset(engine, "ChatClient_FilterChannelGet", function(controller, channel)
    local name = channelDvars[tonumber(channel)]
    if name ~= nil and Mouse.DvarText(name) == "0" then
      return channel
    end
    return -1
  end)
  rawset(engine, "ChatClient_FilterChannelSet", function(controller, channel, hide)
    local name = channelDvars[tonumber(channel)]
    if name == nil then
      return
    end
    local hidden = hide == true or (type(hide) == "number" and hide ~= 0)
    Mouse.SetDvar(name, hidden and "0" or "1")
  end)

  local okVisibility, visibility = pcall(function()
    return Mouse.enum.UIVisibilityBit
  end)

  if okVisibility and type(visibility) == "table" then
    local okBit, scoreboardBit = pcall(function()
      return visibility.BIT_SCOREBOARD_OPEN
    end)
    if okBit and type(scoreboardBit) == "number" then
      Mouse.SetDvar("codx_ui_bit_scoreboard", tostring(scoreboardBit))
    end

    local otherCameras = {
      "BIT_IS_THIRD_PERSON", "BIT_DEMO_CAMERA_MODE_MOVIECAM", "BIT_DEMO_CAMERA_MODE_THIRDPERSON",
      "BIT_IS_DEMO_PLAYING",
    }
    local cameraBits = {}

    for _, name in ipairs(otherCameras) do
      local okName, value = pcall(function()
        return visibility[name]
      end)
      if okName and type(value) == "number" then
        cameraBits[#cameraBits + 1] = tostring(value)
      end
    end

    if #cameraBits > 0 then
      Mouse.SetDvar("codx_camera_bits", table.concat(cameraBits, ","))
    end
  end

  if type(Mouse.enum) == "table" and rawget(Mouse.enum, "chatChannel_e") == nil then
    rawset(Mouse.enum, "chatChannel_e", { CHAT_CHANNEL_ALL = 0, CHAT_CHANNEL_TEAM = 1, CHAT_CHANNEL_PARTY = 2, CHAT_CHANNEL_COUNT = 3 })
  end

  if type(Mouse.cod) == "table" and rawget(Mouse.cod, "ChatClientUtility") == nil then
    rawset(Mouse.cod, "ChatClientUtility", { UpdateOptionsModels = function() end })
  end

  rawset(engine, "BindCommand", function(controller, command, slot)
    if type(command) == "string" and command ~= "" then
      Mouse.SetDvar("codx_kbm_capture", command)
    end
  end)
end
