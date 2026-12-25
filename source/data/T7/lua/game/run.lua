rawset(_G, "CoDxDefaultTab", false)
pcall(function()
  local compat = rawget(_G, "CoDxCompat")
  if type(compat) == "table" then
    compat.Step()
  end
end)
pcall(Game.quit_popup_install)
pcall(Game.pause_quit_install)
pcall(Game.class_edit_install)
pcall(Game.class_edit_tick)
pcall(Game.pause_social_install)
pcall(Game.pause_bgb_install)
pcall(Game.splitscreen_install)
pcall(list_hooks_ensure)
pcall(menu_redirects_ensure)
do
local graphics_ensure = rawget(_G, "CoDxGraphicsEnsure")
if type(graphics_ensure) == "function" then
  local ensured, ensure_error = pcall(graphics_ensure)
  if not ensured then
    warn_once("graphics ensure " .. tostring(ensure_error), "graphics: the PC graphics menu check failed: " .. tostring(ensure_error))
  end
end
end
pcall(Game.cards_install)
pcall(Game.default_emblems_install)
pcall(Game.own_card_install)
pcall(Game.cards_prime)
pcall(Game.inventory_install)
pcall(Game.black_market_install)
pcall(Game.backgrounds_install)
pcall(Game.challenge_refresh)
pcall(Game.ensure_dvars)
pcall(Game.progression_wrap)
pcall(CoDxRankLeveling, true)
pcall(Game.rank_bar_install)
pcall(Game.chat_tick)
pcall(Game.hud_console_tick)
pcall(Game.leave_credit)
pcall(Game.lobby_wanted)
pcall(Game.menus)
pcall(Game.lobby_tick)
pcall(Game.notify_guard)
pcall(Game.notify_install)
pcall(Game.cac_wrap)
do
  local live = rawget(_G, "IsLive")
  if type(live) == "function" and live ~= rawget(_G, "CoDxLive") then
    local forced = function()
      return true
    end
    rawset(_G, "CoDxLive", forced)
    rawset(_G, "IsLive", forced)
  end
  local okGum, gum = pcall(engine.DvarString, nil, "scr_firstGumFree")
  if okGum and gum ~= "1" then
    pcall(engine.SetDvar, "scr_firstGumFree", "1")
  end
end
do
  local okNow, now = pcall(engine.milliseconds)
  if okNow and type(now) == "number" and now >= (tonumber(rawget(_G, "CoDxSlotsCheckAt")) or 0) then
    rawset(_G, "CoDxSlotsCheckAt", now + 2000)
    pcall(function()
      local cod = rawget(_G, "CoD")
      local prestige = cod.PrestigeUtility.GetCurrentPLevel(0, Enum.eModes.MODE_MULTIPLAYER)
      if type(prestige) == "number" then
        if engine.DvarString(nil, "codx_plevel") ~= tostring(prestige) then
          engine.SetDvar("codx_plevel", tostring(prestige))
        end
        if prestige >= 11 and engine.DvarString(nil, "cg_unlockall_cac_slots") == "0" then
          engine.SetDvar("codx_set_cac_slots", "1")
        end
      end
    end)
  end
end
pcall(Game.return_mark)
pcall(Game.purchase_wrap)
pcall(Game.keys_due_wrap)
pcall(Game.grant_wrap)
do
local credited, credit_error = pcall(Game.match_credit)
if not credited then
  warn_once("credit " .. tostring(credit_error), "credit: adding the match to the stats failed: " .. tostring(credit_error))
end
end
pcall(flush)
