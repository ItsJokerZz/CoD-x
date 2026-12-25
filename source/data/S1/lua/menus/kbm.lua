codx_kbm.pc_modules = {
	"LUI.ButtonHelperText",
	"LUI.CoD",
	"LUI.common_menus.CommonPopups",
	"LUI.MenuGenericButtons",
	"LUI.MenuGenerics",
	"LUI.MenuTemplate",
	"LUI.LUIButtonRepeater",
	"LUI.LUIHorizontalList",
	"LUI.common_menus.VirtualKeyboard",
	"LUI.mp_hud.KillstreakHud",
	"LUI.mp_hud.KillstreakEarned",
	"LUI.mp_hud.MutePlayers",
	"LUI.mp_hud.UplinkHud",
	"LUI.mp_menus.MPPopups"
}

function codx_kbm.forget_helpers( container, list )
	for index = 1, #list, 1 do
		pcall( codx_kbm.clear_helper, container, list[index].data )
	end
end

function codx_kbm.watch_prompts( container )
	if container.codx_prompt_refresh or type( container.addEventHandler ) ~= "function" then
		return
	end
	container.codx_prompt_refresh = true
	local function reapply( element )
		pcall( codx_kbm.helper_reapply, element )
	end
	container:addEventHandler( "refresh_button_helper", reapply )
	container:registerEventHandler( "codx_prompt_check", reapply )
	pcall( function ()
		container:addElement( LUI.UITimer.new( 250, "codx_prompt_check", nil, false, container ) )
	end )
end

codx_kbm.hide_own_cursor()
pcall( codx_kbm.wrap_build )
codx_kbm.refresh()
