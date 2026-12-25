local LOG_QUEUE_MAX = 256
local LOG_BATCH = 880

local function note(text)
  local queue = rawget(_G, "CoDxLogQueue")
  if type(queue) ~= "table" then
    queue = {}
    rawset(_G, "CoDxLogQueue", queue)
  end
  if #queue >= LOG_QUEUE_MAX then
    table.remove(queue, 1)
  end
  table.insert(queue, tostring(text))
end

local function note_once(key, text)
  local seen = rawget(_G, "CoDxLogOnce")
  if type(seen) ~= "table" then
    seen = {}
    rawset(_G, "CoDxLogOnce", seen)
  end
  if seen[key] == nil then
    seen[key] = true
    note(text)
  end
end

local function warn(text)
  note("!" .. tostring(text))
end

local function warn_once(key, text)
  note_once(key, "!" .. tostring(text))
end

local function flush()
  local queue = rawget(_G, "CoDxLogQueue")
  local live = rawget(_G, "Engine")
  if type(queue) ~= "table" or #queue == 0 or type(live) ~= "table" then
    return
  end
  local read, waiting = pcall(live.DvarString, nil, "codx_lua_log")
  if read and type(waiting) == "string" and waiting ~= "" then
    return
  end
  local lines = {}
  local size = 0
  while #queue > 0 and size + string.len(queue[1]) + 1 <= LOG_BATCH do
    local line = table.remove(queue, 1)
    table.insert(lines, line)
    size = size + string.len(line) + 1
  end
  if #lines == 0 then
    table.insert(lines, string.sub(table.remove(queue, 1), 1, LOG_BATCH - 10))
  end
  pcall(live.SetDvar, "codx_lua_log", table.concat(lines, "\n"))
end

local MODULE_MISSING = "codx_module_missing"

local function try_require(name)
  local load = rawget(_G, "require")
  local live = rawget(_G, "Engine")
  if type(load) ~= "function" or type(name) ~= "string" or type(live) ~= "table" then
    return false, "modules can't be loaded here"
  end
  pcall(live.SetDvar, "codx_lua_optional", (string.gsub(name, "%.", "/")) .. ".lua")
  local loaded, result = pcall(load, name)
  pcall(live.SetDvar, "codx_lua_optional", "")
  if loaded and result == MODULE_MISSING then
    local done = type(package) == "table" and package.loaded or nil
    if type(done) == "table" then
      done[name] = nil
      done[string.lower(name)] = nil
    end
    return false, name .. " is not part of this map"
  end
  return loaded, result
end
