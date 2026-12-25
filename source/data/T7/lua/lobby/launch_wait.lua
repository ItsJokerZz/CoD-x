local vm = rawget(_G, "LobbyVM")
local engine = rawget(_G, "Engine")
if type(vm) ~= "table" or engine == nil or type(engine.GetDLCBitForMapName) ~= "function" then
  return
end

local ask = engine.GetDLCBitForMapName
local launch = rawget(vm, "ClientLaunch")
if type(launch) ~= "function" then
  pcall(ask, "codx:plain")
  return
end
if launch == rawget(_G, "CoDxClientLaunch") then
  pcall(ask, "codx:wrapped")
  return
end

local enum = rawget(_G, "Enum")
local stages = enum ~= nil and enum.LaunchGameState or nil
local first = stages ~= nil and stages.LAUNCH_GAME_STATE_START or 0
local pump = stages ~= nil and stages.LAUNCH_GAME_STATE_PUMP or 1

local function wait_then_launch(event, ...)
  local known, stage = pcall(function() return event.stage end)
  if known and (stage == first or stage == pump) then
    local answered, held = pcall(ask, "codx:hold")
    if answered and held == 1 then
      return false
    end
  end
  return launch(event, ...)
end

rawset(_G, "CoDxClientLaunch", wait_then_launch)
rawset(vm, "ClientLaunch", wait_then_launch)
pcall(ask, "codx:wrapped")
