do
	local browser = codx_browser
	local password = { address = nil, text = "", waiting = false }

	function password.clean( text )
		return ( string.gsub( text or "", "[\"\\;%c]", "" ) )
	end

	function password.connect( address, text )
		browser.set( "password", "\"" .. password.clean( text ) .. "\"" )
		browser.set( "joined", address )
		browser.set( "connect", address )
	end

	function password.ask( controller )
		local limit = type( Lobby ) == "table" and tonumber( Lobby.PasswordLength ) or 32
		local kind = type( CoD ) == "table" and type( CoD.KeyboardInputTypes ) == "table" and tonumber( CoD.KeyboardInputTypes.Password ) or nil
		password.waiting = true
		if kind then
			Engine.OpenScreenKeyboard( controller, codx_text( "CODX_PASSWORD" ), password.text, limit, false, false, kind )
		else
			Engine.OpenScreenKeyboard( controller, codx_text( "CODX_PASSWORD" ), password.text, limit, false, false )
		end
	end

	function browser.password_typed( element, event )
		if not password.waiting then
			return
		end
		password.waiting = false
		local address = password.address
		if type( event.text ) ~= "string" or not address or address == "" then
			return
		end
		password.text = password.clean( event.text )
		password.connect( address, password.text )
	end

	function browser.join( element, event )
		local fields = browser.split( browser.record( event.idx ) or "" )
		local address = fields[7]
		if not address or address == "" then
			return
		end
		local controller = event.controller or Engine.GetFirstActiveController()
		local refused = codx_title.browser.refuse and codx_title.browser.refuse( fields )
		if refused then
			LUI.FlowManager.RequestPopupMenu( element, refused, true, controller, false )
			return
		end
		if fields[12] == "1" then
			if password.address ~= address then
				password.text = ""
			end
			password.address = address
			password.ask( controller )
			return
		end
		password.connect( address, "" )
	end

	local function helper( element, button, text )
		element:processEvent( {
			name = "add_button_helper_text",
			button_ref = button,
			helper_text = text,
			side = "left",
			clickable = true
		} )
	end

	function browser.favorite_helper( element, favorite )
		local data = LUI.FlowManager.GetMenuScopedDataFromElement( element )
		if data and data.menu then
			helper( data.menu, "button_alt2", codx_text( favorite and "CODX_UNFAVORITE" or "CODX_FAVORITE" ) )
		end
	end

	local function add_helpers( element )
		helper( element, "button_action", Engine.Localize( "@MENU_JOIN_GAME1" ) )
		element:processEvent( LUI.ButtonHelperText.CommonEvents.addBackButton )
		helper( element, "button_alt1", Engine.Localize( "@MENU_SB_TOOLTIP_BTN_REFRESH" ) )
		helper( element, "button_alt2", codx_text( "CODX_FAVORITE" ) )
	end

	function browser.create( element, event )
		local data = LUI.FlowManager.GetMenuScopedDataFromElement( element )
		data.menu = element
		data.signature = nil
		add_helpers( element )
	end

	function browser.refresh_helpers( element, event )
		add_helpers( element )
		if browser.focused then
			browser.favorite_helper( element, browser.is_favorite( browser.focused.address ) )
		end
	end

	local function rebuild( list )
		list:processEvent( {
			name = "refresh_scroll_list",
			dispatchChildren = true
		} )
		codx_wrap_lists( list )
	end

	function browser.update( element, event )
		local data = LUI.FlowManager.GetMenuScopedDataFromElement( element )
		local signature = browser.signature()
		if signature ~= data.signature then
			data.signature = signature
			rebuild( element )
			element:dispatchEventToRoot( {
				name = browser.id( "bar_hide" ),
				dispatchChildren = true
			} )
			element:processEvent( {
				name = "gain_focus",
				immediate = true
			} )
		end
	end

	function browser.refresh( element, event )
		browser.set( "refresh", "1" )
		local data = LUI.FlowManager.GetMenuScopedDataFromElement( element )
		data.signature = nil
		if data.serverList then
			data.serverList:processEvent( {
				name = "lose_focus",
				immediate = true
			} )
			rebuild( data.serverList )
		end
	end

	function browser.toggle_favorite( element, event )
		if not browser.focused then
			return
		end
		local favorite = not browser.is_favorite( browser.focused.address )
		browser.set( "favorite", browser.focused.address )
		browser.tell( element, "fav_state", { favorite = favorite } )
	end

	function browser.switch_tab( element, step )
		browser.tab = browser.tab + step
		if browser.tab < 1 then
			browser.tab = #browser.tabs
		elseif #browser.tabs < browser.tab then
			browser.tab = 1
		end
		browser.focused = nil
		browser.tell( element, "tab", { tab = browser.tab } )
		if browser.tab == 2 then
			browser.set( "refresh", "1" )
		end
	end

	function browser.status_text()
		if browser.value( "state" ) == "searching" then
			return codx_text( "CODX_RETRIEVING_SERVERS" )
		end
		local count = #browser.rows()
		if count == 1 then
			return codx_text( "CODX_ONE_SERVER" )
		end
		return codx_text( "CODX_SERVER_COUNT", count )
	end
end
