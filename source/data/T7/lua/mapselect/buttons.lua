do
  local function WrapButton(class, name)
    if type(class) ~= "table" or type(class.new) ~= "function" then
      return false
    end
    if rawget(class, "codxMarquee") ~= nil then
      return true
    end
    local new = class.new
    rawset(class, "codxMarquee", true)
    class.new = function(menu, controller, ...)
      local element = new(menu, controller, ...)
      if IsElement(element) and not mod_owns("ChangeMap", "ZMMapSelection", name) then
        Try("marquee attach", Tabs.AttachMarquee, element, element.btnDisplayText, element.btnDisplayTextStroke, Tabs.ButtonRoom, false)
        Try("lack attach", Tabs.AttachLack, element)
      end
      return element
    end
    return true
  end

  local ButtonModules = {
    { name = "List1ButtonLarge_ZM", module = "ui.uieditor.widgets.ZMInventory.ZMMapSelection.List1ButtonLarge_ZM" },
    { name = "List1Button_Playlist", module = "ui.uieditor.widgets.List1Button_Playlist" },
  }

  function Tabs.WrapButtons(load)
    for _, entry in ipairs(ButtonModules) do
      if load and rawget(CoD, entry.name) == nil and not entry.required then
        entry.required = true
        local ok, err = try_require(entry.module)
        if not ok then
          Warn("require " .. entry.name .. " failed: " .. tostring(err))
        end
      end
      WrapButton(rawget(CoD, entry.name), entry.name)
    end
  end

  function Tabs.AttachButtons(element, depth)
    if not IsElement(element) or depth > 3 or type(element.getFirstChild) ~= "function" then
      return 0
    end
    local ok, child = pcall(element.getFirstChild, element)
    local count = 0
    local found = 0
    while ok and IsElement(child) and count < 64 do
      count = count + 1
      if IsElement(child.btnDisplayText) then
        found = found + 1
        if child.btnDisplayText.codxMarquee == nil then
          Try("marquee attach", Tabs.AttachMarquee, child, child.btnDisplayText, child.btnDisplayTextStroke, Tabs.ButtonRoom, false)
        end
        Try("lack attach", Tabs.AttachLack, child)
      else
        found = found + Tabs.AttachButtons(child, depth + 1)
      end
      if type(child.getNextSibling) ~= "function" then
        break
      end
      ok, child = pcall(child.getNextSibling, child)
    end
    return found
  end
end
