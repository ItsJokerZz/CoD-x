do
	local PING_HEADER_WIDTH = 32
	local PING_ROW_WIDTH = 40
	local SCORELIST_WIDTH = 325
	local SCORELIST_HEIGHT = 500
	local SCORELIST_RIGHT = -10

	local function ping_column( list )
		if type( list ) ~= "table" then
			return
		end
		local count = #list
		if count < 1 then
			return
		end
		for index = 1, count do
			local column = list[index]
			if type( column ) ~= "table" or type( column[2] ) ~= "string" or type( column[3] ) ~= "number" or type( column[4] ) ~= "number" then
				return
			end
			if column[2] == "ping" then
				return
			end
		end
		list[count + 1] = { codx_text( "CODX_PING" ), "ping", PING_HEADER_WIDTH, PING_ROW_WIDTH }
	end

	local function hook_scoreboard()
		local base_ipairs = rawget( _G, "ipairs" )
		local hooked = false
		for name, module in pairs( package.loaded ) do
			if type( name ) == "string" and type( module ) == "table" and string.find( string.lower( name ), "scorelisthud", 1, true ) then
				if not rawget( module, "codxPing" ) then
					rawset( module, "codxPing", true )
					rawset( module, "ipairs", function ( list )
						pcall( ping_column, list )
						return base_ipairs( list )
					end )
				end
				hooked = true
			end
		end
		return hooked
	end

	local function wide_state( width, alpha )
		return {
			topAnchor = true,
			leftAnchor = false,
			bottomAnchor = false,
			rightAnchor = true,
			top = 0,
			height = SCORELIST_HEIGHT,
			right = SCORELIST_RIGHT,
			width = width,
			alpha = alpha
		}
	end

	local function widen( hud )
		hud:registerAnimationState( "codx_active", wide_state( SCORELIST_WIDTH + PING_ROW_WIDTH, 1 ) )
		local animate = hud.animateToState
		hud.animateToState = function ( self, name, ... )
			if name == "active" then
				name = "codx_active"
			end
			return animate( self, name, ... )
		end
	end

	local function widen_scoreboard()
		local types = LUI.MenuBuilder and LUI.MenuBuilder.m_types
		local build = type( types ) == "table" and rawget( types, "scorelistHudDef" )
		if type( build ) ~= "function" or rawget( types, "codxPingWide" ) then
			return
		end
		rawset( types, "codxPingWide", true )
		rawset( types, "scorelistHudDef", function ( ... )
			local hud = build( ... )
			local ok, failure = pcall( widen, hud )
			if not ok then
				codx_report( "scoreboard", failure )
			end
			return hud
		end )
	end

	pcall( widen_scoreboard )

	if not hook_scoreboard() and LUI.MenuBuilder and type( LUI.MenuBuilder.registerType ) == "function" then
		local register = LUI.MenuBuilder.registerType
		local done = false
		LUI.MenuBuilder.registerType = function ( ... )
			local result = register( ... )
			if not done then
				done = hook_scoreboard()
			end
			pcall( widen_scoreboard )
			return result
		end
	end
end
