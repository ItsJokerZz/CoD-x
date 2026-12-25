local function list_hooks()
  local holder = LUI
  if type(holder) ~= "table" then
    holder = _G
  end
  local hooks = rawget(holder, "CoDxPrepareHooks")
  if type(hooks) ~= "table" then
    hooks = rawget(_G, "CoDxPrepareHooks")
    if type(hooks) ~= "table" then
      hooks = {}
    end
    rawset(holder, "CoDxPrepareHooks", hooks)
  end
  return hooks
end

rawset(_G, "CoDxRowsRun", function(name, rows, ...)
  local hook = list_hooks()[name]
  if type(hook) ~= "function" or type(rows) ~= "table" then
    return
  end
  local done = rawget(_G, "CoDxRowsDone")
  if type(done) ~= "table" then
    done = setmetatable({}, { __mode = "k" })
    rawset(_G, "CoDxRowsDone", done)
  end
  if done[rows] then
    return
  end
  done[rows] = true
  local ok, failure = pcall(hook, rows, ...)
  if not ok then
    warn("lists: the CoD-x rows of " .. tostring(name) .. " failed: " .. tostring(failure))
  end
end)

local function prepare_layer(tag, make)
  local current = rawget(_G, "ListHelper_Prepare")
  if type(current) ~= "function" then
    return false
  end
  local chain = rawget(_G, "CoDxPrepareChain")
  if type(chain) ~= "table" then
    chain = {}
    rawset(_G, "CoDxPrepareChain", chain)
  end
  local step = current
  while chain[step] ~= nil do
    if chain[step].tag == tag then
      return true
    end
    step = chain[step].inner
  end
  local wrapper = make(current)
  chain[wrapper] = { tag = tag, inner = current }
  rawset(_G, "ListHelper_Prepare", wrapper)
  return true
end

local function list_hooks_wrap(original)
  return function(list, controller, name, build, ...)
    local hook = list_hooks()[name]
    if type(hook) == "function" and type(build) == "function" then
      local stock = build
      build = function(...)
        local rows = stock(...)
        rawget(_G, "CoDxRowsRun")(name, rows, ...)
        return rows
      end
    end
    return original(list, controller, name, build, ...)
  end
end

pcall(function()
  local helpers = rawget(_G, "DataSourceHelpers")
  if type(helpers) ~= "table" then
    return
  end
  local current = rawget(helpers, "ListSetup")
  if type(current) ~= "function" or current == rawget(_G, "CoDxListSetup") then
    return
  end
  local wrapper = function(name, build, ...)
    if type(name) == "string" and type(build) == "function" then
      local stock = build
      build = function(...)
        local rows = stock(...)
        if type(list_hooks()[name]) == "function" then
          rawget(_G, "CoDxRowsRun")(name, rows, ...)
        end
        return rows
      end
    end
    return current(name, build, ...)
  end
  rawset(_G, "CoDxListSetup", wrapper)
  rawset(helpers, "ListSetup", wrapper)
end)

local function list_hooks_ensure()
  prepare_layer("rows", list_hooks_wrap)
end

local function menu_redirect(opener, from, to)
  local all = rawget(_G, "CoDxMenuRedirects")
  if type(all) ~= "table" then
    all = {}
    rawset(_G, "CoDxMenuRedirects", all)
  end
  if all[opener] == nil then
    all[opener] = {}
  end
  all[opener][from] = to
end

local function menu_block(opener, name, check)
  local blocks = rawget(_G, "CoDxMenuBlocks")
  if type(blocks) ~= "table" then
    blocks = {}
    rawset(_G, "CoDxMenuBlocks", blocks)
  end
  if blocks[opener] == nil then
    blocks[opener] = {}
  end
  blocks[opener][name] = check
  local all = rawget(_G, "CoDxMenuRedirects")
  if type(all) ~= "table" then
    all = {}
    rawset(_G, "CoDxMenuRedirects", all)
  end
  if all[opener] == nil then
    all[opener] = {}
  end
end

local function menu_blocked(opener, menu, menuName, ...)
  local blocks = rawget(_G, "CoDxMenuBlocks")
  local checks = type(blocks) == "table" and blocks[opener] or nil
  local check = type(checks) == "table" and checks[menuName] or nil
  if type(check) ~= "function" then
    return false
  end
  local ok, stop = pcall(check, menu, ...)
  return ok and stop == true
end

local function menu_redirects_ensure()
  local all = rawget(_G, "CoDxMenuRedirects")
  if type(all) ~= "table" then
    return
  end
  for opener, names in pairs(all) do
    local current = rawget(_G, opener)
    local marker = "CoDxRedirect" .. opener
    if type(current) == "function" and not wrapper_present(current, "redirect") then
      local original = current
      local wrapper = function(menu, menuName, ...)
        if menu_blocked(opener, menu, menuName, ...) then
          return nil
        end
        local target = names[menuName]
        if target ~= nil then
          local live = rawget(_G, "LUI")
          local menus = type(live) == "table" and live.createMenu or nil
          if type(menus) == "table" and menus[target] ~= nil then
            menuName = target
          end
        end
        return original(menu, menuName, ...)
      end
      wrapper_mark(wrapper, "redirect", original)
      rawset(_G, marker, wrapper)
      rawset(_G, opener, wrapper)
    end
  end
end
