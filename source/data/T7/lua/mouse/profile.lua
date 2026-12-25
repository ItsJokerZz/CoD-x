do
  function Mouse.DvarText(name)
    local ok, value = pcall(engine.DvarString, nil, name)
    if ok and type(value) == "string" and value ~= "" then
      return value
    end
    return nil
  end

  function Mouse.SetDvar(name, value)
    pcall(engine.SetDvar, name, tostring(value))
  end

  local profileDvars = {
    m_mouseSensitivity = "5",
    m_pitch = "0.022",
    m_yaw = "0.022",
    m_mouseAcceleration = "0",
    m_mouseFilter = "0",
    cl_freelook = "1",
    com_smoothFrames = "1",
  }

  local ownedSettings = {
    cl_voice = "1",
    snd_voicechat_open_mic = "0",
    snd_voicechat_record_level = "1",
    mute_all_except_party = "0",
    textchat_enable = "1",
    textchat_show_timestamps = "1",
    textchat_show_channel = "1",
    textchat_show_all = "1",
    textchat_show_team = "1",
    textchat_show_party = "1",
    codx_autorun = "0",
    codx_automove = "0",
    codx_slidecancel = "0",
  }

  local mappedProfile = { snd_voicechat_volume = "snd_menu_voice" }

  local function ProfileValue(name)
    return Mouse.DvarText(name) or ownedSettings[name] or profileDvars[name] or "0"
  end

  local function SetProfileValue(name, value)
    if value == nil then
      return
    end
    Mouse.SetDvar(name, value)
  end

  function Mouse.SaveGamepadProfile()
    local controller = engine.GetPrimaryController()
    if controller ~= nil then
      pcall(engine.Exec, controller, "updategamerprofile")
    end
  end

  local function Shim(name, fn)
    if rawget(engine, name) == nil then
      rawset(engine, name, fn)
    end
  end

  Shim("GetHardwareProfileValueAsString", function(name)
    return ProfileValue(name)
  end)
  Shim("SetHardwareProfileValue", function(name, value)
    SetProfileValue(name, value)
  end)
  Shim("SyncHardwareProfileWithDvars", function()
  end)
  Shim("ApplyHardwareProfileSettings", function()
    Mouse.SaveGamepadProfile()
  end)
  Shim("SaveHardwareProfile", function()
    Mouse.SaveGamepadProfile()
  end)
  Shim("ResetHardwareProfileSettings", function()
    for name, value in pairs(profileDvars) do
      Mouse.SetDvar(name, value)
    end
  end)

  local function EngineFunction(name)
    local ok, value = pcall(function()
      return engine[name]
    end)
    if ok and type(value) == "function" then
      return value
    end
    return nil
  end

  local profileRead = EngineFunction("ProfileValueAsString")

  if type(profileRead) == "function" then
    rawset(engine, "ProfileValueAsString", function(controller, name, ...)
      local owned = ownedSettings[name]
      if owned ~= nil then
        return Mouse.DvarText(name) or owned
      end
      return profileRead(controller, mappedProfile[name] or name, ...)
    end)
  end

  local profileWrite = EngineFunction("SetProfileVar")

  if type(profileWrite) == "function" then
    rawset(engine, "SetProfileVar", function(controller, name, value, ...)
      if ownedSettings[name] ~= nil then
        SetProfileValue(name, value)
        return
      end
      return profileWrite(controller, mappedProfile[name] or name, value, ...)
    end)
  end
end
