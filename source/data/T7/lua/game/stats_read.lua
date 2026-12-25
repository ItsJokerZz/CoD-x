function Game.read_stat(controller, name)
  local ok, value = pcall(function()
    return CoD.GetPlayerStats(controller).PlayerStatsList[name].StatValue:get()
  end)
  if ok then
    return value
  end
  return nil
end
