do
  local Workshop = Lobby.workshop
  local place = { left = 64, top = 136, picture = 350, text_left = 450, right = 1216, note_top = 610 }
  local texts = {
    working = "CODX_STEAM_WORKING",
    qr = "CODX_STEAM_QR",
    app_code = "CODX_STEAM_APP_CODE",
    app_confirm = "CODX_STEAM_APP_CONFIRM",
    email_confirm = "CODX_STEAM_EMAIL_CONFIRM",
    off = "CODX_STEAM_OFF",
    again = "CODX_STEAM_OFF",
  }

  local function press_label()
    local state = Workshop.account.state
    if state == "qr" then
      return "CODX_STEAM_USE_PASSWORD"
    elseif state == "app_code" or state == "email_code" then
      return "CODX_STEAM_TYPE_CODE"
    elseif state == "failed" or state == "off" or state == "again" then
      return "CODX_WORKSHOP_AGAIN"
    end
    return nil
  end

  local function press()
    local menu = Workshop.account_menu
    local label = press_label()
    if label == "CODX_STEAM_USE_PASSWORD" then
      menu.codxMethod = "password"
      Workshop.ask("account", "password")
    elseif label == "CODX_STEAM_TYPE_CODE" then
      Workshop.ask("account", "code")
    elseif label == "CODX_WORKSHOP_AGAIN" then
      Workshop.ask("account", menu.codxMethod)
    end
  end

  local function out_label()
    return Workshop.account.state == "on" and "CODX_STEAM_OUT" or nil
  end

  local function sign_out(menu, controller)
    if out_label() ~= nil then
      Workshop.ask("account", "out")
      GoBack(menu, controller)
    end
  end

  local function qr_label()
    local state = Workshop.account.state
    local menu = Workshop.account_menu
    if menu == nil or menu.codxMethod == "qr" or state == "working" or state == "on" or state == "qr" then
      return nil
    end
    return "CODX_STEAM_USE_QR"
  end

  local function use_qr()
    if qr_label() ~= nil then
      Workshop.account_menu.codxMethod = "qr"
      Workshop.ask("account", "qr")
    end
  end

  local function main_text(account)
    if account.state == "on" then
      return account.name ~= "" and CoDxText("CODX_STEAM_NAME", account.name) or CoDxText("CODX_STEAM_ON")
    elseif account.state == "failed" then
      return CoDxText(account.text, account.result)
    elseif account.state == "email_code" then
      return CoDxText("CODX_STEAM_EMAIL_CODE", account.hint ~= "" and account.hint or "...")
    elseif account.state == "app_code" and account.confirm then
      return CoDxText("CODX_STEAM_APP_EITHER")
    end
    return CoDxText(texts[account.state] or "CODX_STEAM_WORKING")
  end

  Workshop.refresh_account = Workshop.guard("updating the sign-in", function()
    local menu = Workshop.account_menu
    if menu == nil then
      return
    end
    local account = Workshop.account
    local picture = account.state == "qr" and Workshop.ready[account.picture] == true
    if picture then
      Workshop.set_picture(menu.codxPicture, account.picture)
    else
      menu.codxPicture:setAlpha(0)
    end
    local left = account.state == "qr" and place.text_left or place.left
    menu.codxText:setLeftRight(true, false, left, place.right)
    menu.codxMore:setLeftRight(true, false, left, place.right)
    menu.codxText:setText(main_text(account))
    local more = ""
    if account.state == "on" then
      more = CoDxText("CODX_STEAM_WHERE")
    elseif account.state ~= "failed" and account.text ~= "" then
      more = CoDxText(account.text, account.result)
    end
    menu.codxMore:setText(more)
    local keys = Enum.LUIButton
    for _, key in ipairs({ keys.LUI_KEY_XBA_PSCROSS, keys.LUI_KEY_XBX_PSSQUARE, keys.LUI_KEY_XBY_PSTRIANGLE }) do
      pcall(cod.Menu.UpdateButtonShownState, menu, menu, menu.codxController, key)
    end
  end)

  function Workshop.take_account(account)
    local before = Workshop.account.signed_in
    Workshop.account = account
    if before ~= account.signed_in and Workshop.menu ~= nil then
      if Workshop.search == "" and Workshop.sort > #Workshop.sort_list() then
        Workshop.sort = 1
      end
      if Workshop.searching() and not Workshop.showing_installed() then
        Workshop.find()
      end
    end
    Workshop.show_settings()
    Workshop.refresh_account()
  end

  function Workshop.account_value()
    local account = Workshop.account
    if account.signed_in then
      return account.name ~= "" and account.name or CoDxText("CODX_STEAM_ON")
    end
    return CoDxText(account.state == "again" and "CODX_STEAM_SIGN_IN_AGAIN" or "CODX_STEAM_OFF")
  end

  function Workshop.open_account()
    OpenPopup(Workshop.menu, Workshop.account_page, Workshop.menu.codxController)
  end

  function Workshop.create_account(controller)
    local self = Workshop.base(Workshop.account_page, controller)
    Workshop.account_menu = self
    self.codxMethod = "qr"
    Workshop.background(self, CoDxText("CODX_STEAM_ACCOUNT_CAPS"), 1)
    self:makeFocusable()
    self.codxPicture = Workshop.box(self, place.left, place.top, place.left + place.picture, place.top + place.picture, 1, 1, 1, 0)
    self.codxText = Workshop.label(self, place.left, place.top + 4, place.right, place.top + 30, 1, 1, 1)
    self.codxMore = Workshop.label(self, place.left, place.top + 104, place.right, place.top + 126, 1, 0.8, 0.2)
    Workshop.label(self, place.left, place.note_top, place.right, place.note_top + 18, 0.65, 0.65, 0.65):setText(CoDxText("CODX_STEAM_PRIVACY"))
    Workshop.frame(self, controller)

    local keys = Enum.LUIButton
    Workshop.add_button_to(self, controller, self, keys.LUI_KEY_XBA_PSCROSS, press_label, Workshop.guard("signing in", press))
    Workshop.add_button_to(self, controller, self, keys.LUI_KEY_XBX_PSSQUARE, out_label, Workshop.guard("signing out", function(who)
      sign_out(self, who or controller)
    end), "DEL")
    Workshop.add_button_to(self, controller, self, keys.LUI_KEY_XBY_PSTRIANGLE, qr_label, Workshop.guard("showing the QR code", use_qr), "F")
    Workshop.add_button_to(self, controller, self, keys.LUI_KEY_XBB_PSCIRCLE, "MENU_BACK", function(who)
      GoBack(self, who or controller)
    end)

    if self.MenuFrame ~= nil then
      self.MenuFrame:setModel(self.buttonModel, controller)
    end
    self:processEvent({ name = "menu_loaded", controller = controller })
    self:processEvent({ name = "update_state", menu = self })

    LUI.OverrideFunction_CallOriginalSecond(self, "close", function(element)
      Workshop.account_menu = nil
      Workshop.ask("account", "cancel")
      if element.MenuFrame then
        element.MenuFrame:close()
      end
      Engine.UnsubscribeAndFreeModel(Engine.GetModel(Engine.GetModelForController(controller), Workshop.account_page .. ".buttonPrompts"))
      Workshop.repaint()
    end)

    if Workshop.account.state ~= "on" then
      Workshop.ask("account", "qr")
    end
    Workshop.refresh_account()
    return self
  end
end
