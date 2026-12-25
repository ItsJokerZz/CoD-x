do
  function Game.stat_set(name, value)
    engine.ExecNow(0, "statSetByName " .. name .. " " .. tostring(math.floor(value)))
  end

  local function stat_add(stat, name, amount)
    local old = Game.read_stat(0, stat)
    if type(old) ~= "number" or amount <= 0 then
      return
    end
    Game.stat_set(name, old + amount)
  end

  local function rank_up(kind, gained)
    local plevel = Game.read_stat(0, "PLEVEL")
    local rank = Game.read_stat(0, "RANK")
    local xp = Game.read_stat(0, "RANKXP")
    if type(rank) ~= "number" or type(xp) ~= "number" or plevel == 11 or rank >= Game.rank_cap[kind] then
      return nil
    end
    local new_xp = xp + gained
    local new_rank = rank
    while new_rank < Game.rank_cap[kind] do
      local need = Game.rank_xp(kind, new_rank, 7)
      if need == nil or new_xp < need then
        break
      end
      new_rank = new_rank + 1
    end
    Game.stat_set("rankxp", new_xp)
    if new_rank ~= rank then
      Game.stat_set("rank", new_rank)
    end
    return rank, new_rank
  end

  function Game.match_credit()
    if engine.DvarString(nil, "codx_joined") ~= "1" or Game.dvar_number("codx_patched") > 0 then
      return
    end
    local map = engine.GetCurrentMap()
    if map == nil or map == "core_frontend" then
      return
    end
    local mode = engine.CurrentSessionMode()
    local kind = nil
    if mode == Enum.eModes.MODE_MULTIPLAYER then
      kind = "mp"
    elseif mode == Enum.eModes.MODE_ZOMBIES then
      kind = "zm"
    end
    if kind == nil then
      return
    end
    local count = (rawget(_G, "CoDxCreditCount") or 0) + 1
    rawset(_G, "CoDxCreditCount", count)
    if count % Game.credit_every ~= 0 then
      return
    end
    local played = Game.dvar_number("codx_played")
    local seconds = played - Game.dvar_number("codx_played_done")
    if seconds < Game.credit_min_seconds then
      return
    end
    if type(Game.read_stat(0, "TIME_PLAYED_TOTAL")) ~= "number" then
      warn_once("credit stats", "credit: the stats cannot be read in this match, nothing is credited")
      return
    end
    stat_add("TIME_PLAYED_TOTAL", "time_played_total", seconds)
    engine.SetDvar("codx_played_done", tostring(played))
    local row = Game.my_row()
    if row ~= nil then
      local done = Game.dvar_number("codx_score_done")
      if row.score ~= nil then
        if row.score < done then
          done = 0
        end
        local gained = math.floor((row.score - done) * Game.xp_per_score[kind])
        engine.SetDvar("codx_score_done", tostring(row.score))
        if row.score > done then
          stat_add("SCORE", "score", row.score - done)
        end
        if gained > 0 then
          local rank, new_rank = rank_up(kind, gained)
          if kind == "mp" and rank ~= nil and new_rank ~= nil and new_rank > rank then
            Game.token_add(0, new_rank - rank)
          end
        end
      end
      for _, pair in ipairs({ { "kills", "KILLS", "codx_kills_done" }, { "deaths", "DEATHS", "codx_deaths_done" } }) do
        local value = row[pair[1]]
        if value ~= nil then
          local done = Game.dvar_number(pair[3])
          if value < done then
            done = 0
          end
          engine.SetDvar(pair[3], tostring(value))
          if value > done then
            stat_add(pair[2], pair[1], value - done)
          end
        end
      end
    end
    engine.Exec(0, "saveStats " .. tostring(mode))
  end
end
