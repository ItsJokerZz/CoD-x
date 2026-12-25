do
  local function refresh_storage()
    pcall(function()
      engine.ForceNotifyModelSubscriptions(engine.CreateModel(engine.GetGlobalModel(), "pubstorageFilesChanged"))
    end)
  end

  local function keys_claim(controller, keys)
    local storage = Enum.StorageFileType.STORAGE_MP_STATS_ONLINE
    local buffer = engine.StorageGetBuffer(controller, storage)
    buffer.mp_loot_xp_due:set(0)
    engine.StorageWrite(controller, storage)
    local name = controller > 0 and ("codx_add_keys_p" .. tostring(controller)) or "codx_add_keys"
    engine.SetDvar(name, tostring(keys))
  end

  function Game.keys_due_wrap()
    if rawget(_G, "CoDxKeysDue") ~= nil then
      return
    end
    local original = engine.GetCryptokeysDue
    if type(original) ~= "function" then
      return
    end
    local claimed = {}
    rawset(_G, "CoDxKeysDue", true)
    rawset(engine, "GetCryptokeysDue", function(controller, ...)
      local due = original(controller, ...)
      if type(controller) ~= "number" or type(due) ~= "number" or due < 1 then
        claimed[controller] = nil
        return due
      end
      if claimed[controller] then
        return 0
      end
      local ok, err = pcall(keys_claim, controller, math.floor(due))
      if ok then
        claimed[controller] = true
        return 0
      end
      warn("keys due: claiming " .. tostring(due) .. " Cryptokeys failed: " .. tostring(err))
      return due
    end)
  end

  function Game.purchase_wrap()
    local original = engine.PurchaseItem
    if type(original) ~= "function" or original == rawget(_G, "CoDxPurchaseWrapped") then
      return
    end
    local wrapped = function(...)
      local result = original(...)
      refresh_storage()
      return result
    end
    rawset(_G, "CoDxPurchaseWrapped", wrapped)
    rawset(engine, "PurchaseItem", wrapped)
  end

  function Game.grant_wrap()
    local original = engine.ExecNow
    if type(original) ~= "function" or original == rawget(_G, "CoDxGrantWrapped") then
      return
    end
    local wrapped = function(controller, command, ...)
      local amount = nil
      if type(command) == "string" then
        amount = tonumber(string.match(command, "^statWriteMode%s+mp%s+unlocks%s+(%d+)%s*$"))
      end
      if amount == nil then
        return original(controller, command, ...)
      end
      local player = controller or 0
      local before = Game.token_count(player)
      local result = original(controller, command, ...)
      local after = Game.token_count(player)
      if before ~= nil and after ~= nil and after <= before then
        Game.token_add(player, amount)
      end
      refresh_storage()
      return result
    end
    rawset(_G, "CoDxGrantWrapped", wrapped)
    rawset(engine, "ExecNow", wrapped)
  end
end
