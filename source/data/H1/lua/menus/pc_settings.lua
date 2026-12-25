do
	local pco = codx_options

	pco.pairs = {
		{ ui = "ui_r_vsync", real = "r_vsync", on = "1", off = "0" },
		{ ui = "ui_com_maxfps", real = "com_maxfps" },
		{ ui = "ui_r_texFilterAnisoMin", real = "r_texFilterAnisoMin" },
		{ ui = "ui_sm_enable", real = "sm_enable", on = "true", off = "false" },
		{ ui = "ui_sm_cacheSunShadow", real = "sm_cacheSunShadow" },
		{ ui = "ui_sm_cacheSpotShadows", real = "sm_cacheSpotShadows" },
		{ ui = "ui_r_dof_limit", real = "r_dof_enable", on = "2", off = "0" },
		{ ui = "ui_r_ssaoLimit", real = "r_ssao" },
		{ ui = "ui_r_mdaoLimit", real = "r_mdao", on = "2", off = "0" },
		{ ui = "ui_r_depthPrepass", real = "r_depthPrepass" },
		{ ui = "ui_r_postAA", real = "r_postAA" },
		{ ui = "ui_fx_marks", real = "fx_marks", on = "true", off = "false" },
		{ ui = "ui_r_dlightForceLimit", real = "r_dlightLimit" }
	}

	pco.custom = {
		ui_r_picmip = { real = "r_texFilterMipBias", choices = pco.texture_choices() },
		ui_sm_tileResolution = { real = "sm_qualitySpotShadow", choices = pco.shadow_choices() },
		ui_r_mbLimit = { real = "r_mbEnable" },
		ui_r_picmip_bump = { real = "r_normalMap" },
		ui_r_picmip_spec = { real = "r_specularMap" },
		ui_r_sssLimit = { real = "r_sssEnable" },
		ui_r_renderResolution = { real = "codx_render_scale", desc = "@CODX_RENDER_SCALE_DESC", build = "render_choices" }
	}

	pco.extra_rows = {
		{ real = "r_forceLod", label = "@CODX_MODEL_DETAIL", desc = "@CODX_MODEL_DETAIL_DESC", choices = pco.model_choices() },
		{ real = "r_tessellation", label = "@CODX_TESSELLATION", desc = "@CODX_TESSELLATION_DESC" },
		{ real = "r_volumeLightScatter", label = "@CODX_VOLUMETRIC", desc = "@CODX_VOLUMETRIC_DESC" },
		{ real = "r_distortion", label = "@CODX_DISTORTION", desc = "@CODX_DISTORTION_DESC" },
		{ real = "r_fxaaSubpixel", label = "@CODX_FXAA_SHARPNESS", desc = "@CODX_FXAA_SHARPNESS_DESC", choices = pco.fxaa_choices() },
		{ real = "r_tonemap", label = "@CODX_TONEMAP", desc = "@CODX_TONEMAP_DESC" }
	}

	pco.direct = { "r_normalMap", "r_specularMap", "r_texFilterMipBias", "sm_qualitySpotShadow", "r_mbEnable", "r_sssEnable", "r_forceLod", "r_tessellation", "r_volumeLightScatter", "r_distortion", "codx_render_scale", "r_fxaaSubpixel", "r_tonemap" }
	pco.RED_DOT_MIN = 0.2
	pco.RED_DOT_MAX = 4
	pco.RED_DOT_STEP = 0.2
	pco.hidden = {
		ui_r_adapter = true,
		ui_r_displayMode = true,
		ui_r_monitor = true,
		ui_r_refreshRate = true,
		ui_r_letterboxAspectRatio = true,
		ui_r_preloadShadersFrontendAllow = true,
		ui_r_aspectRatio = true,
		ui_r_renderResolutionNative = true,
		ui_r_fill_texture_memory = true,
		ui_r_ssaaSamples = true,
		ui_r_preloadShaders = true,
		ui_r_preloadShadersAfterCinematic = true
	}

	pco.hidden_labels = {
		["@PLATFORM_SHADER_POPULATE_CACHE_BUTTON"] = true
	}

	pco.allowed = {
		ui_r_ssaoLimit = { ["0"] = true, ["1"] = true }
	}

	pco.hidden_profile = {
		gpadEnabled = true
	}

	pco.hidden_dividers = {
		["@PLATFORM_UI_SHADER_PRELOAD"] = true
	}

	pco.hidden_buttons = {
		["@LUA_MENU_COD_ANYWHERE_CAPS"] = true
	}
end
