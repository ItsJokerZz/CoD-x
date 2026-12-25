local unpackValues = rawget(_G, "unpack") or table.unpack
local requireModule = rawget(_G, "require")
local firstCod = rawget(_G, "CoD")
local firstLui = rawget(_G, "LUI")

local function Pack(...)
  return { n = select("#", ...), ... }
end

local function LiveCod()
  local live = rawget(_G, "CoD")
  if type(live) == "table" then
    return live
  end
  return firstCod
end

local function LiveLui()
  local live = rawget(_G, "LUI")
  if type(live) == "table" then
    return live
  end
  return firstLui
end

local function PCUtilReady(util)
  return type(util) == "table" and type(rawget(util, "GetOptionInfo")) == "function"
end

local function RequirePC(modules)
  local live = LiveCod()
  if type(requireModule) ~= "function" or type(live) ~= "table" then
    return
  end
  if not PCUtilReady(rawget(live, "PCUtil")) then
    pcall(function()
      package.loaded["ui.t7.utility.pcutility"] = nil
    end)
    try_require("ui.t7.utility.pcutility")
    if not PCUtilReady(rawget(live, "PCUtil")) and PCUtilReady(rawget(_G, "PCUtil")) then
      rawset(live, "PCUtil", rawget(_G, "PCUtil"))
    end
  end
  for _, name in ipairs(modules) do
    try_require(name)
  end
end

local function WithPC(fn, after)
  return function(...)
    local live = LiveCod()
    if type(live) ~= "table" or live.isPC then
      return fn(...)
    end
    local was = rawget(live, "isPC")
    rawset(live, "isPC", true)
    local results = Pack(pcall(fn, ...))
    rawset(live, "isPC", was)
    if not results[1] then
      return fn(...)
    end
    if after ~= nil then
      pcall(after, results[2])
    end
    return unpackValues(results, 2, results.n)
  end
end

local function StandIn(widget, name)
  local live = LiveLui()
  local holder = live.UIElement.new()
  holder:setAlpha(0)
  local label = live.UIText.new()
  label:setAlpha(0)
  holder:addElement(label)
  holder.label = label
  widget:addElement(holder)
  widget[name] = holder
end

if rawget(_G, "UIKeyboardComplete") == nil then
  rawset(_G, "UIKeyboardComplete", function(self, element, controller)
    Engine.Exec(controller, "ui_keyboard_complete")
  end)
end

if rawget(_G, "UIKeyboardCancel") == nil then
  rawset(_G, "UIKeyboardCancel", function(self, element, controller)
    Engine.Exec(controller, "ui_keyboard_cancel")
  end)
end
