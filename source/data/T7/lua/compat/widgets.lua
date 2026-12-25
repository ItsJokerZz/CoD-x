do
  local children = {
    buttonprompt = { "keyshortcut" },
    ChooseCharacterLoadout_ButtonFooter_BackOfCard = { "clickableButton" },
    ChooseCharacterLoadout_ButtonFooter_Personalize = { "clickableButton" },
    ChooseCharacterLoadout_CardBack_FrontOfCardFooter = { "clickableButton" },
    ChooseCharacterLoadout_CardBack_Transmission = { "audioPromptPC" },
    ChooseTaunts_TauntOptionInfo = { "clickButton" },
    CraftActionButton = { "icon" },
    CraftActionSlider = { "icon" },
    DemoControlsSpectatingBar = { "leftBumper", "rightBumper" },
    DemoPlaybackControlsButtons = { "alignment1", "alignment2", "alignment3" },
    EmblemLayerContainer = { "FETitleNumBrdr1" },
    FaceButtonThatHidesWithLabel = { "clickButton" },
    fe_FooterContainer = { "StarterPackWatermark" },
    fe_FooterContainer_NOTLobby = { "StarterPackWatermark" },
    FE_List1ButtonLarge_PH = { "DownloadingImage", "FEVialBreadcrumb", "RestrictedImage", "UpgradeImage" },
    FE_ListAdditonal = { "SplitscreenLobbyButtonPC" },
    fe_RightContainer = { "Image000", "ServerBrowserPrompt" },
    FooterButtonDoublePrompts = { "BumperButtonWithKeyMouseLeft", "BumperButtonWithKeyMouseRight" },
    FR_DpadWidget = { "RespawnButtonPromptPC", "RestartTrackButtonPromptPC" },
    LobbyMember = { "LobbyMemberMP45" },
    LobbyMemberTeamSwitcher = { "BumperButtonWithKeyMouseLeft", "BumperButtonWithKeyMouseRight" },
    MegaChewFactoryBuyDivinium = { "clickButton" },
    OptionDropdown = { "frameOutline" },
    PaintjobSelectorItem = { "UnavailableText" },
    PaintshopChoosePaintSide = { "leftButton", "rightButton" },
    PlaylistDLC1CRM = { "Keyshortcut" },
    StartMenu_Options_PC_GamepadControls = { "gamepadText", "splitscreenText" },
    StartMenu_Options_PC_Graphics_Game = { "StartMenuOptionsGraphicsColorBlindMinimapPreview0" },
    WeaponCustomizationSelect = { "XCamMouseControl" },
    WeaponPreviewPane = { "XCamMouseControl" },
    XpBarContainer = { "starterPackXPNotice" },
  }
  local rebuilt = {}

  function rebuilt.matchSettingsInfo(element, menu, controller)
    local old = element.Description
    if old == nil or old.textBox ~= nil then
      return
    end
    local class = rawget(Compat.Cod(), "verticalScrollingTextBox")
    if type(class) ~= "table" or type(class.new) ~= "function" then
      old.textBox = old
      return
    end
    local box = class.new(menu, controller)
    box:setLeftRight(true, false, 4, 465)
    box:setTopBottom(true, false, 383, 563)
    box.textBox:setTTF("fonts/RefrigeratorDeluxe-Regular.ttf")
    box.textBox:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
    box:linkToElementModel(element, "description", true, function(model)
      local value = Engine.GetModelValue(model)
      if value then
        box.textBox:setText(Engine.Localize(value))
      end
    end)
    element:addElement(box)
    old:setAlpha(0)
    element.Description = box
  end

  for name, _ in pairs(rebuilt) do
    if children[name] == nil then
      children[name] = {}
    end
  end

  local function Placeholder(widget, name)
    local lui = rawget(_G, "LUI")
    local holder = lui.UIElement.new()
    holder:setAlpha(0)
    local label = lui.UIText.new()
    label:setAlpha(0)
    holder:addElement(label)
    holder.label = label
    widget:addElement(holder)
    widget[name] = holder
  end

  Compat.Add("PC widgets", function()
    local cod = Compat.Cod()
    if cod == nil or type(rawget(_G, "LUI")) ~= "table" then
      return false
    end
    for name, missing in pairs(children) do
      local widget = rawget(cod, name)
      local make = type(widget) == "table" and rawget(widget, "new") or nil
      if type(make) == "function" and not wrapper_present(make, "compat") then
        local built = function(...)
          local element = make(...)
          if element ~= nil then
            if rebuilt[name] ~= nil then
              pcall(rebuilt[name], element, ...)
            end
            for i = 1, #missing do
              local ok, have = pcall(function()
                return element[missing[i]]
              end)
              if ok and have == nil then
                pcall(Placeholder, element, missing[i])
              end
            end
          end
          return element
        end
        rawset(widget, "new", built)
        wrapper_mark(built, "compat", make)
      end
    end
    return false
  end)

  local methods = {
    UIElement = { "setAlpha", "setRGB", "setScale", "setXRot", "setYRot", "setZRot", "setImage", "setTTF", "setupReticle", "setLeftRight", "setTopBottom", "setMaterial",
      "setPriority", "setZoom", "setText" },
    UIText = { "setText", "setTTF", "setRGB", "setAlpha", "setScale" },
    UIImage = { "setImage", "setMaterial", "setRGB", "setAlpha", "setScale" },
  }
  local copied = {}

  Compat.Add("widget functions", function()
    local lui = rawget(_G, "LUI")
    if type(lui) ~= "table" then
      return false
    end
    local waiting = false
    for class, names in pairs(methods) do
      local holder = rawget(lui, class)
      if not copied[class] then
        if type(holder) == "table" and type(rawget(holder, "new")) == "function" then
          copied[class] = true
          local ok, probe = pcall(holder.new)
          if ok and probe ~= nil then
            for i = 1, #names do
              local found, fn = pcall(function()
                return probe[names[i]]
              end)
              if found and type(fn) == "function" and rawget(holder, names[i]) == nil then
                rawset(holder, names[i], fn)
              end
            end
          end
        else
          waiting = true
        end
      end
    end
    return not waiting
  end)

  Compat.Add("mouse icons", function()
    local lui = rawget(_G, "LUI")
    local holder = type(lui) == "table" and rawget(lui, "UIText") or nil
    local write = type(holder) == "table" and rawget(holder, "setText") or nil
    if type(write) ~= "function" then
      return false
    end
    rawset(holder, "setText", function(element, text, ...)
      if type(text) == "string" and string.find(text, "^BBUTTON_MOUSE_", 1, true) ~= nil then
        text = string.gsub(text, "%^BBUTTON_MOUSE_%w+%^ *", "")
      end
      return write(element, text, ...)
    end)
    return true
  end)
end
