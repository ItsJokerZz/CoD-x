do
  local function ColorblindSupported()
    local atLeast = rawget(_G, "IsLuaCodeVersionAtLeast")
    if type(atLeast) == "function" then
      local ok, result = pcall(atLeast, 17)
      if ok and not result then
        return false
      end
    end
    local ok, value = pcall(function()
      return enum.ColorVisionDeficiencies.CVD_OFF
    end)
    return ok and value ~= nil
  end

  Graphics.Tab("OptionGraphicsVideo", function()
    return {
      Graphics.DvarOption("PLATFORM_SCENE_RESOLUTION_RATIO", "PLATFORM_SCENE_RESOLUTION_RATIO_DESC", "r_sceneResolutionMultiplier",
        "dropdown", 0, Graphics.RENDER_MAX, "CoDxGraphicsRenderRes"),
      Graphics.DvarOption("PLATFORM_DISPLAY_GAMMA", "PLATFORM_DISPLAY_GAMMA_DESC", "r_videoMode", "dropdown", 0, 1,
        "CoDxGraphicsGamma"),
      Graphics.BrightnessOption(),
      Graphics.DvarOption("PLATFORM_FOV", "PLATFORM_FOV_DESC", "cg_fov_default", "slider", 65, 120, nil, true),
      Graphics.DvarOption("CODX_WEAPON_FOV", "CODX_WEAPON_FOV_DESC", "codx_weaponfov", "dropdown", 0, 2, "CoDxGraphicsWeaponFov"),
      Graphics.Spacer(),
      Graphics.DvarOption("PLATFORM_MAX_FPS", "PLATFORM_MAX_FPS_DESC", "com_maxfps", "slider", 0, 240, nil, true),
      Graphics.DvarOption("PLATFORM_SYNC_EVERY_FRAME", "PLATFORM_VSYNC_DESC", "r_vsync", "checkbox", 0, 1),
      Graphics.DvarOption("PLATFORM_DRAW_FPS", "PLATFORM_DRAW_FPS_DESC", "cg_drawFPS", "checkbox", 0, 1),
    }
  end)

  local function OITOff()
    return Graphics.DvarInt("r_oit") == 0
  end

  local function OITEntries()
    local ok, text = pcall(engine.DvarString, nil, "r_OIT_MaxEntries")
    local entries = ok and tonumber(text) or 16
    if entries <= 9 then
      return 8
    end
    return 16
  end

  local function OITOption()
    local option = Graphics.DvarOption("PLATFORM_ORDER_INDEPENDENT_TRANSPARENCY", "PLATFORM_ORDER_INDEPENDENT_TRANSPARENCY_DESC",
      "r_OIT_MaxEntries", "dropdown", 0, 16, "CoDxGraphicsOIT")
    option.models.getFunction = function()
      if OITOff() then
        return 0
      end
      return OITEntries()
    end
    option.models.setFunction = function(controller, value)
      local number = tonumber(value)
      if number == nil then
        return
      end
      if number == 0 then
        engine.SetDvar("r_oit", 0)
        Graphics.MarkChanged("r_oit")
        return
      end
      engine.SetDvar("r_oit", 1)
      engine.SetDvar("r_OIT_MaxEntries", number <= 9 and 8 or 16)
      Graphics.MarkChanged("r_oit")
      Graphics.MarkChanged("r_OIT_MaxEntries")
    end
    local dependant = rawget(Graphics.pcUtil, "DependantDropdownProperties")
    if dependant ~= nil then
      option.properties = dependant
    end
    return option
  end

  local function VolumetricOption()
    local option = Graphics.DvarOption("PLATFORM_VOLUMETRIC_LIGHTING", "PLATFORM_VOLUMETRIC_LIGHTING_DESC", "codx_volumetric",
      "dropdown", 1, 3, "CoDxGraphicsVolumetric")
    option.models.getFunction = function()
      if OITOff() then
        return 1
      end
      return Graphics.DvarInt("codx_volumetric")
    end
    option.models.disabledFunction = OITOff
    return option
  end

  Graphics.Tab("OptionGraphicsAdvanced", function()
    return {
      Graphics.DvarOption("PLATFORM_TEXTURE_QUALITY", "PLATFORM_TEXTURE_QUALITY_DESC", "r_picmip", "dropdown", 0, 3,
        "CoDxGraphicsTextureQuality"),
      Graphics.DvarOption("PLATFORM_TEXTURE_FILTERING", "PLATFORM_TEXTURE_FILTERING_DESC", "r_texFilterQuality", "dropdown", 0, 2,
        "CoDxGraphicsTextureFilter"),
      Graphics.DvarOption("PLATFORM_MESH_QUALITY", "PLATFORM_MESH_QUALITY_DESC", "r_modelLodLimit", "dropdown", 0, 2,
        "CoDxGraphicsMesh"),
      Graphics.Spacer(),
      Graphics.DvarOption("PLATFORM_SHADOW_MAP_QUALITY", "PLATFORM_SHADOW_MAP_QUALITY_DESC", "codx_shadowquality", "dropdown", 1, 4,
        "CoDxGraphicsShadows"),
      Graphics.DvarOption("PLATFORM_DYNAMIC_SHADOWS", "PLATFORM_DYNAMIC_SHADOWS_DESC", "r_lightingSunShadowDisableDynamicDraw",
        "checkbox", 1, 0),
      Graphics.DvarOption("PLATFORM_SUBSURFACE_SCATTERING", "PLATFORM_SUBSURFACE_SCATTERING_DESC", "r_sssblurEnable",
        "checkbox", 0, 1),
      OITOption(),
      VolumetricOption(),
      Graphics.Spacer(),
      Graphics.DvarOption("PLATFORM_ANTIALIASING", "PLATFORM_ANTIALIASING_DESC", "r_aaTechnique", "dropdown", 0, 5,
        "CoDxGraphicsAA"),
      Graphics.DvarOption("PLATFORM_AMBIENT_OCCLUSION", "PLATFORM_AMBIENT_OCCLUSION_DESC", "r_ssaoTechnique", "dropdown", 0, 5,
        "CoDxGraphicsAO"),
      Graphics.DvarOption("PLATFORM_MOTION_BLUR", "PLATFORM_MOTION_BLUR_DESC", "r_motionBlurMode", "dropdown", 0, 2,
        "CoDxGraphicsMotionBlur"),
    }
  end)

  local function ColorblindOption()
    return {
      models = {
        label = "MENU_COLORBLIND_MODE",
        description = "MENU_COLORBLIND_MODE_DESC",
        profileVarName = "colorblindMode",
        profileType = "function",
        getFunction = function(controller)
          local ok, text = pcall(engine.ProfileValueAsString, controller, "colorblindMode")
          return ok and tonumber(text) or 0
        end,
        setFunction = function(controller, value)
          local number = tonumber(value)
          if number == nil then
            return
          end
          pcall(engine.SetProfileVar, controller, "colorblindMode", number)
          pcall(engine.Exec, controller, "updategamerprofile")
        end,
        datasource = "CoDxGraphicsColorblind",
        lowValue = 0,
        highValue = 3,
        widgetType = "dropdown",
        minimapAlpha = 1,
      },
      properties = Graphics.widgetProperties.dropdown,
    }
  end

  Graphics.Tab("OptionGraphicsGame", function()
    local indicator = Graphics.ProfileOption("PLATFORM_TEAM_INDICATOR", "PLATFORM_TEAM_INDICATOR_DESC", "team_indicator",
      "OptionPCGraphicsPlayerNameIndicator", 0, 2)
    local splitscreen = Graphics.DvarOption("PLATFORM_SPLITSCREEN_ORIENTATION", "PLATFORM_SPLITSCREEN_ORIENTATION_DESC",
      "splitscreen_horizontal", "dropdown", 0, 1, "OptionPCGraphicsSplitscreen")
    indicator.models.minimapAlpha = 0
    splitscreen.models.minimapAlpha = 0
    local rows = { indicator, splitscreen }
    if ColorblindSupported() then
      table.insert(rows, ColorblindOption())
    end
    return rows
  end)
end
