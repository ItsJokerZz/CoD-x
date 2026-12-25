do
  local function gametype_text(kind)
    local key = Lobby.gametype_keys[kind]
    if key ~= nil then
      local text = CoDxText(key)
      if text ~= key then
        return text
      end
    end
    local shared = rawget(_G, "CoDShared")
    if type(shared) == "table" and shared.gametypesStructTable ~= nil then
      local ok, found = pcall(engine.StructTableLookupString, shared.gametypesStructTable, "name", kind, "name_ref_caps")
      if ok and type(found) == "string" and found ~= "" then
        local text = CoDxText(found)
        if text ~= found then
          return text
        end
      end
    end
    local display = rawget(_G, "GetGameTypeDisplayString")
    if type(display) == "function" and display ~= Lobby.mode_stand_in then
      local ok, found = pcall(display, kind)
      if ok and type(found) == "string" and found ~= "" then
        return CoDxText(found)
      end
    end
    return nil
  end

  function Lobby.mode_name(kind)
    if Lobby.names[kind] ~= nil then
      return Lobby.names[kind]
    end
    local base = kind
    if #kind > 2 and Lobby.gametype_keys[kind] == nil then
      if string.sub(kind, 1, 2) == "hc" and Lobby.gametype_keys[string.sub(kind, 3)] ~= nil then
        base = string.sub(kind, 3)
      elseif string.sub(kind, -2) == "hc" and Lobby.gametype_keys[string.sub(kind, 1, #kind - 2)] ~= nil then
        base = string.sub(kind, 1, #kind - 2)
      end
    end
    local result = gametype_text(base) or kind
    if base ~= kind then
      result = CoDxText("GROUPS_HARDCORE_CAPS") .. " " .. result
    end
    Lobby.names[kind] = string.upper(result)
    return Lobby.names[kind]
  end

  local stock_maps = {}
  for _, id in ipairs({
    "mp_aerospace", "mp_apartments", "mp_arena", "mp_banzai",
    "mp_biodome", "mp_chinatown", "mp_city", "mp_conduit",
    "mp_crucible", "mp_cryogen", "mp_ethiopia", "mp_freerun_01",
    "mp_freerun_02", "mp_freerun_03", "mp_freerun_04", "mp_havoc",
    "mp_hunted", "mp_infection", "mp_kung_fu", "mp_metro",
    "mp_miniature", "mp_nuketown_x", "mp_redwood", "mp_redwood_ice",
    "mp_rise", "mp_rome", "mp_ruins", "mp_sector",
    "mp_shrine", "mp_skyjacked", "mp_spire", "mp_stronghold",
    "mp_veiled", "mp_veiled_heyday", "mp_waterpark", "mp_western",
    "zm_asylum", "zm_castle", "zm_cosmodrome", "zm_factory",
    "zm_genesis", "zm_island", "zm_moon", "zm_prototype",
    "zm_stalingrad", "zm_sumpf", "zm_temple", "zm_theater",
    "zm_tomb", "zm_zod",
  }) do
    stock_maps[id] = true
  end

  function Lobby.map_name(map)
    local key = string.lower(map)
    if key == "core_frontend" then
      return string.upper(CoDxText("MENU_LOBBY"))
    end
    if stock_maps[key] then
      local info = type(cod.mapsTable) == "table" and cod.mapsTable[key] or nil
      if type(info) == "table" and type(info.mapNameCaps) == "string" and info.mapNameCaps ~= "" then
        return CoDxText(info.mapNameCaps)
      end
    end
    local plain = string.gsub(key, "^%a%a_", "")
    plain = string.gsub(plain, "_", " ")
    return string.upper(plain)
  end

  local function parse_rows(blob)
    local rows = {}
    local zombies = state.mode == Lobby.zombies_mode
    for line in string.gmatch(blob, "[^\n]+") do
      local host, ping, kind, map, clients, max, index, locked, address, owned, bots, hardcore, favorite, lan, recent, listed = string.match(line, "^(.-)\t(-?%d+)\t(.-)\t(.-)\t(-?%d+)\t(-?%d+)\t(%d+)\t(%d)\t(.-)\t(%d)\t(%d+)\t(%d)\t(%d)\t(%d)\t(%d+)\t(%d)$")
      if host ~= nil then
        local players = tonumber(clients) or 0
        local capacity = tonumber(max) or 0
        local gametype = map == "core_frontend" and CoDxText("CODX_NOT_STARTED_CAPS") or Lobby.mode_name(kind)
        local count_text = capacity > 0 and (players .. "/ " .. capacity) or tostring(players)
        if not zombies then
          count_text = count_text .. " [" .. (tonumber(bots) or 0) .. "]"
        end
        if listed ~= "1" then
          count_text = "--"
        end
        table.insert(rows, {
          host = host,
          ping = tonumber(ping) or -1,
          mapKey = map,
          kind = kind,
          bots = tonumber(bots) or 0,
          map = Lobby.map_name(map),
          mode = gametype,
          gametype = gametype,
          count = players,
          capacity = capacity,
          players = count_text,
          index = tonumber(index) or -1,
          address = address or "",
          owned = owned ~= "0",
          custom = map ~= "core_frontend" and stock_maps[string.lower(map)] == nil,
          locked = locked == "1",
          hardcore = hardcore == "1",
          fav = favorite == "1",
          lan = lan == "1",
          recent = tonumber(recent) or 0,
          listed = listed == "1",
        })
      end
    end
    return rows
  end

  local function filter_options(kind)
    if kind == "players" then
      return Lobby.player_choices
    end
    if kind == "maps" then
      return Lobby.map_choices
    end
    return Lobby.password_choices
  end

  local function row_passes(row)
    if not row.listed and state.tab ~= 3 and state.tab ~= 4 then
      return false
    end
    if state.tab == 2 and not row.lan then
      return false
    end
    if state.tab == 1 and row.lan then
      return false
    end
    if state.tab == 3 and not row.fav then
      return false
    end
    if state.tab == 4 and row.recent <= 0 then
      return false
    end
    if Lobby.filters.ping > 0 and (row.ping <= 0 or row.ping > Lobby.filters.ping) then
      return false
    end
    if Lobby.filters.players == "NOT EMPTY" and row.count <= 0 then
      return false
    end
    if Lobby.filters.players == "EMPTY" and row.count > 0 then
      return false
    end
    if Lobby.filters.players == "NOT FULL" and row.capacity > 0 and row.count >= row.capacity then
      return false
    end
    if Lobby.filters.password == "OPEN" and row.locked then
      return false
    end
    if Lobby.filters.password == "LOCKED" and not row.locked then
      return false
    end
    if Lobby.filters.maps == "STOCK" and row.custom then
      return false
    end
    if Lobby.filters.maps == "CUSTOM" and not row.custom then
      return false
    end
    return true
  end

  local function apply_filters()
    local rows = {}
    for _, row in ipairs(state.all) do
      if row_passes(row) then
        table.insert(rows, row)
      end
    end
    if state.sort ~= nil then
      table.sort(rows, state.sort)
    elseif state.tab == 4 then
      table.sort(rows, function(a, b)
        return a.recent < b.recent
      end)
    end
    state.rows = rows
  end

  function Lobby.filter_value(kind)
    if kind == "ping" then
      if Lobby.filters.ping > 0 then
        return string.format(engine.Localize("CODX_UNDER_MS"), Lobby.filters.ping)
      end
      return engine.Localize("CODX_ANY")
    end
    return engine.Localize(Lobby.choice_keys[Lobby.filters[kind]])
  end

  function Lobby.match_text()
    return string.format(engine.Localize("CODX_SERVERS_MATCH"), #state.rows, #state.all)
  end

  local function update_match()
    local menu = state.filterMenu
    if menu ~= nil and menu.matchText ~= nil then
      menu.matchText:setText(Lobby.match_text())
    end
  end

  function Lobby.read_rows()
    local parts = {}
    for index = 0, Lobby.info_chunks - 1 do
      local ok, value = pcall(engine.DvarString, nil, "codx_srv" .. index)
      parts[#parts + 1] = ok and type(value) == "string" and value or ""
    end
    local blob = table.concat(parts)
    if blob ~= state.blob then
      state.blob = blob
      state.all = parse_rows(blob)
      state.dirty = true
    end
    if not state.dirty then
      return false
    end
    state.dirty = false
    apply_filters()
    return true
  end

  function Lobby.join(index, address, controller)
    if index == nil or index < 0 then
      return
    end
    address = address or ""
    local ok, err = pcall(engine.LobbyServerListJoinServer, controller, index, address)
    if not ok then
      warn_once("join " .. tostring(err), "browser: join failed: " .. tostring(err))
    end
  end

  function Lobby.set_model(model, key, value)
    local child = Engine.CreateModel(model, key)
    if child ~= nil then
      local ok, err = pcall(Engine.SetModelValue, child, value)
      if not ok then
        warn_once("model " .. tostring(err), "browser: setting the " .. key .. " model failed: " .. tostring(err))
      end
    end
  end

  local function filters_changed()
    apply_filters()
    state.dirty = true
    update_match()
    local list = state.filterList
    if list ~= nil and list.codxItems ~= nil then
      for index, def in ipairs(Lobby.filter_defs) do
        local model = list.codxItems[index]
        if model ~= nil then
          Lobby.set_model(model, "value", Lobby.filter_value(def.kind))
        end
      end
    end
  end

  function Lobby.cycle_filter(kind)
    if kind == "ping" then
      local at = 1
      for step, value in ipairs(Lobby.ping_steps) do
        if value == Lobby.filters.ping then
          at = step
        end
      end
      Lobby.filters.ping = Lobby.ping_steps[at % #Lobby.ping_steps + 1]
    else
      local options = filter_options(kind)
      local at = 0
      for step, value in ipairs(options) do
        if value == Lobby.filters[kind] then
          at = step
        end
      end
      Lobby.filters[kind] = options[at % #options + 1]
    end
    filters_changed()
  end

  function Lobby.reset_filters()
    Lobby.filters.ping = 0
    Lobby.filters.players = "ANY"
    Lobby.filters.password = "ANY"
    Lobby.filters.maps = "ANY"
    filters_changed()
  end
end
