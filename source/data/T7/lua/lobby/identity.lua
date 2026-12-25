do
  function Lobby.refresh_globals()
    engine = rawget(_G, "Engine") or engine
    cod = rawget(_G, "CoD") or cod
    lui = rawget(_G, "LUI") or lui
    sources = rawget(_G, "DataSources") or sources
  end

  function Lobby.buttons_lost()
    if type(cod) ~= "table" or type(cod.LobbyButtons) ~= "table" then
      return false
    end
    for key, _value in pairs(Lobby.buttons) do
      local button = cod.LobbyButtons[key]
      if type(button) == "table" and button.codx ~= true then
        return true
      end
    end
    return false
  end

  local watched = {
    "CallingCardsIdentity.GetPublicProfileComplete",
    "CallingCardsIdentity.DataDownloaded"
  }

  function Lobby.complete_identity()
    for controller = 0, 3 do
      pcall(function()
        local root = engine.GetModelForController(controller)
        if root == nil then
          return
        end
        for _, name in ipairs(watched) do
          local model = engine.CreateModel(root, name)
          if model ~= nil and engine.GetModelValue(model) ~= 1 then
            engine.SetModelValue(model, 1)
          end
        end
      end)
    end
  end
end
