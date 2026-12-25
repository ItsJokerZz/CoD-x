if rawget(_G, "CoDxMouse") ~= nil then
  return
end

local engine = rawget(_G, "Engine")
local lui = rawget(_G, "LUI")

if type(engine) ~= "table" or type(lui) ~= "table" then
  return
end

local Mouse = {}

Mouse.mouse = {}
rawset(_G, "CoDxMouse", Mouse.mouse)

if rawget(engine, "IsMouseInsideElement") == nil then
  rawset(engine, "IsMouseInsideElement", function()
    return nil
  end)
end

for _, name in ipairs({ "ShowMouseCursor", "HideMouseCursor", "SetMouseCursor", "SetForceMouseRootFull" }) do
  if rawget(engine, name) == nil then
    rawset(engine, name, function()
    end)
  end
end
