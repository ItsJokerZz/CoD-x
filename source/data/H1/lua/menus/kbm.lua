codx_kbm.pc_modules = {
	"LUI.ButtonHelperText",
	"LUI.CoD",
	"LUI.common_menus.CommonPopups",
	"LUI.MenuGenericButtons",
	"LUI.MenuGenerics",
	"LUI.MenuTemplate",
	"LUI.LUIButtonRepeater",
	"LUI.LUIHorizontalList",
	"LUI.H1MenuTab",
	"LUI.H1VListButtonDescText",
	"LUI.HudManager",
	"LUI.common_menus.VirtualKeyboard",
	"LUI.mp_hud.hudUtils",
	"LUI.mp_menus.MPPopups"
}

codx_kbm.prompt_containers = {}

codx_kbm.using_controller = Engine.UsingController
Engine.UsingController = function ( ... )
	if codx_kbm.active() then
		return false
	end
	if codx_kbm.using_controller then
		return codx_kbm.using_controller( ... )
	end
	return true
end

function codx_kbm.helper_side_list( container, side )
	if side == "left" then
		return container:getChildById( "left_button_helper_list_id" )
	end
	if side == "top_right" then
		local parent = container:getParent()
		parent = parent and parent:getParent()
		local main = parent and parent:getChildById( "top_button_helper_text_main_id" )
		local top = main and main:getChildById( "top_container" )
		return top and top:getChildById( "top_right_button_helper_list_id" )
	end
	return container:getChildById( "right_button_helper_list_id" )
end

function codx_kbm.helper_child( container, data )
	local key = data.button_ref or data.id
	if key == nil then
		return nil
	end
	local ok, list = pcall( codx_kbm.helper_side_list, container, data.side )
	if not ok or list == nil then
		return nil
	end
	local found, child = pcall( list.getChildById, list, key .. "_id" )
	if found then
		return child
	end
	return nil
end

function codx_kbm.forget_helpers( container, list )
	for index = 1, #list, 1 do
		local child = codx_kbm.helper_child( container, list[index].data )
		if child then
			child.currentText = nil
		end
	end
end

function codx_kbm.watch_prompts( container )
	if not container.codx_prompt_watched then
		container.codx_prompt_watched = true
		codx_kbm.prompt_containers[#codx_kbm.prompt_containers + 1] = container
	end
end

function codx_kbm.prompt_tick()
	local kept = {}
	local list = codx_kbm.prompt_containers
	local first = math.max( 1, #list - 63 )
	for index = first, #list, 1 do
		local container = list[index]
		kept[#kept + 1] = container
		pcall( codx_kbm.helper_reapply, container )
	end
	codx_kbm.prompt_containers = kept
end

function codx_kbm.cursor_image()
	if LUI.UIMouseCursor ~= nil then
		LUI.UIMouseCursor.mouseTimeout = 86400000
	end
	local root = Engine.GetLuiRoot()
	if root == nil then
		return
	end
	local cursor = root:getChildById( "mouse_cursor" )
	if cursor == nil then
		if not Engine.UsesMouseCursor() or LUI.UIMouseCursor == nil then
			return
		end
		cursor = LUI.UIMouseCursor.new( {
			material = RegisterMaterial( "ui_cursor" )
		} )
		root:addElement( cursor )
	end
	if codx_kbm.active() then
		codx_kbm.cursor_hidden = nil
	elseif codx_kbm.cursor_hidden ~= cursor then
		cursor:animateToState( "hidden" )
		codx_kbm.cursor_hidden = cursor
	end
	if cursor == codx_kbm.cursor_set then
		return
	end
	cursor:setImage( RegisterMaterial( "ui_cursor" ) )
	codx_kbm.cursor_set = cursor
end

pcall( codx_kbm.wrap_build )
codx_kbm.refresh()

do
	local root = Engine.GetLuiRoot()
	if root then
		local host = LUI.UIElement.new()
		host.id = "codx_kbm_prompt_host"
		host:registerEventHandler( "codx_kbm_prompt_tick", function ()
			pcall( codx_kbm.refresh )
			pcall( codx_kbm.prompt_tick )
			pcall( codx_kbm.cursor_image )
		end )
		host:addElement( LUI.UITimer.new( 250, "codx_kbm_prompt_tick", nil, false, host ) )
		root:addElement( host )
	end
end
