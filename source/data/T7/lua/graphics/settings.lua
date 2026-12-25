local cod = rawget(_G, "CoD")
local engine = rawget(_G, "Engine")
local lui = rawget(_G, "LUI")
local enum = rawget(_G, "Enum")

if type(cod) ~= "table" or type(rawget(cod, "OptionsUtility")) ~= "table" or type(engine) ~= "table" then
  return
end

local Graphics = {}

function Graphics.Current(dvarName)
  if dvarName == "r_aaTechnique" then
    local okHeld, held = pcall(Engine.DvarInt, nil, "codx_aa_pending")
    if okHeld and type(held) == "number" and held >= 0 then
      return held
    end
  end
  local ok, value = pcall(Engine.DvarInt, nil, dvarName)
  if ok and type(value) == "number" then
    return value
  end
  return nil
end

function Graphics.MarkChanged(dvarName)
  local pending = ""
  local ok, text = pcall(Engine.DvarString, nil, "codx_graphics_save")
  if ok and type(text) == "string" and text ~= "0" and text ~= "1" then
    pending = text
  end
  if not string.find(" " .. pending .. " ", " " .. dvarName .. " ", 1, true) then
    if pending == "" then
      pending = dvarName
    else
      pending = pending .. " " .. dvarName
    end
  end
  Engine.SetDvar("codx_graphics_save", pending)
end

function Graphics.RenderSizes()
  local sizes = {}
  local ok, text = pcall(Engine.DvarString, nil, "codx_renderres_list")
  if ok and type(text) == "string" then
    for width, height in string.gmatch(text, "(%d+)x(%d+)") do
      table.insert(sizes, { tonumber(width), tonumber(height) })
    end
  end
  return sizes
end

Graphics.RENDER_MAX = 200

local RENDER_FULL = 100
local RENDER_SCALES = { 200, 175, 167, 150, 140, 133, 125, 120, 110, 100, 95, 90, 85, 80, 75, 70, 65, 60, 55, 50 }

function Graphics.RenderPercents()
  local ok, text = pcall(Engine.DvarString, nil, "codx_renderres_max")
  local most = ok and tonumber(text) or RENDER_FULL
  if most < RENDER_FULL then
    most = RENDER_FULL
  end
  local percents = {}
  for _, percent in ipairs(RENDER_SCALES) do
    if percent <= most then
      table.insert(percents, percent)
    end
  end
  return percents
end

local function RenderScale(size, percent, align)
  local scaled = math.floor((size * percent + 50 * align) / (100 * align)) * align
  if scaled < align then
    return align
  end
  return scaled
end

function Graphics.RenderLabel(sizes, value)
  if value == 0 then
    return "CODX_DYNAMIC"
  end
  local percent = value
  local first = sizes[1]
  if percent > RENDER_FULL then
    first = { 1920, 1080 }
  end
  if first == nil then
    return string.format("%d%%", percent)
  end
  return string.format("%d%% - %dx%d", percent, RenderScale(first[1], percent, 8), RenderScale(first[2], percent, 2))
end
