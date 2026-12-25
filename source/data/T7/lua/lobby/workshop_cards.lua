do
  local Workshop = Lobby.workshop
  local grid = Workshop.grid

  local function paint(card)
    local item = Workshop.at(card.cardIndex)
    if item == nil then
      local coming = type(card.cardIndex) == "number" and card.cardIndex <= Workshop.count()
      card:setAlpha(coming and 1 or 0)
      if coming then
        card.shownTitle = nil
        card.shownFirst = nil
        card.picture:setAlpha(0)
        card.track:setAlpha(0)
        card.fill:setAlpha(0)
        card.title:setText("")
        card.first:setText("")
        card.second:setText("")
        Workshop.set_badge(card.kind, "")
        Workshop.set_badge(card.state, "")
      end
      return
    end
    card:setAlpha(1)
    Workshop.set_picture(card.picture, item.id)
    Workshop.show_kind(card.kind, item)
    if card.shownTitle ~= item.title then
      card.shownTitle = item.title
      Workshop.fit(card.title, item.title, grid.width - 12)
    end
    local loading = Workshop.downloading()
    local install = loading and item or nil
    local first = loading and Workshop.progress_text(install) or Workshop.author(item)
    if card.shownFirst ~= first then
      card.shownFirst = first
      Workshop.fit(card.first, first, grid.width - 12)
    end
    card.second:setText((loading or item.unknown) and "" or CoDxText("CODX_WORKSHOP_SUBSCRIBERS", item.subscribers) .. "   " .. item.size)
    Workshop.show_state(card.state, item.id, grid.width - 6)
    local busy = install ~= nil and (install.state == "loading" or install.state == "checking" or install.state == "looking")
    card.track:setAlpha(busy and 0.25 or 0)
    card.fill:setAlpha(busy and 1 or 0)
    card.fill:setLeftRight(true, false, 6, 6 + (grid.width - 12) * (busy and install.permille or 0) / 1000)
  end
  Workshop.paint_card = Workshop.guard("drawing a card", paint)

  function Workshop.build_card_class()
    cod.CodxWorkshopCard = InheritFrom(LUI.UIElement)
    cod.CodxWorkshopCard.new = function(menu, controller)
      local box = Workshop.box
      local self = LUI.UIElement.new()
      if PreLoadFunc then
        PreLoadFunc(self, controller)
      end
      self:setUseStencil(false)
      self:setClass(cod.CodxWorkshopCard)
      self.id = "CodxWorkshopCard"
      self.soundSet = "default"
      self:setLeftRight(true, false, 0, grid.width)
      self:setTopBottom(true, false, 0, grid.height)
      self:makeFocusable()
      self.onlyChildrenFocusable = false
      self.anyChildUsesUpdateState = true

      local border = box(self, -3, -3, grid.width + 3, grid.height + 3, 1, 0.5, 0.15, 0)
      local background = box(self, 0, 0, grid.width, grid.height, 0.13, 0.13, 0.14, 1)
      self.border = border
      self.background = background
      self.picture = box(self, 0, 0, grid.width, grid.picture, 0.09, 0.09, 0.1, 1)
      self.kind = Workshop.badge(self, 6, 6, 18)
      self.state = Workshop.badge(self, 6, 6, 18)
      self.title = Workshop.label(self, 6, grid.picture + 4, grid.width + 300, grid.picture + 22, 1, 1, 1)
      self.first = Workshop.label(self, 6, grid.picture + 22, grid.width + 300, grid.picture + 36, 0.65, 0.65, 0.65)
      self.second = Workshop.label(self, 6, grid.picture + 36, grid.width + 300, grid.picture + 50, 0.65, 0.65, 0.65)
      self.track = box(self, 6, grid.picture + 41, grid.width - 6, grid.picture + 46, 1, 1, 1, 0)
      self.fill = box(self, 6, grid.picture + 41, 6, grid.picture + 46, 1, 0.5, 0.15, 0)

      self:linkToElementModel(self, "index", true, function(model)
        local index = Engine.GetModelValue(model)
        if type(index) == "number" then
          self.cardIndex = index
          Workshop.paint_card(self)
        end
      end)

      local function look(alpha, shade)
        return function()
          self:setupElementClipCounter(1)
          border:completeAnimation()
          self.border:setAlpha(alpha)
          self.background:setRGB(shade, shade, shade)
          self.clipFinished(border, {})
        end
      end
      self.clipsPerState = { DefaultState = { DefaultClip = look(0, 0.13), Focus = look(1, 0.2) } }

      self:registerEventHandler("gain_focus", function(element, event)
        Workshop.focused = element
        local result = LUI.UIElement.gainFocus(element, event)
        Workshop.prompts()
        return result
      end)

      self:setHandleMouse(true)
      self:setHandleMouseMove(true)
      self:registerEventHandler("mouseenter", function(element, event)
        element:processEvent({ name = "gain_focus", controller = controller })
        return true
      end)

      Workshop.cards[self] = true
      LUI.OverrideFunction_CallOriginalSecond(self, "close", function(element)
        Workshop.cards[element] = nil
        if Workshop.focused == element then
          Workshop.focused = nil
        end
      end)

      if PostLoadFunc then
        PostLoadFunc(self, controller, menu)
      end
      return self
    end
  end

  Workshop.source = {
    prepare = function(controller, list, filter)
      list.numElementsInList = Workshop.slots
      list.controller = controller
      local root = Engine.CreateModel(Engine.GetGlobalModel(), "codxWorkshop")
      list.codxItems = {}
      for slot = 1, Workshop.slots do
        list.codxItems[slot] = Engine.CreateModel(Engine.CreateModel(root, "card_" .. slot), "model")
      end
    end,
    getCount = function(list)
      return Workshop.count()
    end,
    getItem = function(controller, list, index)
      local model = list.codxItems and list.codxItems[(index - 1) % Workshop.slots + 1]
      if model == nil then
        return nil
      end
      Lobby.set_model(model, "index", index)
      return model
    end,
    cleanup = function(list)
      list.codxItems = nil
    end,
  }
end
