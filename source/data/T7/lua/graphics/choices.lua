do
  Graphics.ownSources = {}

  local function Choices(name, build)
    local list = Graphics.helpers.ListSetup(name, function(controller)
      local items = {}
      local ok, entries = pcall(build, controller)
      if ok and type(entries) == "table" then
        for _, entry in ipairs(entries) do
          table.insert(items, { models = { value = entry[1], valueDisplay = entry[2] } })
        end
      end
      return items
    end, true)
    Graphics.dataSources[name] = list
    Graphics.ownSources[name] = list
  end

  local function WithCurrent(dvarName, entries, names)
    local current = Graphics.DvarInt(dvarName)
    for _, entry in ipairs(entries) do
      if entry[1] == current then
        return entries
      end
    end
    local copy = {}
    for _, entry in ipairs(entries) do
      table.insert(copy, entry)
    end
    table.insert(copy, { current, names[current] or tostring(current) })
    return copy
  end

  Choices("CoDxGraphicsMesh", function()
    return WithCurrent("r_modelLodLimit", { { 2, "PLATFORM_LOW" }, { 1, "PLATFORM_MEDIUM" }, { 0, "PLATFORM_HIGH" } }, {})
  end)
  Choices("CoDxGraphicsAA", function()
    return { { 0, "PLATFORM_NONE" }, { 1, "FXAA" }, { 2, "SMAA 1x" }, { 3, "Filmic SMAA 1x" }, { 4, "SMAA T2x" },
      { 5, "Filmic SMAA T2x" } }
  end)
  Choices("CoDxGraphicsAO", function()
    return WithCurrent("r_ssaoTechnique", { { 0, "MENU_DISABLED" }, { 2, "PLATFORM_LOW" }, { 3, "PLATFORM_MEDIUM" },
      { 4, "PLATFORM_HIGH" }, { 5, "PLATFORM_EXTRA" } }, { [1] = "HEMIAO" })
  end)
  Choices("CoDxGraphicsWeaponFov", function()
    return { { 1, "CODX_WEAPON_NARROW" }, { 0, "MENU_DEFAULT" }, { 2, "CODX_WEAPON_WIDE" } }
  end)
  Choices("CoDxGraphicsVolumetric", function()
    return { { 1, "PLATFORM_NONE" }, { 2, "PLATFORM_MEDIUM" }, { 3, "PLATFORM_HIGH" } }
  end)
  Choices("CoDxGraphicsShadows", function()
    return { { 3, "PLATFORM_LOW" }, { 2, "PLATFORM_MEDIUM" }, { 1, "PLATFORM_HIGH" }, { 4, "PLATFORM_EXTRA" } }
  end)
  Choices("CoDxGraphicsOIT", function()
    return { { 0, "PLATFORM_NONE" }, { 8, "PLATFORM_MEDIUM" }, { 16, "PLATFORM_HIGH" } }
  end)
  Choices("CoDxGraphicsTextureQuality", function()
    return { { 3, "PLATFORM_LOW" }, { 2, "PLATFORM_MEDIUM" }, { 1, "PLATFORM_HIGH" }, { 0, "PLATFORM_EXTRA" } }
  end)
  Choices("CoDxGraphicsMotionBlur", function()
    return { { 0, "MENU_DISABLED" }, { 1, "CODX_DYNAMIC" }, { 2, "MPUI_ALWAYS_ON" } }
  end)
  Choices("CoDxGraphicsTextureFilter", function()
    return { { 0, "PLATFORM_LOW" }, { 1, "PLATFORM_MEDIUM" }, { 2, "PLATFORM_HIGH" } }
  end)
  Choices("CoDxGraphicsGamma", function()
    return { { 0, "PLATFORM_DISPLAY_GAMMA_COMPUTER" }, { 1, "PLATFORM_DISPLAY_GAMMA_HDTV" } }
  end)
  Choices("CoDxGraphicsRenderRes", function()
    local sizes = Graphics.RenderSizes()
    local entries = { { 0, "CODX_DYNAMIC" } }
    for _, percent in ipairs(Graphics.RenderPercents()) do
      table.insert(entries, { percent, Graphics.RenderLabel(sizes, percent) })
    end
    return entries
  end)
  Choices("CoDxGraphicsColorblind", function()
    local deficiencies = enum.ColorVisionDeficiencies
    return {
      { deficiencies.CVD_OFF, "MENU_OFF" },
      { deficiencies.CVD_DEUTERANOMALY, "MENU_COLORBLIND_DEUTERANOPIA" },
      { deficiencies.CVD_PROTANOMALY, "MENU_COLORBLIND_PROTANOPIA" },
      { deficiencies.CVD_TRITANOMALY, "MENU_COLORBLIND_TRITANOPIA" },
    }
  end)
end
