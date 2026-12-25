do
  local defaults = {
    { "r_vsync", 1 },
    { "com_maxfps", 60 },
    { "cg_fov_default", 65 },
    { "r_modelLodLimit", 0 },
    { "r_lightingSunShadowDisableDynamicDraw", 0 },
    { "r_sssblurEnable", 1 },
    { "r_oit", 1 },
    { "r_OIT_MaxEntries", 16 },
    { "codx_volumetric", 0 },
    { "codx_shadowquality", 1 },
    { "r_texFilterQuality", 1 },
    { "r_videoMode", 1 },
    { "r_sceneResolutionMultiplier", 0 },
    { "r_aaTechnique", 5 },
    { "r_picmip", 0 },
    { "r_ssaoTechnique", 3 },
    { "r_motionBlurMode", 1 },
    { "splitscreen_horizontal", 0 },
    { "codx_weaponfov", 0 },
  }

  Graphics.ownGlobals.ShouldOpenGraphicsConfirm = function()
    return false
  end
  Graphics.ownGlobals.OpenPCApplyGraphicsPopup = function()
  end
  Graphics.ownGlobals.ApplyPCGraphicsOptions = function()
  end
  Graphics.ownGlobals.ResetPCGraphicsOptions = function(menu, element, controller)
    local okMatch, inMatch = pcall(engine.DvarInt, nil, "codx_in_match")
    for _, entry in ipairs(defaults) do
      if entry[1] == "r_aaTechnique" and okMatch and inMatch == 1 then
        pcall(engine.SetDvar, "codx_aa_pending", entry[2])
      else
        pcall(engine.SetDvar, entry[1], entry[2])
        Graphics.MarkChanged(entry[1])
      end
    end
    local target = element
    if target == nil or type(target) == "number" then
      target = menu
    end
    pcall(Graphics.pcUtil.RefreshAllOptions, target, controller)
  end
end
