do
  local StatsClock = Stats.StatsClock
  local TrueStats = Stats.TrueStats

  function Stats.CreateLiveDatasource(controller, baseName, provider, loopEdges, action)
    local datasourceName = Stats.NameFor(controller, baseName)
    DataSources[datasourceName] = DataSourceHelpers.ListSetup(datasourceName, function()
      local built, optionsTable, currentValue = pcall(provider)
      if not built then
        Stats.Report(baseName, optionsTable)
        return {}
      end
      if currentValue == nil then
        currentValue = 0
      end
      local rows = {}
      for _, option in ipairs(optionsTable) do
        table.insert(rows, {
          models = {
            text = option.name,
          },
          properties = {
            title = option.title,
            desc = option.desc,
            image = option.image,
            value = option.value,
            default = option.default,
            action = action,
            selectIndex = option.value == currentValue,
            loopEdges = loopEdges,
            showChangeIndicator = function(option)
              return option.default ~= true
            end,
          },
        })
      end
      if #rows > 0 then
        rows[1].properties.first = true
        rows[#rows].properties.last = true
      end
      return rows
    end, nil, nil, nil)
    return datasourceName
  end

  function Stats.CreateCurrencyDatasource(controller, baseName, title, values, read, request)
    local function as_text(value)
      if type(value) == "string" and string.match(value, "^%d+$") then
        return value
      end
      if type(value) == "number" and value >= 0 then
        return string.format("%d", math.floor(value))
      end
      return "0"
    end
    local function current_text(target)
      local ok, text = pcall(Engine.DvarString, nil, Stats.NameFor(target, request:gsub("^codx_set_", "codx_") .. "_now"))
      if ok and type(text) == "string" and string.match(text, "^%d+$") then
        return text
      end
      return as_text(read(target))
    end
    local function smaller(left, right)
      if #left ~= #right then
        return #left < #right
      end
      return left < right
    end
    local key = Stats.NameFor(controller, request)
    if StatsClock.currencies[key] == nil then
      StatsClock.currencies[key] = current_text(controller)
    end
    local function provider()
      local current = StatsClock.currencies[key]
      local list = {}
      local listed = false
      for _, value in ipairs(values) do
        local text = as_text(value)
        table.insert(list, text)
        listed = listed or text == current
      end
      if not listed then
        table.insert(list, current)
        table.sort(list, smaller)
      end
      local objs = {}
      for _, value in ipairs(list) do
        table.insert(objs, {
          name = value,
          value = value,
          default = value == current,
          title = title,
          desc = value == current and CoDxText("CODX_STATS_CURRENT_VALUE", title) or "",
        })
      end
      return objs, current
    end
    local function action(element, choice, target)
      UpdateInfoModels(choice)
      local value = as_text(choice.value)
      if value == StatsClock.currencies[key] then
        return
      end
      if not Stats.StatsSettled(element) then
        return
      end
      TrueStats.mark(target, "cur:" .. string.gsub(request, "^codx_set_", ""), tonumber(StatsClock.currencies[key]), tonumber(value))
      StatsClock.currencies[key] = value
      Engine.SetDvar(Stats.NameFor(target, request), value)
    end
    return Stats.CreateLiveDatasource(controller, baseName, provider, false, action)
  end
end
