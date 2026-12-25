codx_kbm.pc_modules = {
	"LUI.ButtonHelperText",
	"LUI.CoD",
	"LUI.common_menus.CommonPopups",
	"LUI.MenuGenericButtons",
	"LUI.MenuGenerics",
	"LUI.common_menus.VirtualKeyboard",
	"LUI.mp_hud.KillstreakHud",
	"LUI.mp_hud.WeaponInfoHud",
	"LUI.mp_hud.MutePlayers",
	"LUI.mp_hud.AlienHudTechTree",
	"LUI.mp_menus.AliensPurchasables",
	"LUI.mp_menus.AliensIntel",
	"LUI.mp_menus.AliensLoadout",
	"LUI.mp_menus.CacCustomize",
	"LUI.mp_menus.CacInfoPanes",
	"LUI.mp_menus.CacMemberSelect",
	"LUI.mp_menus.LUISquadMemberWindow",
	"LUI.mp_menus.MPLeaderboard",
	"LUI.mp_menus.Operations"
}

codx_kbm.gamepad_on = 1
codx_kbm.gamepad_off = 0

function codx_kbm.refresh()
	pcall( codx_kbm.use_pc_modules )
end

codx_kbm.hide_own_cursor()
codx_kbm.refresh()
