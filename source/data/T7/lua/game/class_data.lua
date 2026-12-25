function Game.class_edit_lookups()
  local engine = rawget(_G, "Engine")
  local lookup = type(engine) == "table" and rawget(engine, "TableLookup") or nil
  if type(lookup) ~= "function" or rawget(_G, "CoDxClassEditLookup") == lookup then
    return
  end
  local stock = lookup
  local wrapper = function(controller, table_name, ...)
    local result = stock(controller, table_name, ...)
    if (result == nil or result == "") and Game.class_edit_in_match() then
      local cod = rawget(_G, "CoD")
      if type(cod) == "table" and table_name ~= nil and table_name == rawget(cod, "weaponAttributes") then
        return "0"
      end
    end
    return result
  end
  rawset(_G, "CoDxClassEditLookup", wrapper)
  rawset(engine, "TableLookup", wrapper)
end

function Game.class_edit_categories()
  local navigate = rawget(_G, "NavigateToPersonalizeMenu")
  if type(navigate) == "function" and rawget(_G, "CoDxPersonalizeWrapped") ~= navigate then
    local wrapped = function(...)
      if Game.class_edit_in_match() and rawget(CoD, "WC_Category") == nil then
        try_require("ui.uieditor.menus.CAC.Customization.WeaponCustomization")
        if rawget(CoD, "WC_Category") == nil then
          CoD.WC_Category = setmetatable({}, {
            __index = function(categories, key)
              local category = {}
              rawset(categories, key, category)
              return category
            end,
          })
        end
      end
      return navigate(...)
    end
    rawset(_G, "NavigateToPersonalizeMenu", wrapped)
    rawset(_G, "CoDxPersonalizeWrapped", wrapped)
  end
end

function Game.class_edit_attributes()
  local sources = rawget(_G, "DataSources")
  local source = type(sources) == "table" and rawget(sources, "WeaponAttachments") or nil
  if type(source) == "table" and type(source.prepare) == "function" and not source.codxAttributes then
    local prepare = source.prepare
    local function fill(controller)
      local pc = CoD.perController ~= nil and CoD.perController[controller] or nil
      if type(pc) ~= "table" or pc.classModel == nil or type(pc.weaponSlot) ~= "string" then
        return
      end
      local index = Engine.GetModelValue(Engine.GetModel(pc.classModel, pc.weaponSlot .. ".itemIndex"))
      if type(index) ~= "number" then
        return
      end
      local cols = Enum.WeaponAttributesColumn
      local ref = Engine.GetItemRef(index)
      local attributes = Engine.CreateModel(Engine.CreateModel(Engine.CreateModel(Engine.GetGlobalModel(), "Unlockables"), tostring(index)), "weaponAttributes")
      for key, column in pairs({ damage = cols.WEAPONATTRIBUTES_DAMAGE, range = cols.WEAPONATTRIBUTES_RANGE, fireRate = cols.WEAPONATTRIBUTES_FIRE_RATE, accuracy = cols.WEAPONATTRIBUTES_ACCURACY }) do
        local model = Engine.CreateModel(attributes, key)
        if Engine.GetModelValue(model) == nil then
          local value = nil
          if type(CoD.weaponAttributes) == "string" and type(ref) == "string" then
            value = tonumber(Engine.TableLookup(nil, CoD.weaponAttributes, cols.WEAPONATTRIBUTES_REFERENCE, "", cols.WEAPONATTRIBUTES_WEAPON_NAME, ref, column))
              or tonumber(Engine.TableLookup(nil, CoD.weaponAttributes, cols.WEAPONATTRIBUTES_WEAPON_NAME, ref, column))
          end
          Engine.SetModelValue(model, value or 0)
        end
      end
    end
    source.codxAttributes = true
    source.prepare = function(controller, ...)
      if Game.class_edit_in_match() then
        local ok, err = pcall(fill, controller)
        if not ok then
          warn_once("class edit attributes failed", "class edit: filling the weapon base stats failed: " .. tostring(err))
        end
      end
      return prepare(controller, ...)
    end
  end
end

function Game.class_edit_rotate()
  local rotate = rawget(_G, "CACShowRotatePrompt")
  if type(rotate) == "function" and rawget(_G, "CoDxClassEditRotate") ~= rotate then
    local stock_rotate = rotate
    local wrapped = function(...)
      if Game.class_edit_in_match() then
        return false
      end
      return stock_rotate(...)
    end
    rawset(_G, "CoDxClassEditRotate", wrapped)
    rawset(_G, "CACShowRotatePrompt", wrapped)
  end
end
