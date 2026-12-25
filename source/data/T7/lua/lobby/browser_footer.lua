function state.pc_counter_update()
  local menu = state.pc
  local position_text = menu ~= nil and menu.codxPosition or nil
  local count_text = menu ~= nil and menu.codxCount or nil
  if position_text == nil or count_text == nil then
    return
  end
  local total = #state.rows
  local position = 0
  for index, row in ipairs(state.rows) do
    if row.address == Lobby.pc_focus_address then
      position = index
      break
    end
  end
  if total > 0 then
    position_text:setText(tostring(math.max(position, 1)) .. " / " .. tostring(total))
  else
    position_text:setText("")
  end
  if total == 0 and state.searching == true then
    count_text:setText(Engine.Localize("PLATFORM_RETRIEVING_SERVERS"))
  elseif total == 1 then
    count_text:setText(Engine.Localize("CODX_ONE_SERVER"))
  else
    count_text:setText(Engine.Localize("CODX_SERVER_COUNT", total))
  end
end

function state.pc_counter_make(menu)
  local function label(align, left, right)
    local text = LUI.UIText.new()
    text:setLeftRight(true, false, left, right)
    text:setTopBottom(true, false, 640, 662)
    text:setTTF("fonts/default.ttf")
    text:setAlignment(align)
    text:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_TOP)
    menu:addElement(text)
    return text
  end
  menu.codxPosition = label(Enum.LUIAlignment.LUI_ALIGNMENT_LEFT, 64, 364)
  menu.codxCount = label(Enum.LUIAlignment.LUI_ALIGNMENT_RIGHT, 464, 764)
  menu.codxCount:setRGB(1, 0.53, 0)
  local updating = menu.updatingText
  if updating ~= nil then
    local set_alpha = updating.setAlpha
    set_alpha(updating, 0)
    updating.setAlpha = function(self)
      return set_alpha(self, 0)
    end
  end
  state.pc_counter_update()
end

function state.pc_footer_order(menu)
  local found = nil
  local function walk(element, depth)
    if element == nil or found ~= nil or depth > 8 then
      return
    end
    if element.Abtn ~= nil and element.Bbtn ~= nil then
      found = element
      return
    end
    local ok, child = pcall(function() return element:getFirstChild() end)
    while ok and child ~= nil and found == nil do
      walk(child, depth + 1)
      ok, child = pcall(function() return child:getNextSibling() end)
    end
  end
  walk(menu, 0)
  if found == nil then
    warn_once("footer_order", "browser: the footer prompts were not found, Back stays after Join Game")
    return
  end
  local back = found.Bbtn
  local parent = back:getParent()
  if parent == nil or found.Abtn:getParent() ~= parent then
    return
  end
  parent:removeElement(back)
  LUI.UIElement.addElementBefore(back, found.Abtn)
end
