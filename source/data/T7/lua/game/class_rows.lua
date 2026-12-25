function Game.class_edit_rows_install()
  local cod = rawget(_G, "CoD")
  if type(cod) ~= "table" or cod.isMultiplayer ~= true or rawget(_G, "CoDxPauseLoadoutRows") then
    return
  end
  rawset(_G, "CoDxPauseLoadoutRows", true)
  local function open_loadout(name)
    return function(self, element, controller, param, menu)
      local who = type(controller) == "number" and controller or 0
      if not Game.class_edit_load(name) then
        warn_once("pause loadout missing " .. name, "pause menu: " .. name .. " is not available in this match")
        return
      end
      local overlay = rawget(_G, "OpenOverlay")
      if type(overlay) == "function" then
        overlay(menu or self, name, who)
      else
        NavigateToMenu(menu or self, name, false, who)
      end
    end
  end
  local rows = {
    { text = "MENU_SCORESTREAKS_CAPS", action = open_loadout("Scorestreaks") },
    { text = "MENU_SPECIALISTS_CAPS", action = open_loadout("ChooseCharacterLoadout") },
  }
  rawset(_G, "CoDxLoadoutRows", function()
    if not Game.class_edit_in_match() then
      return {}
    end
    local made = {}
    for _, row in ipairs(rows) do
      table.insert(made, { codxLoadoutRow = true, models = { displayText = CoDxText(row.text), action = row.action } })
    end
    return made
  end)
  prepare_layer("personalize rows", function(prepare)
    return function(list, controller, name, items, ...)
      if name == "CharacterCustomizationButtonList" and type(items) == "function" and Game.class_edit_in_match() then
        local inner = items
        items = function(...)
          local result = inner(...)
          if type(result) ~= "table" then
            return result
          end
          local kept = {}
          for _, row in ipairs(result) do
            local drop = false
            for _, part in ipairs({ row.models or {}, row.properties or {} }) do
              for _, value in pairs(part) do
                local text = type(value) == "string" and string.upper(value) or ""
                if string.find(text, "SHOWCASE", 1, true) or string.find(text, "TAUNT", 1, true) or string.find(text, "GESTURE", 1, true) then
                  drop = true
                end
              end
            end
            if not drop then
              table.insert(kept, row)
            end
          end
          if #kept == #result and #result >= 4 then
            kept = { result[1], result[2] }
          end
          return kept
        end
      end
      return prepare(list, controller, name, items, ...)
    end
  end)
  prepare_layer("pause loadout", function(prepare)
    return function(list, controller, name, items, ...)
      if name == "StartMenuGameOptions" and type(items) == "function" and Game.class_edit_in_match() then
        local inner = items
        items = function(...)
          local result = inner(...)
          if type(result) == "table" then
            for _, existing in ipairs(result) do
              if type(existing) == "table" and existing.codxLoadoutRow == true then
                return result
              end
            end
            for _, row in ipairs(rows) do
              table.insert(result, { codxLoadoutRow = true, models = { displayText = CoDxText(row.text), action = row.action } })
            end
          end
          return result
        end
      end
      return prepare(list, controller, name, items, ...)
    end
  end)
end
