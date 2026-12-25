do
  local StatsClock = Stats.StatsClock

  local StatsTargets = {
    "UI_MPLOBBYMAIN",
    "UI_MPLOBBYONLINE",
    "UI_MPLOBBYLANGAME",
    "UI_ZMLOBBYONLINE",
    "UI_ZMLOBBYLANGAME",
    "UI_CPLOBBYONLINE",
    "UI_CPLOBBYLANGAME",
    "UI_CP2LOBBYONLINE",
    "UI_CP2LOBBYLANGAME",
  }

  local function WantsStats(menuId)
    for _, name in ipairs(StatsTargets) do
      local target = LobbyData.UITargets[name]
      if target ~= nil and target.id == menuId then
        return true
      end
    end
    return false
  end

  local function AddStatsButton(controller, menuId, buttonTable)
    if type(buttonTable) ~= "table" or not WantsStats(menuId) then
      return
    end
    local button = CoD.LobbyButtons.CODX_STATS
    for _, entry in ipairs(buttonTable) do
      if entry.customId == button.customId then
        return
      end
    end

    local theater = nil
    for _, ref in ipairs({ "THEATER_ZM", "THEATER_MP", "THEATER_CP" }) do
      local lobbyButton = CoD.LobbyButtons[ref]
      if lobbyButton ~= nil then
        for index, entry in ipairs(buttonTable) do
          if entry.optionDisplay == lobbyButton.stringRef then
            theater = index
          end
        end
      end
    end

    local selected = false
    pcall(function()
      selected = CoD.LobbyMenus.History[LobbyData.GetLobbyNav()] == button.customId
    end)

    local entry = {
      optionDisplay = button.stringRef,
      action = button.action,
      param = button.param,
      customId = button.customId,
      isLargeButton = false,
      isLastButtonInGroup = false,
      disabled = false,
      selected = selected,
      isBreadcrumbNew = false,
      warning = false,
    }

    if theater ~= nil then
      if theater > 1 then
        buttonTable[theater - 1].isLastButtonInGroup = false
      end
      entry.isLastButtonInGroup = true
      table.insert(buttonTable, theater, entry)
    else
      local last = buttonTable[#buttonTable]
      if type(last) == "table" then
        last.isLastButtonInGroup = true
      end
      table.insert(buttonTable, entry)
    end
  end

  local AddButtonsForTarget = CoD.LobbyMenus.AddButtonsForTarget
  CoD.LobbyMenus.AddButtonsForTarget = function(controller, id)
    if AddButtonsForTarget == nil then
      return {}
    end
    local result = AddButtonsForTarget(controller, id)
    pcall(StatsClock.installFreshStart)
    local ok, err = pcall(AddStatsButton, controller, id, result)
    if not ok then
      Stats.Report("stats button", err)
    end
    local stripDone = rawget(_G, "CoDxStripDone") or {}
    rawset(_G, "CoDxStripDone", stripDone)
    local stripKey = tostring(controller) .. Stats.ModeTag()
    if stripDone[stripKey] == nil and Engine.DvarInt(nil, "cg_unlockall_attachments_" .. Stats.ModeTag()) == 0 then
      stripDone[stripKey] = true
      local stripped, failure = pcall(Stats.StripLockedAttachments, controller)
      if not stripped then
        Stats.Report("locked attachments", failure)
      end
    end
    return result
  end

  pcall(StatsClock.installFreshStart)
  flush()
  Engine.SetDvar("codx_stats_done", 1)
end
