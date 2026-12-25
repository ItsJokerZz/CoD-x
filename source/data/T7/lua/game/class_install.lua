function Game.class_edit_install()
  if mod_owns("ChooseClass", "CustomClass", "ChooseClass_InGame") then
    return
  end
  Game.class_edit_openers()
  Game.class_edit_lookups()
  Game.class_edit_rows_install()
  Game.class_edit_categories()
  Game.class_edit_attributes()
  Game.class_edit_rotate()
  local lui = rawget(_G, "LUI")
  local create = type(lui) == "table" and rawget(lui, "createMenu") or nil
  local make = type(create) == "table" and rawget(create, "ChooseClass_InGame") or nil
  if type(make) ~= "function" or rawget(_G, "CoDxClassEditMenu") == make then
    return
  end
  local stock = make
  local wrapper = function(controller, ...)
    pcall(function()
      local prompts = Engine.CreateModel(Engine.GetModelForController(controller), "ChooseClass_InGame.buttonPrompts")
      for _, key in ipairs({ Enum.LUIButton.LUI_KEY_XBX_PSSQUARE, Enum.LUIButton.LUI_KEY_START }) do
        Engine.CreateModel(prompts, tostring(key))
        Engine.CreateModel(prompts, key .. ".Label")
      end
    end)
    local menu = stock(controller, ...)
    if menu ~= nil then
      local ok, failure = pcall(Game.class_edit_attach, menu, controller)
      if not ok then
        warn_once("class edit attach " .. tostring(failure), "class edit: the Edit Class button could not be added: " .. tostring(failure))
      end
    end
    return menu
  end
  rawset(_G, "CoDxClassEditMenu", wrapper)
  rawset(create, "ChooseClass_InGame", wrapper)
end
