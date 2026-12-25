do
  function Game.dvar_number(name)
    return tonumber(engine.DvarString(nil, name)) or 0
  end

  local function score_columns()
    local found = rawget(_G, "CoDxColumns")
    if found ~= nil then
      return found
    end
    local list = rawget(_G, "Enum") and Enum.scoreBoardColumns_e
    if list == nil then
      return {}
    end
    found = { client = list.SCOREBOARD_COLUMN_CLIENTNUM }
    local headers = {}
    for index = 1, 5 do
      local column = list["SCOREBOARD_COLUMN_" .. tostring(index)]
      local ok, header = pcall(engine.GetScoreboardColumnHeader, 0, index - 1)
      local text = ok and tostring(header) or "?"
      table.insert(headers, text)
      local lower = string.lower(text)
      if column ~= nil then
        if found.score == nil and string.find(lower, "score", 1, true) then
          found.score = column
        elseif found.kills == nil and string.find(lower, "kill", 1, true) then
          found.kills = column
        elseif found.deaths == nil and string.find(lower, "death", 1, true) then
          found.deaths = column
        end
      end
    end
    if rawget(_G, "CoDxColumnsLogged") == nil and headers[1] ~= "?" then
      rawset(_G, "CoDxColumnsLogged", true)
    end
    if found.score ~= nil or found.kills ~= nil then
      rawset(_G, "CoDxColumns", found)
    end
    return found
  end

  local function board_value(index, team, column)
    if column == nil then
      return nil
    end
    local ok, value = pcall(engine.GetScoreboardPlayerData, index, team, column)
    if ok then
      return tonumber(value)
    end
    return nil
  end

  function Game.my_row()
    local columns = score_columns()
    local mine = tonumber(engine.DvarString(nil, "codx_client"))
    if columns.client == nil or mine == nil or mine < 0 then
      return nil
    end
    for team = 0, 8 do
      local ok, count = pcall(engine.GetScoreboardTeamClientCount, team)
      if ok and type(count) == "number" then
        for index = 0, count - 1 do
          if board_value(index, team, columns.client) == mine then
            return { score = board_value(index, team, columns.score), kills = board_value(index, team, columns.kills), deaths = board_value(index, team, columns.deaths) }
          end
        end
      end
    end
    return nil
  end
end
