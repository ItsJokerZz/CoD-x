do
	local pause_quit_after = "btn_MPPause_5"
	local pause_mute_id = "btn_MPPause_3"

	local function pause_gap_def( list )
		local rows = 0
		local ok = pcall( function ()
			local child = list:getFirstChild()
			while child do
				if type( child.id ) == "string" and string.find( child.id, "btn_MPPause_", 1, true ) == 1 then
					rows = rows + 1
				end
				child = child:getNextSibling()
			end
		end )
		if not ok or rows < 1 then
			rows = 3
		end
		pcall( function ()
			local dims = rawget( _G, "GenericMenuDims" )
			list:registerAnimationState( "codx_tall", {
				topAnchor = true,
				leftAnchor = true,
				bottomAnchor = false,
				rightAnchor = false,
				top = dims.menu_top,
				left = dims.menu_left,
				bottom = dims.menu_bottom + 40,
				right = dims.menu_right
			} )
			list:animateToState( "codx_tall" )
		end )
		local height = 467 - rows * 40.67
		if height < 0 then
			height = 0
		end
		return {
			type = "UIElement",
			id = "btn_MPPause_codx_gap",
			states = {
				default = {
					topAnchor = true,
					leftAnchor = true,
					rightAnchor = true,
					bottomAnchor = false,
					top = 0,
					height = height
				}
			}
		}
	end

	local function pause_quit_def( anchor )
		local properties = type( anchor.properties ) == "table" and anchor.properties or {}
		return {
			type = anchor.type or "UIGenericButton",
			id = "btn_MPPause_codx_quit",
			properties = {
				childNum = ( tonumber( properties.childNum ) or 5 ) + 1,
				text = codx_text( "CODX_QUIT_HOME_CAPS" ),
				button_text = codx_text( "CODX_QUIT_HOME_CAPS" ),
				button_action_func = MBh.PopupMenu( "codx_quit_popmenu", false, false )
			}
		}
	end

	local function hook_build_add_child()
		if not LUI or not LUI.MenuBuilder or type( LUI.MenuBuilder.BuildAddChild ) ~= "function" then
			return false
		end
		local original = LUI.MenuBuilder.BuildAddChild
		LUI.MenuBuilder.BuildAddChild = function ( parent, def, ... )
			if type( def ) == "table" and def.id == pause_mute_id then
				return nil
			end
			if type( def ) == "table" and def.id == "btn_MPTeamChange_3" then
				if ( codx_dvar( "codx_ks_selected" ) or "" ) ~= "" then
					return nil
				end
			end
			local child = original( parent, def, ... )
			if type( def ) == "table" and def.id == pause_quit_after and parent then
				pcall( original, parent, pause_gap_def( parent ) )
				local ok, failure = pcall( original, parent, pause_quit_def( def ) )
				if not ok then
					codx_report( "pause menu", failure )
				end
			end
			return child
		end
		return true
	end

	hook_build_add_child()
end
