do
  local function link_text(row, text, key, apply)
    text:linkToElementModel(row, key, true, function(model)
      local value = Engine.GetModelValue(model)
      if value ~= nil then
        apply(value)
      end
    end)
  end

  local function filter_column(parent, left, right)
    local text = LUI.UIText.new()
    text:setLeftRight(true, false, left, right)
    text:setTopBottom(true, false, 5, Lobby.filter_height - 3)
    text:setTTF(Lobby.font)
    text:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
    text:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_TOP)
    parent:addElement(text)
    return text
  end

  function Lobby.build_filter_row_class()
    try_require("ui.uieditor.widgets.Lobby.Common.FE_FocusBarContainer")
    local bar_class = rawget(cod, "FE_FocusBarContainer")
    cod.CodxFilterRow = InheritFrom(LUI.UIElement)
    cod.CodxFilterRow.new = function(menu, controller)
      local self = LUI.UIElement.new()
      if PreLoadFunc then
        PreLoadFunc(self, controller)
      end
      self:setUseStencil(false)
      self:setClass(cod.CodxFilterRow)
      self.id = "CodxFilterRow"
      self.soundSet = "default"
      self:setLeftRight(true, false, 0, Lobby.filter_width)
      self:setTopBottom(true, false, 0, Lobby.filter_height)
      self:makeFocusable()
      self.onlyChildrenFocusable = false
      self.anyChildUsesUpdateState = true
      self.filterKind = nil

      local background = LUI.UIImage.new()
      background:setLeftRight(true, true, 0, 0)
      background:setTopBottom(true, true, 0, 0)
      background:setRGB(0.12, 0.12, 0.12)
      background:setAlpha(0.85)
      self:addElement(background)
      self.background = background

      local bar_bottom = nil
      local bar_top = nil
      if type(bar_class) == "table" and bar_class.new ~= nil then
        bar_bottom = bar_class.new(menu, controller)
        bar_bottom:setLeftRight(true, true, -2, 2)
        bar_bottom:setTopBottom(false, true, -1, 3)
        bar_bottom:setAlpha(0)
        bar_bottom:setZoom(1)
        self:addElement(bar_bottom)
        bar_top = bar_class.new(menu, controller)
        bar_top:setLeftRight(true, true, -2, 2)
        bar_top:setTopBottom(true, false, -2, 2)
        bar_top:setAlpha(0)
        bar_top:setZoom(1)
        self:addElement(bar_top)
      end

      local name = filter_column(self, 20, 240)
      local value = filter_column(self, 250, Lobby.filter_width - 20)
      name:setRGB(0.85, 0.85, 0.85)

      link_text(self, name, "name", function(text)
        name:setText(tostring(text))
      end)
      link_text(self, value, "value", function(text)
        local shown = tostring(text)
        value:setText(shown)
        if shown == Engine.Localize("CODX_ANY") then
          value:setRGB(0.85, 0.85, 0.85)
        else
          value:setRGB(1, 0.8, 0.2)
        end
      end)
      link_text(self, self, "kind", function(text)
        self.filterKind = tostring(text)
      end)

      self.clipsPerState = {
        DefaultState = {
          DefaultClip = function()
            self:setupElementClipCounter(bar_bottom ~= nil and 3 or 1)
            background:completeAnimation()
            self.background:setRGB(0.12, 0.12, 0.12)
            self.clipFinished(background, {})
            if bar_bottom ~= nil then
              bar_bottom:completeAnimation()
              self.bar_bottom:setAlpha(0)
              self.clipFinished(bar_bottom, {})
              bar_top:completeAnimation()
              self.bar_top:setAlpha(0)
              self.clipFinished(bar_top, {})
            end
          end,
          Focus = function()
            self:setupElementClipCounter(bar_bottom ~= nil and 3 or 1)
            background:completeAnimation()
            self.background:setRGB(0.3, 0.2, 0.1)
            self.clipFinished(background, {})
            if bar_bottom ~= nil then
              bar_bottom:completeAnimation()
              self.bar_bottom:setAlpha(1)
              self.clipFinished(bar_bottom, {})
              bar_top:completeAnimation()
              self.bar_top:setAlpha(1)
              self.clipFinished(bar_top, {})
            end
          end,
        },
      }
      self.bar_bottom = bar_bottom
      self.bar_top = bar_top
      self.nameText = name
      self.valueText = value

      self:registerEventHandler("gain_focus", function(element, event)
        state.filterFocused = element
        return LUI.UIElement.gainFocus(element, event)
      end)

      self:setHandleMouse(true)
      self:setHandleMouseMove(true)
      self:registerEventHandler("mouseenter", function(element, event)
        element:processEvent({ name = "gain_focus", controller = controller })
        return true
      end)

      LUI.OverrideFunction_CallOriginalSecond(self, "close", function(element)
        if state.filterFocused == element then
          state.filterFocused = nil
        end
        element.nameText:close()
        element.valueText:close()
        element.background:close()
        if element.bar_bottom ~= nil then
          element.bar_bottom:close()
          element.bar_top:close()
        end
      end)

      if PostLoadFunc then
        PostLoadFunc(self, controller, menu)
      end

      return self
    end
  end

  Lobby.filters_source = {
    prepare = function(controller, list, filter)
      list.numElementsInList = list.vCount
      list.controller = controller
      list.codxRoot = Engine.CreateModel(Engine.GetGlobalModel(), "codxFilters")
      list.codxItems = {}
      for slot = 1, list.numElementsInList do
        local root = Engine.CreateModel(list.codxRoot, "filter_" .. slot)
        list.codxItems[slot] = Engine.CreateModel(root, "model")
      end
      state.filterList = list
    end,
    getCount = function(list)
      return #Lobby.filter_defs
    end,
    getItem = function(controller, list, index)
      local model = list.codxItems and list.codxItems[index]
      local def = Lobby.filter_defs[index]
      if model == nil or def == nil then
        return nil
      end
      Lobby.set_model(model, "name", Engine.Localize(def.title))
      Lobby.set_model(model, "kind", def.kind)
      Lobby.set_model(model, "value", Lobby.filter_value(def.kind))
      return model
    end,
    cleanup = function(list)
      if state.filterList == list then
        state.filterList = nil
      end
      list.codxItems = nil
      list.codxRoot = nil
    end,
  }
end
