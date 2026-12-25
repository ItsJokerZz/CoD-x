do
  local moduleChecks = {
    { name = "ui.uieditor.widgets.PC.StartMenu.Dropdown.OptionDropdownItem", class = "OptionDropdownItem" },
    { name = "ui.uieditor.widgets.PC.StartMenu.Dropdown.OptionDropdown", class = "OptionDropdown" },
    { name = "ui.uieditor.widgets.PC.Utility.GenericClickButton", class = "GenericClickButton" },
    { name = "ui.uieditor.widgets.PC.StartMenu.GraphicsOptions.StartMenu_Options_PC_Graphics_Video",
      class = "StartMenu_Options_PC_Graphics_Video" },
    { name = "ui.uieditor.widgets.PC.StartMenu.GraphicsOptions.StartMenu_Options_PC_Graphics_Advanced",
      class = "StartMenu_Options_PC_Graphics_Advanced" },
    { name = "ui.uieditor.widgets.PC.StartMenu.GraphicsOptions.StartMenu_Options_PC_Graphics_Game",
      class = "StartMenu_Options_PC_Graphics_Game" },
    { name = "ui.uieditor.menus.StartMenu.StartMenu_Options_Graphics_PC", source = "OptionPCGraphicsPlayerNameIndicator" },
  }

  local function EnsureModules()
    local live = LiveCod()
    local sources = rawget(_G, "DataSources")
    if type(requireModule) == "function" then
      for _, check in ipairs(moduleChecks) do
        local present
        if check.class ~= nil then
          present = type(rawget(live, check.class)) == "table"
        else
          present = type(sources) == "table" and rawget(sources, check.source) ~= nil
        end
        if not present then
          pcall(function()
            package.loaded[check.name] = nil
          end)
          local loaded, failure = try_require(check.name)
          if not loaded then
            Graphics.Report("reloading " .. check.name .. " failed: " .. tostring(failure))
          end
        end
      end
    end
    if not PCUtilReady(rawget(live, "PCUtil")) then
      rawset(live, "PCUtil", Graphics.pcUtil)
    end
  end

  local function EnsureSources()
    local sources = rawget(_G, "DataSources")
    if type(sources) ~= "table" then
      return
    end
    for name, list in pairs(Graphics.ownSources) do
      if rawget(sources, name) ~= list then
        rawset(sources, name, list)
      end
    end
  end

  local function EnsureMenus()
    local live = rawget(LiveLui(), "createMenu")
    if type(live) ~= "table" then
      return
    end
    local pcNow = rawget(live, "StartMenu_Options_Graphics_PC")
    if pcNow ~= Graphics.OpenPC then
      if type(pcNow) == "function" then
        Graphics.pcMenu = pcNow
      end
      rawset(live, "StartMenu_Options_Graphics_PC", Graphics.OpenPC)
    end
    local consoleNow = rawget(live, "StartMenu_Options_Graphics")
    if consoleNow ~= Graphics.OpenConsoleAsPC then
      if type(consoleNow) == "function" then
        Graphics.consoleMenu = consoleNow
      end
      rawset(live, "StartMenu_Options_Graphics", Graphics.OpenConsoleAsPC)
    end
  end

  Graphics.ownGlobals = {}

  local function EnsureGlobals()
    for name, value in pairs(Graphics.ownGlobals) do
      if rawget(_G, name) ~= value then
        rawset(_G, name, value)
      end
    end
  end

  local function EnsureRedirects()
    menu_redirect("OpenPopup", "StartMenu_Options_Graphics", "StartMenu_Options_Graphics_PC")
    menu_redirect("NavigateToMenu", "StartMenu_Options_Graphics", "StartMenu_Options_Graphics_PC")
    menu_redirects_ensure()
  end

  local ensureSteps = {
    { "module", EnsureModules },
    { "widget", Graphics.EnsureWidgets },
    { "button", Graphics.EnsureMenuCallbacks },
    { "Game tab", Graphics.WrapGameTab },
    { "menu", EnsureMenus },
    { "list", EnsureSources },
    { "global", EnsureGlobals },
    { "redirect", EnsureRedirects },
    { "list hook", list_hooks_ensure },
  }

  function Graphics.Ensure()
    for _, step in ipairs(ensureSteps) do
      local ok, failure = pcall(step[2])
      if not ok then
        Graphics.Report("the " .. step[1] .. " step failed: " .. tostring(failure))
      end
    end
  end
end
