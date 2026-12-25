if rawget(_G, "CoDxGraphicsPC") ~= nil then
  local ensure = rawget(_G, "CoDxGraphicsEnsure")
  if type(ensure) == "function" then
    pcall(ensure)
  end
  Engine.SetDvar("codx_graphics_done", 1)
  return
end

function Graphics.Report(text)
  warn_once("graphics " .. text, "graphics: " .. text)
end

RequirePC({
  "ui.uieditor.menus.StartMenu.StartMenu_Options_Graphics_PC",
  "ui.uieditor.widgets.PC.StartMenu.GraphicsOptions.StartMenu_Options_PC_Graphics_Video",
  "ui.uieditor.widgets.PC.StartMenu.GraphicsOptions.StartMenu_Options_PC_Graphics_Advanced",
  "ui.uieditor.widgets.PC.StartMenu.GraphicsOptions.StartMenu_Options_PC_Graphics_Game",
  "ui.uieditor.widgets.PC.StartMenu.Dropdown.OptionDropdown",
  "ui.uieditor.widgets.PC.StartMenu.Dropdown.OptionDropdownItem",
  "ui.uieditor.widgets.PC.Utility.GenericClickButton",
})

Graphics.dataSources = rawget(_G, "DataSources")
Graphics.helpers = rawget(_G, "DataSourceHelpers")
Graphics.createMenu = type(lui) == "table" and rawget(lui, "createMenu") or nil
Graphics.pcMenu = type(Graphics.createMenu) == "table" and rawget(Graphics.createMenu, "StartMenu_Options_Graphics_PC") or nil
Graphics.pcUtil = rawget(cod, "PCUtil")

if type(Graphics.dataSources) ~= "table" then
  Graphics.Report("the menu lists are not loaded")
  return
end
if type(Graphics.helpers) ~= "table" or type(Graphics.helpers.ListSetup) ~= "function" then
  Graphics.Report("the menu list helper is not loaded")
  return
end
if type(Graphics.pcMenu) ~= "function" then
  Graphics.Report("the PC graphics menu could not be loaded")
  return
end
if not PCUtilReady(Graphics.pcUtil) then
  Graphics.Report("the PC menu helpers could not be loaded")
  return
end
