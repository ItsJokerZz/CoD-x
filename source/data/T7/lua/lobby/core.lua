if rawget(_G, "CoDxLobby") ~= nil then
  return
end

local engine = rawget(_G, "Engine")
local cod = rawget(_G, "CoD")
local lui = rawget(_G, "LUI")
local sources = rawget(_G, "DataSources")

if engine == nil or type(cod) ~= "table" or type(cod.LobbyButtons) ~= "table" then
  return
end

if type(lui) ~= "table" or type(lui.createMenu) ~= "table" or type(sources) ~= "table" then
  return
end

if engine.GetCurrentMap == nil or engine.GetCurrentMap() ~= "core_frontend" then
  return
end

local Lobby = {}

function Lobby.ui_targets()
  local data = rawget(_G, "LobbyData")
  local targets = type(data) == "table" and data.UITargets or nil
  if type(targets) ~= "table" then
    return {}
  end
  return rawget(targets, "_originalTable") or targets
end

Lobby.label = "MENU_SERVER_BROWSER_CAPS"
Lobby.info_chunks = 64
Lobby.font = "fonts/RefrigeratorDeluxe-Regular.ttf"

local enum = rawget(_G, "Enum")
local main_modes = type(enum) == "table" and type(enum.LobbyMainMode) == "table" and enum.LobbyMainMode or {}
local multiplayer_mode = main_modes.LOBBY_MAINMODE_MP or 1
Lobby.zombies_mode = main_modes.LOBBY_MAINMODE_ZM or 2

Lobby.buttons = {
  MP_FIND_MATCH = multiplayer_mode,
  ZM_FIND_MATCH = Lobby.zombies_mode,
}

Lobby.gametype_keys = {
  tdm = "MPUI_TDM_CAPS",
  dm = "MPUI_DM_CAPS",
  dom = "MPUI_DOM_CAPS",
  sd = "MPUI_SD_CAPS",
  dem = "MPUI_DEM_CAPS",
  ctf = "MPUI_CTF_CAPS",
  koth = "MPUI_KOTH_CAPS",
  conf = "MPUI_CONF_CAPS",
  ball = "MPUI_BALL_CAPS",
  escort = "MPUI_ESCORT_CAPS",
  clean = "MPUI_CLEAN_CAPS",
  gun = "MPUI_GUN_CAPS",
  sas = "MPUI_SAS_CAPS",
  snipers = "MPUI_SNIPERONLY_CAPS",
  prop = "MPUI_PH_CAPS",
  infect = "MPUI_INFECT_CAPS",
  fr = "MENU_FREERUN_CAPS",
  freerun = "MENU_FREERUN_CAPS",
}

Lobby.names = {}
local state = { rows = {}, all = {}, blob = nil, dirty = true, list = nil, menu = nil, mode = multiplayer_mode, asked = 0, tab = 1, detail = nil, detail_raw = nil, wanted = nil, panel_map = nil, controller = 0, searching = false, details = {}, sort = nil, sort_type = nil, pc = nil }
Lobby.filters = { ping = 0, players = "ANY", password = "ANY", maps = "ANY" }
Lobby.ping_steps = { 0, 50, 100, 150, 200 }
Lobby.player_choices = { "ANY", "NOT EMPTY", "NOT FULL", "EMPTY" }
Lobby.password_choices = { "ANY", "OPEN", "LOCKED" }
Lobby.map_choices = { "ANY", "STOCK", "CUSTOM" }
Lobby.filter_menu_name = "CodxServerFilters"
Lobby.filter_width = 640
Lobby.filter_height = 34
Lobby.filter_gap = 6
Lobby.filter_left = 320
Lobby.filter_top = 220
Lobby.filter_defs = {
  { kind = "ping", title = "CODX_PING" },
  { kind = "players", title = "CODX_PLAYERS" },
  { kind = "password", title = "CODX_PASSWORD" },
  { kind = "maps", title = "MPUI_MAPS_CAPS" },
}
Lobby.choice_keys = {
  ["ANY"] = "CODX_ANY",
  ["NOT EMPTY"] = "CODX_NOT_EMPTY",
  ["NOT FULL"] = "CODX_NOT_FULL",
  ["EMPTY"] = "CODX_EMPTY",
  ["OPEN"] = "CODX_OPEN",
  ["LOCKED"] = "CODX_LOCKED",
  ["STOCK"] = "CODX_STOCK_MAPS",
  ["CUSTOM"] = "CODX_MAPS_CUSTOM_CAPS",
}
