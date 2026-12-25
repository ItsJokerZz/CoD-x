do
  local download = { status = nil, shown = "", popup = false, menu = "CoDxChoice",
    strip = { half = 290, top = 4, bottom = 29, text_top = 7, text_bottom = 23, bar_top = 26, priority = 900 },
    bar = { left = -218, right = 530, text_top = 246, text_bottom = 266, top = 274, bottom = 284 } }

  local function split(value)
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

  local function read(name)
    local ok, value = pcall(engine.DvarString, nil, name)
    if ok and type(value) == "string" then
      return value
    end
    return ""
  end

  local function answer(value)
    return function()
      engine.SetDvar("codx_download_answer", value)
    end
  end

  local function closed()
    if not download.closing then
      engine.SetDvar("codx_download_answer", "no")
    end
  end

  local function top_menu(controller)
    local mouse = rawget(_G, "CoDxMouse")
    if type(mouse) == "table" and type(mouse.TopMenu) == "function" then
      local ok, menu = pcall(mouse.TopMenu, controller)
      if ok and menu ~= nil then
        return menu
      end
    end
    for _, root in pairs(lui.roots or {}) do
      local child = root:getFirstChild()
      while child ~= nil do
        if child.menuName == "Lobby" then
          return child
        end
        child = child:getNextSibling()
      end
    end
    return nil
  end

  local function reason_text(value)
    if string.sub(value, 1, 5) == "CODX_" then
      return CoDxText(value)
    end
    return value
  end

  local function popup(parts)
    local kind = parts[1]
    local yes = { label = CoDxText("CODX_DOWNLOAD"), focus = true, run = answer("yes") }
    local no = { label = CoDxText("MENU_CANCEL"), run = answer("no") }
    if kind == "ask" then
      return "CODX_DOWNLOAD_MAP_CAPS", CoDxText("CODX_DOWNLOAD_ASK", parts[2], parts[3], parts[4]), { yes, no }, closed
    elseif kind == "askboth" then
      return "CODX_DOWNLOAD_MAP_CAPS", CoDxText("CODX_DOWNLOAD_ASK_BOTH", parts[2], parts[5], parts[3], parts[4]), { yes, no }, closed
    elseif kind == "askmod" then
      local without = { label = CoDxText("CODX_DOWNLOAD_SKIP"), run = answer("skip") }
      return "CODX_DOWNLOAD_MOD_CAPS", CoDxText("CODX_DOWNLOAD_ASK", parts[2], parts[3], parts[4]), { yes, without, no }, closed
    elseif kind == "asklobbymod" then
      return "CODX_DOWNLOAD_MOD_CAPS", CoDxText("CODX_DOWNLOAD_ASK", parts[2], parts[3], parts[4]), { yes, no }, closed
    elseif kind == "done" then
      return "CODX_DOWNLOAD_DONE_CAPS", CoDxText("CODX_DOWNLOAD_DONE_JOIN", parts[2]), {
        { label = CoDxText("CODX_DOWNLOAD_JOIN"), focus = true, run = answer("yes") },
        { label = CoDxText("CODX_DOWNLOAD_LATER"), run = answer("no") },
      }, closed
    elseif kind == "progress" then
      return "CODX_DOWNLOAD_BUSY_CAPS", tostring(parts[2]), {
        { label = CoDxText("CODX_DOWNLOAD_KEEP"), focus = true },
        { label = CoDxText("CODX_DOWNLOAD_STOP"), run = answer("stop") },
      }
    end
    local close = { { label = CoDxText("MENU_OK"), focus = true } }
    if kind == "lobby" then
      return "CODX_DOWNLOAD_DONE_CAPS", CoDxText("CODX_DOWNLOAD_DONE", parts[2]), close
    elseif kind == "broken" then
      return "CODX_MAPS_CANT_LOAD_CAPS", CoDxText("CODX_MAPS_CANT_LOAD", parts[2], reason_text(parts[3] or "")), close
    elseif kind == "fail" then
      return "CODX_DOWNLOAD_FAILED_CAPS", CoDxText("CODX_DOWNLOAD_" .. tostring(parts[2]), select(3, (rawget(_G, "unpack") or table.unpack)(parts))), close
    end
    return nil
  end

  local function find_menu(name)
    for _, root in pairs(lui.roots or {}) do
      local child = root:getFirstChild()
      while child ~= nil do
        if child.menuName == name then
          return child
        end
        child = child:getNextSibling()
      end
    end
    return nil
  end

  local function details(value)
    local parts = split(value)
    local permille = tonumber(parts[2] or "") or 0
    if parts[6] == "check" then
      return permille, CoDxText("CODX_DOWNLOAD_CHECKING")
    end
    local left = parts[6]
    if left == nil or left == "" then
      left = "--:--"
    end
    return permille, CoDxText("CODX_DOWNLOAD_DETAILS", math.floor(permille / 10), parts[3], parts[4], parts[5], parts[7] or "", left)
  end

  local function fill_bar(permille, text)
    local bar = download.bar
    if download.fill == nil then
      return
    end
    local width = (bar.right - bar.left) * math.max(0, math.min(1000, permille)) / 1000
    download.fill:setLeftRight(false, false, bar.left, bar.left + width)
    download.text:setText(text)
  end

  local function add_bar(menu)
    local bar = download.bar
    local track = lui.UIImage.new()
    track:setLeftRight(false, false, bar.left, bar.right)
    track:setTopBottom(true, false, bar.top, bar.bottom)
    track:setRGB(1, 1, 1)
    track:setAlpha(0.2)
    menu:addElement(track)
    local fill = lui.UIImage.new()
    fill:setTopBottom(true, false, bar.top, bar.bottom)
    fill:setRGB(1, 0.5, 0.15)
    menu:addElement(fill)
    local text = lui.UIText.new()
    text:setLeftRight(false, false, bar.left, bar.right)
    text:setTopBottom(true, false, bar.text_top, bar.text_bottom)
    text:setTTF(Lobby.font)
    if enum ~= nil and enum.LUIAlignment ~= nil then
      text:setAlignment(enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
    end
    menu:addElement(text)
    download.fill = fill
    download.text = text
    fill_bar(details(read("codx_download_status")))
  end

  local function show()
    local open = find_menu(download.menu)
    if open == nil then
      download.popup = false
      download.fill = nil
      download.text = nil
    end
    local value = read("codx_download_show")
    if value == "" then
      return
    end
    if open ~= nil then
      if download.popup then
        download.closing = true
        download.fill = nil
        download.text = nil
        pcall(GoBack, open, 0)
        download.closing = false
      end
      return
    end
    if value == "close" then
      engine.SetDvar("codx_download_show", "")
      return
    end
    local tabs = rawget(_G, "CoDxMapTabs")
    local menu = top_menu(0)
    if menu == nil or type(tabs) ~= "table" or type(tabs.ShowChoice) ~= "function" then
      return
    end
    engine.SetDvar("codx_download_show", "")
    local parts = split(value)
    local title, text, choices, on_close = popup(parts)
    if title == nil then
      return
    end
    if tabs.ShowChoice(menu, menu.m_ownerController or 0, CoDxText(title), text, choices, on_close) then
      download.popup = true
      local opened = parts[1] == "progress" and find_menu(download.menu) or nil
      if opened ~= nil then
        add_bar(opened)
      end
    end
  end

  local function strip_part(root, left, right, top, bottom, red, green, blue)
    local image = lui.UIImage.new()
    image:setLeftRight(false, false, left, right)
    image:setTopBottom(true, false, top, bottom)
    image:setRGB(red, green, blue)
    image:setAlpha(0)
    image:setPriority(download.strip.priority)
    root:addElement(image)
    return image
  end

  local function status_strip()
    local roots = lui.roots
    local root = type(roots) == "table" and (roots.UIRootFull or roots.UIRoot0) or nil
    if root == nil then
      return nil
    end
    if download.status ~= nil and download.root == root then
      return download.status
    end
    local size = download.strip
    local strip = {}
    strip.back = strip_part(root, -size.half, size.half, size.top, size.bottom, 0, 0, 0)
    strip.track = strip_part(root, -size.half, size.half, size.bar_top, size.bottom, 1, 1, 1)
    strip.fill = strip_part(root, -size.half, -size.half, size.bar_top, size.bottom, 1, 0.5, 0.15)
    local text = lui.UIText.new()
    text:setLeftRight(false, false, -size.half, size.half)
    text:setTopBottom(true, false, size.text_top, size.text_bottom)
    text:setTTF(Lobby.font)
    if enum ~= nil and enum.LUIAlignment ~= nil then
      text:setAlignment(enum.LUIAlignment.LUI_ALIGNMENT_CENTER)
    end
    text:setRGB(1, 1, 1)
    text:setAlpha(0)
    text:setPriority(size.priority)
    root:addElement(text)
    strip.text = text
    download.status = strip
    download.root = root
    return strip
  end

  local function strip_visible(strip, visible)
    strip.back:setAlpha(visible and 0.85 or 0)
    strip.track:setAlpha(visible and 0.25 or 0)
    strip.fill:setAlpha(visible and 1 or 0)
    strip.text:setAlpha(visible and 1 or 0)
  end

  local function progress()
    local value = read("codx_download_status")
    local in_popup = download.fill ~= nil
    if value == "" and download.shown == "" then
      return
    end
    local strip = status_strip()
    if strip == nil then
      return
    end
    if value == download.shown and in_popup == download.was_in_popup and strip == download.was_strip then
      return
    end
    download.shown = value
    download.was_in_popup = in_popup
    download.was_strip = strip
    if value == "" then
      strip_visible(strip, false)
      return
    end
    local permille, line = details(value)
    if in_popup then
      fill_bar(permille, line)
      strip_visible(strip, false)
      return
    end
    local half = download.strip.half
    strip.fill:setLeftRight(false, false, -half, -half + 2 * half * math.max(0, math.min(1000, permille)) / 1000)
    strip.text:setText(tostring(split(value)[1]) .. "  |  " .. line)
    strip_visible(strip, true)
  end

  local function try(what, call)
    local ok, problem = pcall(call)
    if not ok then
      warn_once("download " .. what .. tostring(problem), "download: " .. what .. " failed: " .. tostring(problem))
    end
  end

  if read("codx_download_answer") == "" then
    engine.SetDvar("codx_download_answer", "")
  end
  if read("codx_download_show") == "" then
    engine.SetDvar("codx_download_show", "")
  end
  if read("codx_download_status") == "" then
    engine.SetDvar("codx_download_status", "")
  end

  rawset(_G, "CoDxDownload", {
    Tick = function()
      try("popup", show)
      try("progress", progress)
      flush()
    end,
  })
end
