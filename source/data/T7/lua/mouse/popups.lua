do
  for from, to in pairs({
    StartMenu_Options_Controls = "StartMenu_Options_Controls_PC",
    StartMenu_Options_Sound = "StartMenu_Options_Sound_PC",
    StartMenu_Options_GraphicContent = "StartMenu_Options_GraphicContent_PC",
    StartMenu_Options_Voice = "StartMenu_Options_Voice_PC",
  }) do
    menu_redirect("OpenPopup", from, to)
  end

  menu_redirects_ensure()

  local openReset = rawget(_G, "OpenPCResetControlsPopup")

  rawset(_G, "OpenPCResetControlsPopup", function(menu, element, controller, ...)
    if type(Mouse.cod) == "table" and Mouse.cod.isPC and type(openReset) == "function" then
      return openReset(menu, element, controller, ...)
    end
    local overlays = type(Mouse.cod) == "table" and Mouse.cod.OverlayUtility or nil
    if overlays ~= nil and type(overlays.CreateOverlay) == "function" then
      overlays.CreateOverlay(controller, menu, "ResetPCControls")
    end
  end)

  local resetControls = rawget(_G, "ResetPCControlsToDefault")

  if type(resetControls) == "function" then
    rawset(_G, "ResetPCControlsToDefault", function(menu, element, controller, ...)
      Mouse.SetDvar("codx_kbm_reset", "1")
      local ok = pcall(resetControls, menu, element, controller, ...)
      if not ok then
        pcall(engine.ExecNow, controller, "execcontrollerbindings")
        Mouse.SaveGamepadProfile()
        if menu ~= nil then
          pcall(function()
            menu:dispatchEventToRoot({ name = "options_refresh", controller = controller })
          end)
        end
      end
    end)
  end
end
