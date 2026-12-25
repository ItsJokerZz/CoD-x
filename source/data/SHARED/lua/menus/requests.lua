do
	local function open_requested()
		local name = codx_dvar( "codx_lui_open" )
		if name == nil or name == "" then
			return
		end
		Engine.Exec( "set codx_lui_open \"\"" )
		local flow = LUI.FlowManager
		local popup = string.find( name, "_popmenu$" ) ~= nil
		local opened, problem = pcall( popup and flow.RequestPopupMenu or flow.RequestAddMenu, nil, name, popup, Engine.GetFirstActiveController(), false )
		if not opened then
			codx_report( "open " .. name, problem )
		end
	end

	local root = Engine.GetLuiRoot()
	if root and not root.codxLuiOpen then
		root.codxLuiOpen = true
		root:registerEventHandler( "codx_lui_open_poll", function ()
			pcall( open_requested )
		end )
		codx_menus.add_timer( root, "codx_lui_open_timer", 250, "codx_lui_open_poll" )
	end
end
