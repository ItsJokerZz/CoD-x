do
  function Game.progression_wrap()
    local cod = rawget(_G, "CoD")
    local options = type(cod) == "table" and rawget(cod, "GetWeaponOptionsTableForCategory") or nil
    if type(options) == "function" and options ~= rawget(_G, "CoDxWeaponOptions") then
      local wrapped = function(...)
        local live = rawget(_G, "IsLive")
        rawset(_G, "IsLive", function()
          return true
        end)
        local progression = rawget(_G, "IsProgressionEnabled")
        rawset(_G, "IsProgressionEnabled", function()
          return true
        end)
        local challenge_complete = Engine.GetChallengeCompleteForChallengeIndex
        Engine.GetChallengeCompleteForChallengeIndex = function()
          return true
        end
        local ok, result = pcall(options, ...)
        rawset(_G, "IsLive", live)
        rawset(_G, "IsProgressionEnabled", progression)
        Engine.GetChallengeCompleteForChallengeIndex = challenge_complete
        if not ok then
          error(result, 0)
        end
        return result
      end
      rawset(cod, "GetWeaponOptionsTableForCategory", wrapped)
      rawset(_G, "CoDxWeaponOptions", wrapped)
    end
    if rawget(_G, "CoDxProgression") ~= nil then
      return
    end
    local original = rawget(_G, "IsProgressionEnabled")
    if type(original) ~= "function" then
      return
    end
    rawset(_G, "CoDxProgression", true)
    rawset(_G, "IsProgressionEnabled", function(...)
      local live = rawget(_G, "IsLive")
      rawset(_G, "IsLive", function()
        return true
      end)
      local ok, result = pcall(original, ...)
      rawset(_G, "IsLive", live)
      if ok then
        return result
      end
      return false
    end)
  end

  rawset(_G, "CoDxRankLeveling", function(learn)
    local base = rawget(_G, "CoDxRankBase")
    if type(base) ~= "table" then
      base = {}
      rawset(_G, "CoDxRankBase", base)
    end
    local fresh = learn and engine.DvarString(nil, "codx_patched") == "0"
    local gained = false
    for controller = 0, 3 do
      local xp = Game.read_stat(controller, "RANKXP")
      if type(xp) == "number" then
        if learn and (fresh or base[controller] == nil) then
          base[controller] = xp
        elseif type(base[controller]) == "number" and xp > base[controller] then
          gained = true
        end
      end
    end
    return gained
  end)

  local function rank_bar_custom()
    if engine.DvarString(nil, "codx_joined_custom") ~= "1" then
      return false
    end
    if CoDxRankLeveling() or (tonumber(engine.DvarString(nil, "codx_patched")) or 0) > 0 then
      return false
    end
    return true
  end

  local function rank_bar_cheats()
    local ok, value = pcall(engine.DvarString, nil, "codx_cheated")
    return ok and value == "1"
  end

  local function rank_bar_hide(widget, menu, controller, stock_hidden)
    local bar = widget ~= nil and widget.rankProgress or nil
    if bar == nil or type(bar.mergeStateConditions) ~= "function" then
      return
    end
    bar:mergeStateConditions({
      {
        stateName = "Hidden",
        condition = function()
          local hidden = false
          if rank_bar_cheats() then
            hidden = true
          elseif engine.DvarString(nil, "codx_joined_custom") == "1" then
            hidden = rank_bar_custom() == true
          else
            hidden = stock_hidden(controller) == true
          end
          return hidden
        end,
      },
    })
    if menu ~= nil and type(menu.updateElementState) == "function" then
      menu:updateElementState(bar, { name = "model_validation", menu = menu, modelName = "XPProgressionBar.nextRank" })
    end
  end

  local function rank_bar_wrap(name, stock_hidden)
    local cod = rawget(_G, "CoD")
    local class = type(cod) == "table" and rawget(cod, name) or nil
    local make = type(class) == "table" and rawget(class, "new") or nil
    if type(make) ~= "function" or wrapper_present(make, "rank_bar") or mod_owns(name) then
      return
    end
    local wrapped = function(menu, controller, ...)
      local widget = make(menu, controller, ...)
      local done, problem = pcall(rank_bar_hide, widget, menu, controller, stock_hidden)
      if not done then
        warn_once("rank bar failed " .. name, "pause menu: the XP bar rule of " .. name .. " could not be added: " .. tostring(problem))
      end
      return widget
    end
    rawset(class, "new", wrapped)
    wrapper_mark(wrapped, "rank_bar", make)
  end

  function Game.rank_bar_install()
    rank_bar_wrap("StartMenu_GameOptions", function(controller)
      local public = rawget(_G, "IsPublicOrLeagueGame")
      return type(public) == "function" and not public(controller)
    end)
    rank_bar_wrap("StartMenu_GameOptions_ZM", function()
      local lan = rawget(_G, "IsLobbyNetworkModeLAN")
      return type(lan) == "function" and lan() == true
    end)
  end
end
