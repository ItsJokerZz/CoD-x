codx_menus.wrap_pause( function ( label )
	local muted = type( label ) == "string" and string.find( label, "MUTE_PLAYERS", 1, true ) ~= nil
	return muted, codx_menus.hidden_button()
end )
