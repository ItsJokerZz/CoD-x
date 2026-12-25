do
  local cursorSize = 64 / 3
  local cursorHotX = 7 / 32
  local cursorHotY = 1 / 32
  local hiddenAt = -50
  local measureSpan = 100
  local fullRootName = "UIRootFull"
  local cursorPlayers = 2

  local function UnitsPerPixel(root, x, y)
    local ax, ay = root:pixelsToUnits(x, y)
    local bx, by = root:pixelsToUnits(x + measureSpan, y + measureSpan)
    if ax == nil or ay == nil or bx == nil or by == nil then
      return nil, nil
    end
    return (bx - ax) / measureSpan, (by - ay) / measureSpan
  end

  local function CursorSize(root, x, y)
    local roots = rawget(lui, "roots")
    local full = type(roots) == "table" and roots[fullRootName] or nil
    if full == nil or full == root then
      return cursorSize, cursorSize
    end
    local fullX, fullY = UnitsPerPixel(full, x, y)
    local ownX, ownY = UnitsPerPixel(root, x, y)
    if fullX == nil or ownX == nil or fullX <= 0 or fullY <= 0 or ownX <= 0 or ownY <= 0 then
      return cursorSize, cursorSize
    end
    return cursorSize * ownX / fullX, cursorSize * ownY / fullY
  end

  local function RootPlayer(name)
    if type(name) ~= "string" then
      return nil
    end
    local digits = string.match(name, "^UIRoot(%d+)$")
    if digits == nil then
      return nil
    end
    return tonumber(digits)
  end

  local function MoveCursor(self, event)
    local project = rawget(_G, "ProjectRootCoordinate")
    if project == nil or event == nil then
      return
    end
    local who = tonumber(event.controller) or 0
    if who ~= self.codxController then
      return
    end
    local root = nil
    if event.rootName ~= nil then
      root = lui.roots[event.rootName]
    end
    if root == nil then
      root = event.root
    end
    if root == nil then
      return
    end
    if self.codxRoot ~= nil and self.codxRoot ~= root then
      self:setAlpha(0)
      return
    end
    local player = RootPlayer(event.rootName)
    if player ~= nil and player ~= who then
      self:setAlpha(0)
      return
    end
    local x, y = project(event.rootName, event.x, event.y)
    if x == nil or y == nil then
      return
    end
    local ux, uy = root:pixelsToUnits(x, y)
    if ux == nil or uy == nil then
      return
    end
    if ux < hiddenAt or uy < hiddenAt then
      self:setAlpha(0)
      return
    end
    local width, height = CursorSize(root, x, y)
    self:setAlpha(1)
    self:setLeftRight(true, false, ux - width * cursorHotX, ux - width * cursorHotX + width)
    self:setTopBottom(true, false, uy - height * cursorHotY, uy - height * cursorHotY + height)
  end

  function Mouse.AddCursor(root)
    if root == nil or root.codxCursors ~= nil then
      return
    end
    local register = rawget(_G, "RegisterImage")
    if type(register) ~= "function" or type(lui.UIImage) ~= "table" then
      return
    end
    local cursors = {}
    for controller = 0, cursorPlayers - 1 do
      local cursor = lui.UIImage.new()
      cursor:setImage(register("codx_cursor"))
      cursor:setLeftRight(true, false, hiddenAt * 4, hiddenAt * 4 + cursorSize)
      cursor:setTopBottom(true, false, hiddenAt * 4, hiddenAt * 4 + cursorSize)
      cursor:setAlpha(0)
      cursor:setPriority(1000)
      cursor:registerEventHandler("mousemove", MoveCursor)
      cursor.codxRoot = root
      cursor.codxController = controller
      root:addElement(cursor)
      cursors[controller] = cursor
    end
    root.codxCursors = cursors
  end

  Mouse.mouse.AddCursor = Mouse.AddCursor
end
