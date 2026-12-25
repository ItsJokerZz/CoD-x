do
  function Game.chat_natives()
    local live = rawget(_G, "Engine")
    if type(live) ~= "table" then
      return
    end
    local mine = rawget(_G, "CoDxChatNatives")
    if type(mine) ~= "table" then
      mine = {
        ChatClient_IsAvailable = function()
          return Game.chat_in_game()
        end,
        ChatClient_IsChatting = function(controller)
          return Game.chat_typing_for(controller)
        end,
        ChatClient_ShowTimestampsGet = function()
          return engine.DvarString(nil, "textchat_show_timestamps") ~= "0"
        end,
        ChatClient_ShowChannelGet = function()
          return engine.DvarString(nil, "textchat_show_channel") ~= "0"
        end,
        ChatClient_ChannelColorGet = function(controller, channel)
          return Game.chat_store().colors[tonumber(channel) or 0] or Game.chat_config.white
        end,
      }
      rawset(_G, "CoDxChatNatives", mine)
    end
    for name, fn in pairs(mine) do
      if rawget(live, name) ~= fn then
        rawset(live, name, fn)
      end
    end
  end

  local function chat_condition_wrap(name, key, decide)
    local original = rawget(_G, name)
    if type(original) ~= "function" or original == rawget(_G, key) then
      return
    end
    local wrapped = function(...)
      if Game.chat_in_game() then
        return decide(...)
      end
      return original(...)
    end
    rawset(_G, key, wrapped)
    rawset(_G, name, wrapped)
  end

  function Game.chat_conditions()
    chat_condition_wrap("ChatClientShow", "CoDxChatShow", function()
      return true
    end)
    chat_condition_wrap("ChatClientEnabled", "CoDxChatEnabled", function()
      return true
    end)
    chat_condition_wrap("ChatClientIsChatting", "CoDxChatIsChatting", function(controller)
      return Game.chat_typing_for(controller)
    end)
  end
end
