state.cookbook_patched = false

state.filter_distills = function(name, controller, items)
  if type(items) ~= "table" then
    return items
  end
  local kept = {}
  for _, item in ipairs(items) do
    local drop = false
    local models = type(item) == "table" and item.models or nil
    local props = type(item) == "table" and item.properties or nil
    local param = type(props) == "table" and props.actionParam or nil
    local text = type(models) == "table" and models.displayText or nil
    if name == "PurchaseDistillsConfirmationItemList" then
      if type(param) == "table" and param.sku ~= nil then
        for _, size in ipairs({ "x3", "x6", "x9" }) do
          if param.sku == engine.DvarInt(nil, "loot_distill_paid_" .. size .. "_cp_sku") then
            drop = true
          end
        end
      end
      if type(text) == "string" and text == engine.Localize("MPUI_PURCHASE_CODPOINTS_CAPS") then
        drop = true
      end
    end
    if not drop then
      table.insert(kept, item)
    end
  end
  return kept
end

state.wrap_cookbook = function()
  if state.cookbook_patched or mod_owns("GobbleGumCookbook_BuyDistillsListItem", "SystemOverlay_GobbleGumRecipe") then
    return
  end
  local tile = cod.GobbleGumCookbook_BuyDistillsListItem
  local overlay = cod.SystemOverlay_GobbleGumRecipe
  local utility = cod.BubbleGumBuffUtility
  if type(tile) ~= "table" or type(tile.new) ~= "function" or type(overlay) ~= "table" or type(overlay.new) ~= "function" or type(utility) ~= "table" then
    return
  end
  state.cookbook_patched = true
  local tile_new = tile.new
  tile.new = function(...)
    local widget = tile_new(...)
    pcall(state.drop_widget, widget, "MegaChewFactoryCODPointContainerSmall0")
    pcall(state.drop_widget, widget, "codPointsSaleActive")
    return widget
  end
  local overlay_new = overlay.new
  overlay.new = function(...)
    local book = state.black_market
    book.building = true
    local built, widget = pcall(overlay_new, ...)
    book.building = false
    if not built then
      error(widget, 0)
    end
    pcall(function()
      state.drop_widget(widget.StartMenuCurrencyCounts, "StartMenuCODpoints")
    end)
    pcall(function()
      widget.StartMenuCurrencyCounts:setLeftRight(true, false, 963, 1167)
    end)
    return widget
  end
  local helpers = rawget(_G, "DataSourceHelpers")
  if type(helpers) == "table" and type(helpers.ListSetup) == "function" then
    local setup = helpers.ListSetup
    helpers.ListSetup = function(name, builder, ...)
      if type(builder) == "function" and name == "PurchaseDistillsConfirmationItemList" then
        local inner = builder
        builder = function(controller, ...)
          local items = inner(controller, ...)
          local ok, filtered = pcall(state.filter_distills, name, controller, items)
          if ok and type(filtered) == "table" then
            return filtered
          end
          warn_once("distill filter " .. tostring(filtered), "cookbook: filtering " .. name .. " failed: " .. tostring(filtered))
          return items
        end
      end
      return setup(name, builder, ...)
    end
  end
  local localize = engine.Localize
  engine.Localize = function(key, ...)
    if key == "ZMUI_COOKBOOK_SPEND_COD_POINTS_OR_VIALS_FOR_DISTILLS" then
      return localize("CODX_COOKBOOK_TRADE", tostring((...)))
    end
    if key == "ZMUI_COOKBOOK_NOT_ENOUGH_COD_POINTS_TO_TRADE_DISTILLS" then
      return localize("CODX_COOKBOOK_NOT_ENOUGH", tostring((...)))
    end
    return localize(key, ...)
  end
  state.recipe_clock = function()
    local index = tonumber(engine.DvarString(nil, "codx_recipe_index")) or 0
    local remaining = tonumber(engine.DvarString(nil, "codx_recipe_wait")) or 0
    return index, remaining
  end
  engine.GetCurrentGobbleGumRecipeScheduleIndex = function()
    return (state.recipe_clock())
  end
  utility.ScheduleTimerTick = function(controller, ...)
    local ok, err = pcall(function()
      local info = utility.GetGobbleGumRecipeInfoModel(controller)
      local index_model = engine.GetModel(info, "scheduleIndex")
      local remaining_model = engine.GetModel(info, "remainingTime")
      if index_model == nil or remaining_model == nil then
        return
      end
      local index, remaining = state.recipe_clock()
      if engine.GetModelValue(index_model) ~= index then
        engine.SetModelValue(index_model, index)
      end
      local text = tostring(remaining)
      if engine.GetModelValue(remaining_model) ~= text then
        engine.SetModelValue(remaining_model, text)
      end
    end)
    if not ok then
      warn_once("recipe tick " .. tostring(err), "cookbook: the recipe timer failed: " .. tostring(err))
    end
  end
end
