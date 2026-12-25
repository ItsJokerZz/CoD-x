do
  local StatsClock = Stats.StatsClock
  local TrueStats = Stats.TrueStats

  local function BuildMenu(controller)
    Stats.StatsOpened()
    StatsClock.shown = {}
    local self = CoD.Menu.NewForUIEditor("CoDxStatsMenu")
    if PreLoadFunc then
      PreLoadFunc(self, controller)
    end
    self.soundSet = "ChooseDecal"
    self:setOwner(controller)
    self:setLeftRight(true, true, 0, 0)
    self:setTopBottom(true, true, 0, 0)
    self:playSound("menu_open", controller)
    self.buttonModel = Engine.CreateModel(Engine.GetModelForController(controller), "CoDxStatsMenu.buttonPrompts")
    self.anyChildUsesUpdateState = true


    local GameSettingsBackground = CoD.GameSettings_Background.new(self, controller)
    GameSettingsBackground:setLeftRight(true, true, 0, 0)
    GameSettingsBackground:setTopBottom(true, true, 0, 0)
    GameSettingsBackground.MenuFrame.titleLabel:setText(CoDxText("CODX_STATS_SETTINGS_CAPS"))
    GameSettingsBackground.MenuFrame.cac3dTitleIntermediary0.FE3dTitleContainer0.MenuTitle.TextBox1.Label0:setText(
      CoDxText("CODX_STATS_SETTINGS_CAPS")
    )
    GameSettingsBackground.GameSettingsSelectedItemInfo.GameModeInfo:setAlpha(0)
    GameSettingsBackground.GameSettingsSelectedItemInfo.GameModeName:setAlpha(0)
    self:addElement(GameSettingsBackground)
    self.GameSettingsBackground = GameSettingsBackground

    local Options = CoD.Competitive_SettingsList.new(self, controller)
    Options:setLeftRight(true, false, 26, 741)
    Options:setTopBottom(true, false, 135, 720)
    Options.Title.DescTitle:setText(CoDxText("CODX_STATS"))
    Options.ButtonList:setVerticalCount(15)
    Options.ButtonList:setDataSource(Stats.NameFor(controller, "CoDxStatsSettings"))
    self:addElement(Options)
    self.Options = Options

    self:AddButtonCallbackFunction(self, controller, Enum.LUIButton.LUI_KEY_XBB_PSCIRCLE, nil,
      function(element, menu, controller, model)
        GoBack(self, controller)
        SetPerControllerTableProperty(controller, "disableGameSettingsOptions", nil)
        return true
      end,
      function(element, menu, controller)
        CoD.Menu.SetButtonLabel(menu, Enum.LUIButton.LUI_KEY_XBB_PSCIRCLE, "MENU_BACK")
        return true
      end,
      false)

    StatsClock.relist = false
    local squareShown = nil
    local squareTicks = 0
    local function SyncSquare(force)
      local states = Enum ~= nil and Enum.LUIButtonPromptStates or nil
      if type(states) ~= "table" or type(self.SetButtonPromptState) ~= "function" then
        return
      end
      local has = TrueStats.kept(controller)
      if not force and has == squareShown then
        return
      end
      squareShown = has
      local state = has and states.FLAG_ENABLE_PROMPTS or states.FLAG_DISABLE_PROMPTS
      if state ~= nil then
        pcall(self.SetButtonPromptState, self, Enum.LUIButton.LUI_KEY_XBX_PSSQUARE, state)
      end
    end
    StatsClock.syncSquare = SyncSquare
    if LUI.UITimer ~= nil and type(LUI.UITimer.newElementTimer) == "function" then
      self:addElement(LUI.UITimer.newElementTimer(100, false, function()
        squareTicks = squareTicks + 1
        if squareTicks == 1 or squareTicks % 3 == 0 then
          SyncSquare(false)
        end
        if StatsClock.relistAt ~= nil and squareTicks >= StatsClock.relistAt then
          StatsClock.relistAt = nil
          Stats.StatsOpened()
          StatsClock.relist = true
        end
        if not StatsClock.relist then
          return
        end
        StatsClock.relist = false
        local ok, err = pcall(function()
          self.Options.ButtonList:updateDataSource(false, false)
        end)
        if not ok then
          Stats.Report("the list could not be refreshed", err)
        end
      end))
    end

    self:AddButtonCallbackFunction(self, controller, Enum.LUIButton.LUI_KEY_XBX_PSSQUARE, "R",
      function(element, menu, controller, model)
        pcall(StatsClock.allOff, controller)
        StatsClock.relistAt = squareTicks + 8
        if not TrueStats.kept(controller) then
          pcall(StatsClock.slotsOff, controller)
          Stats.StatsOpened()
          pcall(function()
            self.Options.ButtonList:updateDataSource()
          end)
          return true
        end
        TrueStats.restore(controller)
        pcall(StatsClock.slotsOff, controller)
        Stats.StatsOpened()
        SyncSquare(true)
        pcall(function()
          self.Options.ButtonList:updateDataSource()
        end)
        return true
      end,
      function(element, menu, controller)
        CoD.Menu.SetButtonLabel(menu, Enum.LUIButton.LUI_KEY_XBX_PSSQUARE, "CODX_STATS_REAL_RESTORE")
        SyncSquare(true)
        return true
      end,
      false)

    GameSettingsBackground.MenuFrame:setModel(self.buttonModel, controller)
    Options.id = "Options"

    self:processEvent({
      name = "menu_loaded",
      controller = controller,
    })
    self:processEvent({
      name = "update_state",
      menu = self,
    })
    self.Options:processEvent({
      name = "gain_focus",
      controller = controller,
    })

    LUI.OverrideFunction_CallOriginalSecond(self, "close", function(element)
      element.GameSettingsBackground:close()
      element.Options:close()
      Engine.UnsubscribeAndFreeModel(Engine.GetModel(Engine.GetModelForController(controller), "CoDxStatsMenu.buttonPrompts"))
    end)

    if PostLoadFunc then
      PostLoadFunc(self, controller)
    end

    return self
  end

  LUI.createMenu.CoDxStatsMenu = function(controller)
    local ok, result = pcall(BuildMenu, controller)
    if ok then
      return result
    end
    Stats.Report("stats menu", result)
    local fallback = CoD.Menu.NewForUIEditor("CoDxStatsMenu")
    fallback:setOwner(controller)
    fallback:AddButtonCallbackFunction(fallback, controller, Enum.LUIButton.LUI_KEY_XBB_PSCIRCLE, nil,
      function(element, menu, controller, model)
        GoBack(fallback, controller)
        SetPerControllerTableProperty(controller, "disableGameSettingsOptions", nil)
        return true
      end,
      function(element, menu, controller)
        CoD.Menu.SetButtonLabel(menu, Enum.LUIButton.LUI_KEY_XBB_PSCIRCLE, "MENU_BACK")
        return true
      end,
      false)
    return fallback
  end

  CoD.LobbyButtons.CODX_STATS = {
    stringRef = "CODX_STATS_CAPS",
    action = function(self, element, controller, param, menu)
      SetPerControllerTableProperty(controller, "disableGameSettingsOptions", true)
      OpenPopup(menu, "CoDxStatsMenu", controller)
    end,
    customId = "btnCoDxStats",
  }
end
