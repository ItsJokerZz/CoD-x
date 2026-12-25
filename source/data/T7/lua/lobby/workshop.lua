do
  local Workshop = {
    name = "CodxWorkshop",
    item_name = "CodxWorkshopItem",
    account_page = "CodxWorkshopAccount",
    account = { state = "off", signed_in = false, confirm = false, picture = "", result = "0", text = "", name = "", hint = "" },
    button_id = "btnWorkshop",
    ask_dvar = "codx_workshop_ask",
    page_size = 30,
    slots = 45,
    ahead = 15,
    last_page = 1000,
    tick = 60,
    retry = 80,
    settings_every = 50,
    hint_width = 26,
    hint_gap = 24,
    tab_gap = 34,
    columns = 5,
    rows = 3,
    grid = { left = 64, top = 136, width = 220, height = 162, gap = 12, picture = 110 },
    tabs = {
      { kind = "all", title = "CODX_WORKSHOP_ALL_CAPS" },
      { kind = "maps", title = "MPUI_MAPS_CAPS" },
      { kind = "mods", title = "CODX_MODS_CAPS" },
      { kind = "installed", title = "CODX_WORKSHOP_INSTALLED_CAPS" },
      { kind = "downloads", title = "CODX_WORKSHOP_DOWNLOADS_CAPS" },
      { kind = "settings", title = "CODX_WORKSHOP_SETTINGS_CAPS" },
    },
    sorts = { { 9, "CODX_WORKSHOP_SORT_POPULAR" }, { 3, "CODX_WORKSHOP_SORT_TREND" }, { 1, "CODX_WORKSHOP_SORT_NEW" }, { 21, "CODX_WORKSHOP_SORT_UPDATED" }, { 0, "CODX_WORKSHOP_SORT_RATED" } },
    found_sorts = { { 12, "CODX_WORKSHOP_SORT_MATCH" }, { 9, "CODX_WORKSHOP_SORT_POPULAR" }, { 1, "CODX_WORKSHOP_SORT_NEW" }, { 21, "CODX_WORKSHOP_SORT_UPDATED" }, { 0, "CODX_WORKSHOP_SORT_RATED" } },
    account_sorts = { { 9, "CODX_WORKSHOP_SORT_POPULAR" }, { 3, "CODX_WORKSHOP_SORT_TREND" }, { 1, "CODX_WORKSHOP_SORT_NEW" }, { 21, "CODX_WORKSHOP_SORT_UPDATED" }, { 0, "CODX_WORKSHOP_SORT_RATED" }, { 100, "CODX_WORKSHOP_SORT_MINE" }, { 101, "CODX_WORKSHOP_SORT_UPLOADS" } },
    owned_filters = { "CODX_WORKSHOP_ALL_CAPS", "MPUI_MAPS_CAPS", "CODX_MODS_CAPS" },
    owned_filter = 1,
    tab = 1,
    sort = 1,
    search = "",
    total = 0,
    loaded = 0,
    next_page = 1,
    complete = false,
    asking = nil,
    resting = 0,
    pages = {},
    page_of = {},
    serial = 0,
    answered = 0,
    failed = false,
    items = {},
    installs = {},
    owned = {},
    people = {},
    ready = {},
    cards = {},
  }
  Lobby.workshop = Workshop

  function Workshop.guard(name, fn)
    return function(...)
      local ok, result = pcall(fn, ...)
      if not ok then
        warn_once("workshop " .. name .. tostring(result), "workshop: " .. name .. " failed: " .. tostring(result))
        flush()
        return nil
      end
      return result
    end
  end

  function Workshop.ask(...)
    local line = table.concat({ ... }, "\t")
    local ok, waiting = pcall(engine.DvarString, nil, Workshop.ask_dvar)
    if ok and type(waiting) == "string" and waiting ~= "" then
      line = waiting .. "\n" .. line
    end
    pcall(engine.SetDvar, Workshop.ask_dvar, line)
  end

  function Workshop.kind()
    return Workshop.tabs[Workshop.tab].kind
  end

  function Workshop.downloading()
    return Workshop.kind() == "downloads"
  end

  function Workshop.showing_installed()
    return Workshop.kind() == "installed"
  end

  function Workshop.showing_settings()
    return Workshop.kind() == "settings"
  end

  function Workshop.searching()
    return not Workshop.downloading() and not Workshop.showing_settings()
  end

  function Workshop.sort_list()
    if Workshop.search ~= "" then
      return Workshop.found_sorts
    end
    return Workshop.account.signed_in and Workshop.account_sorts or Workshop.sorts
  end

  function Workshop.ask_page(page)
    local sort = Workshop.sort_list()[Workshop.sort] or Workshop.sort_list()[1]
    Workshop.asking = page
    Workshop.ask("find", Workshop.serial, Workshop.kind(), Workshop.showing_installed() and Workshop.owned_filter - 1 or sort[1], page, Workshop.search)
  end

  function Workshop.find()
    Workshop.serial = Workshop.serial + 1
    Workshop.items = {}
    Workshop.pages = {}
    Workshop.page_of = {}
    Workshop.loaded = 0
    Workshop.next_page = 1
    Workshop.complete = false
    Workshop.resting = 0
    Workshop.failed = false
    Workshop.ask_page(1)
    Workshop.changed("new")
  end

  function Workshop.keep_page(number, items)
    local page = Workshop.pages[number]
    if page == nil then
      page = { first = Workshop.loaded + 1, count = #items }
      Workshop.pages[number] = page
      Workshop.loaded = Workshop.loaded + page.count
      Workshop.next_page = number + 1
      Workshop.complete = page.count == 0 or number >= Workshop.last_page or number * Workshop.page_size >= Workshop.total
      for index = page.first, Workshop.loaded do
        Workshop.page_of[index] = number
      end
    end
    page.here = true
    for index = 1, page.count do
      Workshop.items[page.first + index - 1] = items[index]
    end
  end

  function Workshop.drop_page(number)
    local page = Workshop.pages[number]
    if page == nil then
      return
    end
    page.here = false
    for index = page.first, page.first + page.count - 1 do
      Workshop.items[index] = nil
    end
  end

  function Workshop.page_needed(last)
    for card, alive in pairs(Workshop.cards) do
      local number = alive and Workshop.page_of[card.cardIndex or 0] or nil
      if number ~= nil and not Workshop.pages[number].here then
        return number
      end
    end
    if not Workshop.complete and last + Workshop.ahead > Workshop.loaded then
      return Workshop.next_page
    end
    return nil
  end

  function Workshop.waiting()
    return Workshop.searching() and Workshop.answered ~= Workshop.serial
  end

  function Workshop.count()
    if Workshop.showing_settings() then
      return 0
    end
    return Workshop.downloading() and #Workshop.installs or Workshop.loaded
  end

  function Workshop.at(index)
    if type(index) ~= "number" then
      return nil
    end
    if Workshop.downloading() then
      return Workshop.installs[index]
    end
    return Workshop.items[index]
  end

  function Workshop.install_of(id)
    for _, install in ipairs(Workshop.installs) do
      if install.id == id then
        return install
      end
    end
    return nil
  end

  function Workshop.split(value)
    local parts = {}
    local from = 1
    while true do
      local at = string.find(value, "\t", from, true)
      if at == nil then
        table.insert(parts, string.sub(value, from))
        return parts
      end
      table.insert(parts, string.sub(value, from, at - 1))
      from = at + 1
    end
  end

  function Workshop.state_text(id)
    local install = Workshop.install_of(id)
    if install ~= nil and install.state ~= "done" then
      if install.state == "waiting" then
        return CoDxText("CODX_WORKSHOP_QUEUED_CAPS"), "busy"
      elseif install.state == "failed" then
        return CoDxText("CODX_WORKSHOP_FAILED_CAPS"), "failed"
      elseif install.state == "stopped" then
        return CoDxText("CODX_WORKSHOP_STOPPED_CAPS"), "failed"
      elseif install.state == "loading" then
        return tostring(math.floor(install.permille / 10)) .. "%", "busy"
      elseif install.state == "checking" then
        return "100%", "busy"
      end
      return "0%", "busy"
    end
    if Workshop.owned[id] ~= nil then
      return CoDxText("CODX_WORKSHOP_INSTALLED_CAPS"), "done"
    end
    return "", nil
  end

  function Workshop.progress_text(install, both)
    if install.state == "waiting" then
      return CoDxText("CODX_WORKSHOP_QUEUED")
    elseif install.state == "looking" then
      return CoDxText("CODX_WORKSHOP_LOOKING")
    elseif install.state == "checking" then
      return CoDxText("CODX_DOWNLOAD_CHECKING")
    elseif install.state == "done" then
      return CoDxText("CODX_WORKSHOP_DONE")
    elseif install.state == "stopped" then
      return CoDxText("CODX_WORKSHOP_STOPPED")
    elseif install.state == "failed" then
      return CoDxText(install.text, install.first, install.second)
    end
    local parts = Workshop.split(install.text)
    return CoDxText(both and "CODX_WORKSHOP_PROGRESS_BOTH" or "CODX_WORKSHOP_PROGRESS", parts[1] or "", parts[2] or "", parts[3] or "", parts[5] or "")
  end

  function Workshop.fit(text, value, width)
    local shown = string.gsub(tostring(value or ""), "%^%d", "")
    text:setText(shown)
    local ok, wide = pcall(text.getTextWidth, text)
    if not ok or type(wide) ~= "number" or wide <= width then
      return
    end
    local size = string.len(shown)
    while size > 1 do
      size = math.min(size - 1, math.floor(size * width / wide))
      while size > 1 and (string.byte(shown, size + 1) or 0) >= 128 and (string.byte(shown, size + 1) or 0) < 192 do
        size = size - 1
      end
      text:setText(string.sub(shown, 1, size) .. "...")
      ok, wide = pcall(text.getTextWidth, text)
      if not ok or type(wide) ~= "number" or wide <= width then
        return
      end
    end
  end

  function Workshop.set_picture(image, key)
    local register = rawget(_G, "RegisterImage")
    if type(register) ~= "function" then
      return
    end
    image:setImage(register("codx_workshop_" .. key))
    image:setRGB(1, 1, 1)
    image:setAlpha(1)
  end

  function Workshop.label(parent, left, top, right, bottom, r, g, b)
    local text = LUI.UIText.new()
    text:setLeftRight(true, false, left, right)
    text:setTopBottom(true, false, top, bottom)
    text:setTTF(Lobby.font)
    text:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
    text:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_TOP)
    text:setRGB(r, g, b)
    text:setText("")
    parent:addElement(text)
    return text
  end

  function Workshop.box(parent, left, top, right, bottom, r, g, b, alpha)
    local image = LUI.UIImage.new()
    image:setLeftRight(true, false, left, right)
    image:setTopBottom(true, false, top, bottom)
    image:setRGB(r, g, b)
    image:setAlpha(alpha)
    parent:addElement(image)
    return image
  end

  function Workshop.icon(name)
    local icons = rawget(cod, "buttonStrings")
    return type(icons) == "table" and icons[name] or ""
  end

  function Workshop.key_hint(text, icon, key)
    local function show()
      text:setText(engine.LastInput_Gamepad() and Workshop.icon(icon) or key)
    end
    text:registerEventHandler("input_source_changed", Workshop.guard("showing a key", show))
    show()
  end

  function Workshop.badge(parent, left, top, height)
    local box = Workshop.box(parent, left, top, left + 10, top + height, 0, 0, 0, 0)
    local text = Workshop.label(parent, left + 5, top + 1, left + 200, top + height - 1, 1, 1, 1)
    return { box = box, text = text, left = left, top = top }
  end

  function Workshop.set_badge(badge, value, r, g, b, right)
    badge.text:setText(value)
    if value == "" then
      badge.box:setAlpha(0)
      return
    end
    local ok, width = pcall(badge.text.getTextWidth, badge.text)
    if not ok or type(width) ~= "number" or width <= 0 then
      width = 60
    end
    local left = right ~= nil and right - width - 10 or badge.left
    badge.box:setLeftRight(true, false, left, left + width + 10)
    badge.box:setRGB(r, g, b)
    badge.box:setAlpha(0.95)
    badge.text:setLeftRight(true, false, left + 5, left + width + 25)
    badge.right = left + width + 10
  end

  function Workshop.show_state(badge, id, right)
    local text, look = Workshop.state_text(id)
    if look == "done" then
      Workshop.set_badge(badge, text, 0.2, 0.45, 0.2, right)
    elseif look == "failed" then
      Workshop.set_badge(badge, text, 0.6, 0.12, 0.1, right)
    else
      Workshop.set_badge(badge, text, 0.75, 0.38, 0.05, right)
    end
  end

  function Workshop.show_kind(badge, item)
    if item.mod then
      Workshop.set_badge(badge, CoDxText("CODX_WORKSHOP_MOD_CAPS"), 0.4, 0.2, 0.6)
    else
      Workshop.set_badge(badge, CoDxText("CODX_WORKSHOP_MAP_CAPS"), 0.12, 0.35, 0.65)
    end
  end

  function Workshop.author(item)
    local name = Workshop.people[item.author or ""]
    return name ~= nil and CoDxText("CODX_WORKSHOP_BY", name) or ""
  end

  function Workshop.changed(how)
    if Workshop.refresh ~= nil then
      Workshop.refresh(how)
    end
  end

  function Workshop.repaint()
    if Workshop.refresh ~= nil then
      Workshop.refresh(nil)
    end
    if Workshop.refresh_item ~= nil then
      Workshop.refresh_item()
    end
    if Workshop.refresh_account ~= nil then
      Workshop.refresh_account()
    end
  end

  rawset(_G, "CoDxWorkshop", {
    Page = Workshop.guard("showing a page", function(page)
      if page.serial ~= Workshop.serial then
        return
      end
      local first = Workshop.loaded == 0
      Workshop.answered = page.serial
      Workshop.asking = nil
      Workshop.failed = page.failed and first
      if page.failed then
        Workshop.resting = Workshop.retry
        if first then
          Workshop.changed("new")
        end
        return
      end
      Workshop.total = page.total
      if page.dropped ~= nil then
        Workshop.drop_page(page.dropped)
      end
      Workshop.keep_page(page.page, page.items)
      if Workshop.searching() then
        Workshop.changed(first and "new" or "more")
      end
    end),
    Person = Workshop.guard("showing an author", function(id, name)
      Workshop.people[id] = name
      Workshop.repaint()
    end),
    Picture = Workshop.guard("showing a picture", function(key)
      Workshop.ready[key] = true
      Workshop.repaint()
    end),
    Details = Workshop.guard("showing the description", function(id, text)
      if Workshop.show_description ~= nil then
        Workshop.show_description(id, text)
      end
    end),
    Owned = Workshop.guard("marking installed items", function(owned)
      local before = Workshop.owned
      local same = true
      for id, _ in pairs(owned) do
        same = same and before[id] ~= nil
      end
      for id, _ in pairs(before) do
        if owned[id] == nil then
          same = false
          local install = Workshop.install_of(id)
          if install ~= nil and install.state == "done" then
            Workshop.ask("remove", id)
          end
        end
      end
      Workshop.owned = owned
      if not same and Workshop.menu ~= nil and Workshop.showing_installed() then
        local open = Workshop.item_menu
        if open ~= nil and Workshop.item ~= nil and before[Workshop.item.id] ~= nil and owned[Workshop.item.id] == nil then
          pcall(GoBack, open, open.codxController)
        end
        local card = Workshop.focused
        Workshop.restore = card ~= nil and card.cardIndex or nil
        Workshop.find()
      end
      Workshop.repaint()
    end),
    Installs = Workshop.guard("showing the downloads", function(installs)
      local before = #Workshop.installs
      Workshop.installs = installs
      if Workshop.downloading() and before ~= #installs then
        Workshop.changed("again")
      end
      Workshop.repaint()
    end),
    Settings = Workshop.guard("showing the settings", function(values)
      Workshop.take_settings(values)
    end),
    Account = Workshop.guard("showing the Steam account", function(account)
      Workshop.take_account(account)
    end),
  })

  pcall(engine.SetDvar, Workshop.ask_dvar, "")
end
