if rawget(_G, "CoDxGraphics") == nil then
  rawset(_G, "CoDxGraphics", {})

  local function Choose(row, item, controller, dvarName)
    if item == nil or type(dvarName) ~= "string" then
      return
    end
    local value = item.value
    if type(value) ~= "number" or value == Graphics.Current(dvarName) then
      return
    end
    if dvarName == "r_aaTechnique" and Graphics.Current("codx_in_match") == 1 then
      Engine.SetDvar("codx_aa_pending", value)
      return
    end
    Engine.SetDvar(dvarName, value)
    Graphics.MarkChanged(dvarName)
  end

  local function Labels(names)
    return function(value)
      local name = names[value]
      if name ~= nil then
        return name
      end
      return tostring(value)
    end
  end

  local onOff = Labels({ [0] = "MENU_DISABLED", [1] = "MENU_ENABLED" })
  local shadowDraw = Labels({ [0] = "MENU_ENABLED", [1] = "MENU_DISABLED" })
  local frameRate = Labels({ [0] = "PLATFORM_UNLIMITED" })
  local meshQuality = Labels({ [0] = "PLATFORM_HIGH", [1] = "PLATFORM_MEDIUM", [2] = "PLATFORM_LOW" })
  local antiAliasing = Labels({ [0] = "PLATFORM_NONE", [1] = "FXAA", [2] = "SMAA 1x", [3] = "Filmic SMAA 1x",
    [4] = "SMAA T2x", [5] = "Filmic SMAA T2x" })
  local occlusion = Labels({ [0] = "MENU_DISABLED", [1] = "HEMIAO", [2] = "PLATFORM_LOW", [3] = "PLATFORM_MEDIUM",
    [4] = "PLATFORM_HIGH", [5] = "PLATFORM_EXTRA" })
  local motionBlur = Labels({ [0] = "MENU_DISABLED", [1] = "CODX_DYNAMIC", [2] = "MPUI_ALWAYS_ON" })
  local orientation = Labels({ [0] = "PLATFORM_HORIZONTAL", [1] = "PLATFORM_VERTICAL" })
  local weaponFov = Labels({ [1] = "CODX_WEAPON_NARROW", [0] = "MENU_DEFAULT", [2] = "CODX_WEAPON_WIDE" })
  local volumetric = Labels({ [1] = "PLATFORM_NONE", [2] = "PLATFORM_MEDIUM", [3] = "PLATFORM_HIGH" })
  local shadowQuality = Labels({ [1] = "PLATFORM_HIGH", [2] = "PLATFORM_MEDIUM", [3] = "PLATFORM_LOW",
    [4] = "PLATFORM_EXTRA" })
  local textureFilter = Labels({ [0] = "PLATFORM_LOW", [1] = "PLATFORM_MEDIUM", [2] = "PLATFORM_HIGH" })
  local textureQuality = Labels({ [0] = "PLATFORM_EXTRA", [1] = "PLATFORM_HIGH", [2] = "PLATFORM_MEDIUM",
    [3] = "PLATFORM_LOW" })
  local oitQuality = Labels({ [0] = "PLATFORM_NONE", [1] = "MENU_ENABLED" })
  local displayGamma = Labels({ [0] = "PLATFORM_DISPLAY_GAMMA_COMPUTER", [1] = "PLATFORM_DISPLAY_GAMMA_HDTV" })

  local function RenderValues()
    local values = { 0 }
    for _, percent in ipairs(Graphics.RenderPercents()) do
      table.insert(values, percent)
    end
    return values
  end

  local function RenderRowLabel(value)
    return Graphics.RenderLabel(Graphics.RenderSizes(), value)
  end

  local function Options(dvarName, values, default, label)
    local ordered = {}
    local current = Graphics.Current(dvarName)
    local known = current == nil
    for _, value in ipairs(values) do
      table.insert(ordered, value)
      if value == current then
        known = true
      end
    end
    if not known then
      local at = #ordered + 1
      local ascending = true
      for index = 2, #values do
        if values[index] ~= 0 and values[index] < values[index - 1] then
          ascending = false
        end
      end
      if ascending then
        for index, value in ipairs(ordered) do
          if value ~= 0 and value > current then
            at = index
            break
          end
        end
        if at > #ordered and ordered[#ordered] == 0 and current ~= 0 then
          at = #ordered
        end
      end
      table.insert(ordered, at, current)
    end
    local options = {}
    for _, value in ipairs(ordered) do
      table.insert(options, { option = label(value), value = value, default = value == default })
    end
    return options
  end

  local function Row(controller, title, desc, id, dvarName, values, default, label)
    return CoD.OptionsUtility.CreateDvarSettings(controller, title, desc, "CoDxGraphics_" .. id, dvarName,
      Options(dvarName, values, default, label), nil, Choose)
  end

  local function Rows(controller)
    return {
      Row(controller, "PLATFORM_SCENE_RESOLUTION_RATIO", "PLATFORM_SCENE_RESOLUTION_RATIO_DESC", "renderres",
        "r_sceneResolutionMultiplier", RenderValues(), 0, RenderRowLabel),
      Row(controller, "PLATFORM_DISPLAY_GAMMA", "PLATFORM_DISPLAY_GAMMA_DESC", "gamma", "r_videoMode", { 0, 1 }, 1,
        displayGamma),
      Row(controller, "PLATFORM_FOV", "PLATFORM_FOV_DESC", "fov", "cg_fov_default",
        { 65, 70, 75, 80, 85, 90, 95, 100, 105, 110, 115, 120 }, 65, tostring),
      Row(controller, "CODX_WEAPON_FOV", "CODX_WEAPON_FOV_DESC", "weaponfov", "codx_weaponfov", { 1, 0, 2 }, 0,
        weaponFov),
      Row(controller, "PLATFORM_MAX_FPS", "PLATFORM_MAX_FPS_DESC", "maxfps", "com_maxfps",
        { 30, 45, 60, 75, 90, 100, 120, 144, 165, 200, 240, 0 }, 60, frameRate),
      Row(controller, "PLATFORM_SYNC_EVERY_FRAME", "PLATFORM_VSYNC_DESC", "vsync", "r_vsync", { 0, 1 }, 1, onOff),
      Row(controller, "PLATFORM_DRAW_FPS", "PLATFORM_DRAW_FPS_DESC", "drawfps", "cg_drawFPS", { 0, 1 }, 0, onOff),
      Row(controller, "PLATFORM_TEXTURE_QUALITY", "PLATFORM_TEXTURE_QUALITY_DESC", "texquality", "r_picmip",
        { 3, 2, 1, 0 }, 0, textureQuality),
      Row(controller, "PLATFORM_TEXTURE_FILTERING", "PLATFORM_TEXTURE_FILTERING_DESC", "texfilter", "r_texFilterQuality",
        { 0, 1, 2 }, 1, textureFilter),
      Row(controller, "PLATFORM_MESH_QUALITY", "PLATFORM_MESH_QUALITY_DESC", "mesh", "r_modelLodLimit",
        { 2, 1, 0 }, 0, meshQuality),
      Row(controller, "PLATFORM_SHADOW_MAP_QUALITY", "PLATFORM_SHADOW_MAP_QUALITY_DESC", "shadowquality",
        "codx_shadowquality", { 3, 2, 1, 4 }, 1, shadowQuality),
      Row(controller, "PLATFORM_DYNAMIC_SHADOWS", "PLATFORM_DYNAMIC_SHADOWS_DESC", "shadows",
        "r_lightingSunShadowDisableDynamicDraw", { 1, 0 }, 0, shadowDraw),
      Row(controller, "PLATFORM_SUBSURFACE_SCATTERING", "PLATFORM_SUBSURFACE_SCATTERING_DESC", "sss",
        "r_sssblurEnable", { 0, 1 }, 1, onOff),
      Row(controller, "PLATFORM_ORDER_INDEPENDENT_TRANSPARENCY", "PLATFORM_ORDER_INDEPENDENT_TRANSPARENCY_DESC", "oit",
        "r_oit", { 0, 1 }, 1, oitQuality),
      Row(controller, "PLATFORM_VOLUMETRIC_LIGHTING", "PLATFORM_VOLUMETRIC_LIGHTING_DESC", "volumetric",
        "codx_volumetric", { 1, 2, 3 }, 3, volumetric),
      Row(controller, "PLATFORM_ANTIALIASING", "PLATFORM_ANTIALIASING_DESC", "aa", "r_aaTechnique",
        { 0, 1, 2, 3, 4, 5 }, 5, antiAliasing),
      Row(controller, "PLATFORM_AMBIENT_OCCLUSION", "PLATFORM_AMBIENT_OCCLUSION_DESC", "ao", "r_ssaoTechnique",
        { 0, 2, 3, 4, 5 }, 3, occlusion),
      Row(controller, "PLATFORM_MOTION_BLUR", "PLATFORM_MOTION_BLUR_DESC", "motionblur", "r_motionBlurMode",
        { 0, 1, 2 }, 1, motionBlur),
      Row(controller, "PLATFORM_SPLITSCREEN_ORIENTATION", "PLATFORM_SPLITSCREEN_ORIENTATION_DESC", "splitscreen",
        "splitscreen_horizontal", { 0, 1 }, 0, orientation),
    }
  end

  local hooks = list_hooks()
  hooks.OptionGraphicsList = function(rows, listController)
    for _, row in ipairs(rows) do
      if type(row) == "table" and row.codxGraphicsRow then
        return
      end
    end
    local ok, extra = pcall(Rows, listController)
    if not ok then
      warn("graphics: the console graphics rows failed: " .. tostring(extra))
      return
    end
    if type(extra) == "table" then
      for _, row in ipairs(extra) do
        if type(row) == "table" then
          row.codxGraphicsRow = true
        end
        table.insert(rows, row)
      end
    end
  end
end
