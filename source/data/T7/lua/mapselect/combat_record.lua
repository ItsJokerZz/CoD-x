do
  local function CombatCustoms()
    local list = {}
    for _, map in ipairs(Tabs.CustomList("zm")) do
      if type(map.id) == "string" then
        list[#list + 1] = map
      end
    end
    table.sort(list, function(x, y)
      local rx = type(x.round) == "number" and x.round or 0
      local ry = type(y.round) == "number" and y.round or 0
      if rx ~= ry then
        return rx > ry
      end
      return tostring(x.name or x.id) < tostring(y.name or y.id)
    end)
    return list
  end

  local function AddCombatCustoms(controller, list)
    local okMaps, maps = pcall(function()
      return list.maps
    end)
    if not okMaps or type(maps) ~= "table" then
      return
    end
    local root = Engine.CreateModel(Engine.GetModelForController(controller), "CombatRecordZMMapsList")
    for _, map in ipairs(CombatCustoms()) do
      local info = type(CoD.mapsTable) == "table" and CoD.mapsTable[map.id] or nil
      local round = type(map.round) == "number" and map.round or 0
      local model = Engine.CreateModel(root, map.id)
      Engine.SetModelValue(Engine.CreateModel(model, "name"), (type(map.name) == "string" and map.name ~= "") and map.name or map.id)
      Engine.SetModelValue(Engine.CreateModel(model, "highestRound"), round)
      Engine.SetModelValue(Engine.CreateModel(model, "avgDowns"), 0)
      Engine.SetModelValue(Engine.CreateModel(model, "avgRounds"), 0)
      Engine.SetModelValue(Engine.CreateModel(model, "stat"), round)
      Engine.SetModelValue(Engine.CreateModel(model, "previewImage"), type(info) == "table" and info.previewImage or "")
      table.insert(maps, model)
    end
  end

  function Tabs.WrapCombatRecord()
    local source = DataSources.CombatRecordZMMapsList
    if type(source) ~= "table" or type(source.prepare) ~= "function" or source.codxWrapped then
      return
    end
    local prepare = source.prepare
    source.codxWrapped = true
    source.prepare = function(controller, list, ...)
      if type(CoD.mapsTable) ~= "table" then
        return prepare(controller, list, ...)
      end
      local a, b, c = Tabs.BuildWith(Tabs.StockMaps(), prepare, controller, list, ...)
      pcall(AddCombatCustoms, controller, list)
      return a, b, c
    end
    local best = DataSources.CombatRecordZMHighestRound
    if type(best) == "table" and type(best.getModel) == "function" and not best.codxWrapped then
      local getModel = best.getModel
      best.codxWrapped = true
      best.getModel = function(controller, ...)
        local model = Tabs.BuildWith(Tabs.StockMaps(), getModel, controller, ...)
        if model == nil then
          return model
        end
        local custom = CombatCustoms()[1]
        local okRound, current = pcall(Engine.GetModelValue, Engine.GetModel(model, "highestRound"))
        current = okRound and type(current) == "number" and current or 0
        if custom ~= nil and type(custom.round) == "number" and custom.round > current then
          Engine.SetModelValue(Engine.CreateModel(model, "highestRound"), custom.round)
          Engine.SetModelValue(Engine.CreateModel(model, "mapName"), custom.id)
        end
        return model
      end
    end
  end
end
