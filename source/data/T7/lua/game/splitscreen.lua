do
  local function splitscreen_primary(controller)
    local primary = nil
    pcall(function()
      primary = engine.GetPrimaryController()
    end)
    return type(controller) ~= "number" or type(primary) ~= "number" or controller == primary
  end

  local function splitscreen_graphics_block(menu, ...)
    local controller = nil
    for _, value in ipairs({ ... }) do
      if type(value) == "number" then
        controller = value
        break
      end
    end
    if splitscreen_primary(controller) then
      return false
    end
    return true
  end

  local function splitscreen_options_wrap()
    local cod = rawget(_G, "CoD")
    local widget = type(cod) == "table" and rawget(cod, "StartMenu_Options") or nil
    if type(widget) ~= "table" or type(widget.new) ~= "function" or rawget(widget, "codxSplitscreen") or mod_owns("StartMenu_Options") then
      return
    end
    rawset(widget, "codxSplitscreen", true)
    local make = widget.new
    widget.new = function(menu, controller, ...)
      local options = make(menu, controller, ...)
      if options ~= nil and options.Graphics ~= nil and not splitscreen_primary(controller) then
        local ok, failure = pcall(function()
          options.Graphics:mergeStateConditions({ { stateName = "Disabled", condition = function()
            return true
          end } })
          menu:updateElementState(options.Graphics, { name = "model_validation", menu = menu })
        end)
        if not ok then
          warn_once("graphics disable", "graphics: the Graphics button could not be greyed out for player " .. tostring(controller + 1) .. ": " .. tostring(failure))
        end
      end
      return options
    end
  end

  function Game.splitscreen_install()
    for _, opener in ipairs({ "OpenPopup", "OpenPopup_NoDependency", "NavigateToMenu" }) do
      menu_block(opener, "StartMenu_Options_Graphics", splitscreen_graphics_block)
      menu_block(opener, "StartMenu_Options_Graphics_PC", splitscreen_graphics_block)
    end
    menu_redirects_ensure()
    splitscreen_options_wrap()
  end
end
