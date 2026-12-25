function Game.class_edit_load(name)
  if type(name) ~= "string" then
    return false
  end
  local lui = rawget(_G, "LUI")
  local create = type(lui) == "table" and rawget(lui, "createMenu") or nil
  local entry = Game.class_edit_modules()[string.lower(name)]
  if type(create) ~= "table" then
    return false
  end
  if name == "AttachmentCosmeticVariantSelect" and Game.class_edit_in_match() then
    local cod = rawget(_G, "CoD")
    if type(cod) == "table" and rawget(cod, "BlackMarketUtility") == nil then
      try_require("ui.T7.Utility.BlackMarketUtility")
    end
  end
  if rawget(create, name) == nil and entry ~= nil then
    local ok, failure = try_require(entry.module)
    if not ok then
      warn_once("class edit load " .. name, "class edit: " .. name .. " could not be loaded in this match: " .. tostring(failure))
      return false
    end
  end
  if entry ~= nil and entry.name == "ClassOptions" then
    for _, frame in ipairs({ "ui.uieditor.widgets.SystemOverlays.systemOverlay_Layout_ClassOptions", "ui.uieditor.widgets.SystemOverlays.systemOverlay_ClassOptionsFrame" }) do
      local loaded, failure = try_require(frame)
      if not loaded then
        warn_once("class edit frame " .. frame, "class edit: " .. frame .. " could not be loaded in this match: " .. tostring(failure))
      end
    end
  end
  if entry ~= nil then
    pcall(Game.class_edit_wrap_menu, entry.name)
  end
  return rawget(create, name) ~= nil
end

function Game.class_edit_openers()
  for _, opener in ipairs(Game.CLASS_EDIT_OPENERS) do
    local current = rawget(_G, opener)
    local marker = "CoDxClassEdit" .. opener
    if type(current) == "function" and not wrapper_present(current, "class_edit") then
      local stock = current
      local wrapper = function(owner, name, ...)
        Game.class_edit_load(name)
        if (name == "PersonalizeCharacter" or name == "ChooseShowcaseWeapon" or name == "ChooseTaunts") and Game.class_edit_in_match() then
          return nil
        end
        return stock(owner, name, ...)
      end
      wrapper_mark(wrapper, "class_edit", stock)
      rawset(_G, marker, wrapper)
      rawset(_G, opener, wrapper)
    end
  end
end
