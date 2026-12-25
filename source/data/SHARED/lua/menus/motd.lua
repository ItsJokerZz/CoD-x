function codx_menus.motd_due()
	return Engine.GetDvarString( "codx_motd_due" ) == "1"
end

function codx_menus.open_motd( controller, title, image )
	LUI.FlowManager.RequestPopupMenu( nil, "motd_main", true, controller, false, {
		popupDataQueue = {
			{
				title = codx_text( title ),
				content_long = Engine.GetDvarString( "motd" ),
				popup_image = image,
				noHtml = true,
				debug_id = "motd_motd"
			}
		}
	} )
end

function codx_menus.wrap_popups( before )
	local flow = LUI and LUI.FlowManager
	if not flow or type( flow.RequestPopupMenu ) ~= "function" then
		return
	end
	local request_popup = flow.RequestPopupMenu
	flow.RequestPopupMenu = function ( menu, name, ... )
		name = codx_menus.popup_name( name )
		if before then
			before( name )
		end
		if name == "motd_main" then
			if not codx_menus.motd_due() then
				return nil
			end
			Engine.Exec( "set codx_motd_due 0" )
			Engine.Exec( "set codx_motd_seen 1" )
		end
		return request_popup( menu, name, ... )
	end
end
