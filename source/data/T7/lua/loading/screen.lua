local function IsElement(value)
  local kind = type(value)
  return kind == "userdata" or kind == "table"
end

local function IntroWanted()
  local custom = rawget(_G, "CoDxLoadingMap")
  return type(custom) == "table" and custom.intro == true and custom.id == Engine.GetCurrentMap() and Loading.pictureOnly ~= custom.id
end

local function Build(create, controller, ...)
  local engine = rawget(_G, "Engine")
  local count = type(engine) == "table" and rawget(engine, "GetLobbyClientCount") or nil
  if not (type(CoD) == "table" and CoD.isZombie == true) or type(count) ~= "function" then
    return create(controller, ...)
  end
  local players = IntroWanted() and 1 or 2
  rawset(engine, "GetLobbyClientCount", function()
    return players
  end)
  local ok, menu = pcall(create, controller, ...)
  rawset(engine, "GetLobbyClientCount", count)
  if not ok then
    error(menu, 0)
  end
  return menu
end

local function IntroHold(value)
  pcall(Engine.SetDvar, "ui_useloadingmovie", value and "1" or "0")
end

local function IntroLive(value)
  pcall(Engine.SetDvar, "codx_intro_live", value and "1" or "0")
end

local function IntroSkip()
  local menu = Loading.introMenu
  local intro = Loading.intro
  Loading.introMenu = nil
  IntroLive(false)
  if menu == nil or type(intro) ~= "table" then
    return
  end
  local okParent, parent = pcall(function() return menu:getParent() end)
  if not okParent or parent == nil then
    return
  end
  if not intro.loaded then
    IntroHold(false)
  end
  pcall(Engine.Stop3DCinematic, 0)
  pcall(function()
    if Engine.IsLobbyHost(Enum.LobbyType.LOBBY_TYPE_GAME) then
      Engine.SetLoadingMovieSkippedState(true)
    end
  end)
  if intro.loaded then
    flush()
    return
  end
  Loading.pictureOnly = intro.map
  local okBuild, fresh = pcall(Build, intro.create, intro.controller, unpack(intro.args))
  Loading.pictureOnly = nil
  if not okBuild or fresh == nil then
    warn("loading screen: the picture screen of " .. tostring(intro.map) .. " could not be built: " .. tostring(fresh))
    flush()
    return
  end
  pcall(function() menu:close() end)
  parent:addElement(fresh)
  pcall(function() fresh:processEvent({ name = "start_loading" }) end)
  pcall(function() fresh:processEvent({ name = "start_spinner" }) end)
  flush()
end

local function IntroWatch(menu, create, controller, ...)
  if not IntroWanted() or not IsElement(menu) then
    IntroLive(false)
    return
  end
  local intro = { map = Engine.GetCurrentMap(), create = create, controller = controller, args = { ... }, seen = false, loaded = false }
  Loading.intro = intro
  Loading.introMenu = menu
  rawset(_G, "CoDxIntroSkip", IntroSkip)
  IntroLive(true)
  IntroHold(true)
  LUI.OverrideFunction_CallOriginalSecond(menu, "close", function(self)
    if Loading.introMenu == self then
      Loading.introMenu = nil
      IntroLive(false)
    end
  end)
  local handlers = menu.m_eventHandlers
  local shown = type(handlers) == "table" and handlers.loading_displaycontinue or nil
  menu:registerEventHandler("loading_displaycontinue", function(self, event)
    intro.loaded = true
    flush()
    if type(shown) == "function" then
      return shown(self, event)
    end
  end)
  local timer = LUI.UITimer.new(250, "codx_intro_check", false, menu)
  menu:addElement(timer)
  menu:registerEventHandler("codx_intro_check", function(self)
    if Loading.introMenu ~= self or intro.loaded then
      return
    end
    intro.checks = (intro.checks or 0) + 1
    local ok, playing = pcall(Engine.IsCinematicPlaying)
    if ok and playing then
      intro.seen = true
    elseif (ok and intro.seen) or intro.checks >= 16 then
      IntroSkip()
    end
  end)
end

local function Wrap(create)
  local wrapper = function(controller, ...)
    local menu = Build(create, controller, ...)
    if menu ~= nil then
      if Loading.pictureOnly == nil then
        local watched, why = pcall(IntroWatch, menu, create, controller, ...)
        if not watched then
          IntroLive(false)
          warn("loading screen: watching the intro movie failed: " .. tostring(why))
        end
      end
      flush()
    end
    return menu
  end
  Loading.wrapper = wrapper
  return wrapper
end

local function Watch(menus)
  local hook = function(menuTable, key, value)
    if key == "Loading" and type(value) == "function" and value ~= Loading.wrapper then
      value = Wrap(value)
    end
    rawset(menuTable, key, value)
  end
  local meta = getmetatable(menus)
  if meta == nil then
    setmetatable(menus, { __newindex = hook })
  elseif type(meta) == "table" and rawget(meta, "__newindex") == nil then
    rawset(meta, "__newindex", hook)
  end
end

local function Install()
  local menus = type(LUI) == "table" and LUI.createMenu or nil
  if type(menus) ~= "table" then
    return
  end
  local current = rawget(menus, "Loading")
  if type(current) ~= "function" then
    Watch(menus)
  elseif current ~= Loading.wrapper then
    rawset(menus, "Loading", Wrap(current))
  end
end

pcall(WrapMapValue)
pcall(Install)
flush()
