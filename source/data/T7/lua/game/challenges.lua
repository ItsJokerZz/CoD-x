do
  local category_sources = {
    { "ChallengesCPCategoryStats", "CP" },
    { "ChallengesMPCategoryStats", "MP" },
    { "ChallengesZMCategoryStats", "ZM" }
  }

  local near_sources = { "ChallengesCPNearCompletion", "ChallengesMPNearCompletion", "ChallengesZMNearCompletion" }

  local function near_lists(empty)
    local utility = CoD and CoD.ChallengesUtility
    local lists = type(utility) == "table" and utility.NearCompletionLists or nil
    if type(lists) ~= "table" then
      return
    end
    for index = 0, 2 do
      if empty then
        lists[index] = {}
      else
        lists[index] = nil
      end
    end
  end

  function Game.challenge_refresh()
    if engine.GetCurrentMap() ~= "core_frontend" then
      return
    end
    local state = rawget(_G, "CoDxRefresh")
    if state == nil then
      state = { runs = 0, on = {} }
      rawset(_G, "CoDxRefresh", state)
    end
    state.runs = state.runs + 1
    if state.runs % 6 ~= 1 then
      return
    end
    local sources = rawget(_G, "DataSources")
    if type(sources) ~= "table" then
      return
    end
    for controller = 0, 1 do
      local on = Game.cards_unlocked(controller)
      local combined = (Game.cards_flag(controller, "cp") and 1 or 0) + (Game.cards_flag(controller, "mp") and 2 or 0) + (Game.cards_flag(controller, "zm") and 4 or 0)
      if on or state.on[controller] ~= nil and state.on[controller] ~= combined then
        near_lists(on)
        for _, entry in ipairs(category_sources) do
          local source = sources[entry[1]]
          if type(source) == "table" and type(source.init) == "function" then
            pcall(source.init, controller)
          end
        end
        for _, name in ipairs(near_sources) do
          local source = sources[name]
          if type(source) == "table" and type(source.init) == "function" then
            pcall(source.init, controller)
          end
        end
      end
      state.on[controller] = combined
    end
  end
end
