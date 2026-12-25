if rawget(_G, "CoDxStats") ~= nil then
  Engine.SetDvar("codx_stats_done", 1)
  return
end

do
  local ok, mt = pcall(getmetatable, _G)
  if ok and type(mt) == "table" then
    mt.__newindex = nil
  end
end

if table.unpack == nil then
  table.unpack = unpack
end

rawset(_G, "CoDxStats", {})

local Stats = {}

function Stats.Report(where, err)
  warn(string.sub("stats: " .. tostring(where) .. ": " .. tostring(err), 1, 400))
end

function Stats.Tell(text)
  note("stats: " .. text)
end

local StatsClock = { opened = 0, settle = 3, snaps = {}, toggles = {}, currencies = {} }
Stats.StatsClock = StatsClock

local function StatsNow()
  local ok, now = pcall(Engine.DvarInt, nil, "codx_ui_frame")
  return ok and type(now) == "number" and now or 0
end

function Stats.StatsOpened()
  StatsClock.opened = StatsNow()
  StatsClock.snaps = {}
  StatsClock.toggles = {}
  StatsClock.currencies = {}
end

local function StatsMethod(element, name)
  local kind = type(element)
  if kind ~= "table" and kind ~= "userdata" then
    return nil
  end
  local ok, method = pcall(function()
    return element[name]
  end)
  if ok and type(method) == "function" then
    return method
  end
  return nil
end

local function StatsFocused(element)
  local current = element
  for _ = 1, 8 do
    local check = StatsMethod(current, "isInFocus")
    if check == nil then
      return nil
    end
    local ok, focused = pcall(check, current)
    if ok and focused == true then
      return true
    end
    local up = StatsMethod(current, "getParent")
    if up == nil then
      return false
    end
    local got, parent = pcall(up, current)
    if not got or parent == nil or parent == current then
      return false
    end
    current = parent
  end
  return false
end

function Stats.StatsSettled(element)
  if StatsFocused(element) == false then
    return false
  end
  local now = StatsNow()
  return now == 0 or now - StatsClock.opened >= StatsClock.settle or now < StatsClock.opened
end

function Stats.CurrentMode()
  return Engine.CurrentSessionMode()
end

function Stats.IsMode(name)
  return Enum ~= nil and Enum.eModes ~= nil and Enum.eModes[name] ~= nil and Stats.CurrentMode() == Enum.eModes[name]
end

function Stats.ModeTag()
  if Stats.IsMode("MODE_ZOMBIES") then
    return "zm"
  end
  if Stats.IsMode("MODE_CAMPAIGN") then
    return "cp"
  end
  return "mp"
end

local function RefreshStats()
  pcall(function()
    Engine.ForceNotifyModelSubscriptions(Engine.CreateModel(Engine.GetGlobalModel(), "pubstorageFilesChanged"))
  end)
end

function Stats.SaveStats(controller)
  Engine.Exec(controller, "saveStats " .. tostring(Stats.CurrentMode()))
  RefreshStats()
end

local TrueStats = { ranked = { "stat:plevel", "stat:hasprestiged", "stat:rank", "stat:rankxp", "stat:paragon_rank", "stat:paragon_rankxp" } }
Stats.TrueStats = TrueStats

function TrueStats.call(text)
  pcall(Engine.IsMapValid, "codxtrue|" .. text)
end

function TrueStats.player(controller, name)
  if controller == 0 then
    return name
  end
  return name .. "_p" .. tostring(controller)
end

function TrueStats.buffer(controller, mode)
  local ok, buffer = pcall(function()
    return Engine.StorageGetBuffer(controller, CoD.CraftUtility.Gunsmith.GetStatsStorageType(mode))
  end)
  if ok then
    return buffer
  end
  return nil
end

function TrueStats.read(controller, field)
  local kind, key = string.match(field, "^(%a+):(.+)$")
  local ok, value = pcall(function()
    if kind == "stat" then
      return CoD.GetPlayerStats(controller).PlayerStatsList[string.upper(key)].StatValue:get()
    elseif kind == "unlock" then
      return TrueStats.buffer(controller, Enum.eModes.MODE_MULTIPLAYER).unlocks[tonumber(key)]:get()
    elseif kind == "item" then
      return TrueStats.buffer(controller, Stats.CurrentMode()).ItemStats[tonumber(key)].xp:get()
    elseif kind == "wpl" then
      return TrueStats.buffer(controller, Stats.CurrentMode()).ItemStats[tonumber(key)].plevel:get()
    elseif kind == "cur" then
      return tonumber(Engine.DvarString(nil, TrueStats.player(controller, "codx_" .. key .. "_now")))
    end
    return nil
  end)
  if ok and type(value) == "number" then
    return value
  end
  return nil
end

function TrueStats.write(controller, field, value)
  local kind, key = string.match(field, "^(%a+):(.+)$")
  local text = string.format("%d", math.floor(math.max(value, 0) + 0.5))
  pcall(function()
    if kind == "stat" then
      Engine.ExecNow(controller, "statSetByName " .. key .. " " .. text)
    elseif kind == "unlock" then
      TrueStats.buffer(controller, Enum.eModes.MODE_MULTIPLAYER).unlocks[tonumber(key)]:set(tonumber(text))
    elseif kind == "item" then
      TrueStats.buffer(controller, Stats.CurrentMode()).ItemStats[tonumber(key)].xp:set(tonumber(text))
    elseif kind == "wpl" then
      TrueStats.buffer(controller, Stats.CurrentMode()).ItemStats[tonumber(key)].plevel:set(tonumber(text))
    elseif kind == "cur" then
      Engine.SetDvar(TrueStats.player(controller, "codx_set_" .. key), text)
    end
  end)
end

function TrueStats.mark(controller, field, original, set, tag)
  if type(original) ~= "number" or type(set) ~= "number" then
    return
  end
  TrueStats.call("mark|" .. tostring(controller) .. "|" .. (tag or Stats.ModeTag()) .. "|" .. field .. "|"
    .. string.format("%d", math.floor(original + 0.5)) .. "|" .. string.format("%d", math.floor(set + 0.5)))
end

function TrueStats.fields()
  local fields = {}
  for _, field in ipairs(TrueStats.ranked) do
    fields[#fields + 1] = field
  end
  if Stats.IsMode("MODE_MULTIPLAYER") then
    for index = 0, 15 do
      fields[#fields + 1] = "unlock:" .. tostring(index)
    end
  end
  return fields
end

function TrueStats.track(controller, fields, action)
  local before = {}
  for _, field in ipairs(fields) do
    before[field] = TrueStats.read(controller, field)
  end
  action()
  for _, field in ipairs(fields) do
    local after = TrueStats.read(controller, field)
    if before[field] ~= nil and after ~= nil and after ~= before[field] then
      TrueStats.mark(controller, field, before[field], after)
    end
  end
end

function TrueStats.ask(text)
  local ok, answer = pcall(Engine.IsMapValid, "codxtrue|" .. text)
  return ok and answer == true
end

function TrueStats.entries(controller)
  local entries = {}
  local prefix = "get|" .. tostring(controller) .. "|" .. Stats.ModeTag() .. "|"
  for index = 0, 1023 do
    if not TrueStats.ask(prefix .. tostring(index)) then
      break
    end
    local field = Engine.DvarString(nil, "codx_true_field")
    local original = Engine.DvarString(nil, "codx_true_orig")
    local set = Engine.DvarString(nil, "codx_true_set")
    if type(field) == "string" and field ~= "" then
      entries[field] = { original, set }
    end
  end
  return entries
end

function TrueStats.kept(controller)
  return TrueStats.ask("has|" .. tostring(controller) .. "|" .. Stats.ModeTag())
end

function TrueStats.restore(controller)
  local restored = 0
  for field, pair in pairs(TrueStats.entries(controller)) do
    local original = tonumber(pair[1])
    local set = tonumber(pair[2])
    local now = TrueStats.read(controller, field)
    if original ~= nil then
      local real = original
      if now ~= nil and set ~= nil then
        real = original + (now - set)
      end
      TrueStats.write(controller, field, real)
      restored = restored + 1
    end
  end
  TrueStats.call("clear|" .. tostring(controller) .. "|" .. Stats.ModeTag())
  Stats.SaveStats(controller)
  Stats.Tell(Stats.ModeTag() .. " earned stats restored, " .. restored .. " value(s)")
end
