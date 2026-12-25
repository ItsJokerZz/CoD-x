do
	local daily_slot = "ch_marksman_iw5_dlcgun12"
	local advanced_guid = "0x100022c"

	local function daily_ref( id )
		return string.format( "ch_daily_%02d", id )
	end

	local function daily_total()
		if codx_loot.daily_total then
			return codx_loot.daily_total
		end
		local total = 0
		if type( GetChallengeName ) == "function" then
			for id = 1, 99, 1 do
				local ok, name = pcall( GetChallengeName, daily_ref( id ) )
				if not ok or type( name ) ~= "string" or name == "" then
					break
				end
				total = id
			end
		end
		codx_loot.daily_total = total
		return total
	end

	local function daily_reward_guid( ref )
		if type( GetChallengeReward ) ~= "function" then
			return nil
		end
		local ok, guid = pcall( GetChallengeReward, ref, 1 )
		if ok and type( guid ) == "string" and guid ~= "" then
			return guid
		end
		return nil
	end

	local function daily_switch_on()
		for index, name in ipairs( {
			"dailychallenge_killswitch",
			"dailychallenge_killswitch2"
		} ) do
			if Engine.GetDvarInt( name ) == 0 then
				pcall( Engine.SetDvarInt, name, 1 )
				Engine.Exec( "set " .. name .. " 1" )
			end
		end
	end

	function codx_loot.daily( controller )
		local day = tonumber( codx_dvar( "codx_loot_day" ) or "" )
		local total = daily_total()
		if not day or total == 0 then
			return nil
		end
		daily_switch_on()
		local ranked = CoD.StatsGroup.Ranked
		local want = day % total + 1
		local ref = daily_ref( want )
		local current = tonumber( Engine.GetPlayerDataEx( controller, ranked, "dailyChallengeId", 0 ) ) or 0
		if current ~= want then
			Engine.SetPlayerDataEx( controller, ranked, "dailyChallengeId", 0, want )
			Engine.SetPlayerDataEx( controller, ranked, "challengeState", daily_slot, 1 )
			Engine.SetPlayerDataEx( controller, ranked, "challengeProgress", daily_slot, 0 )
		end
		local tiers = 1
		if type( GetChallengeTierCount ) == "function" then
			local ok, value = pcall( GetChallengeTierCount, ref )
			tiers = ok and tonumber( value ) or 1
		end
		local target = 0
		if type( GetChallengeTarget ) == "function" then
			local ok, value = pcall( GetChallengeTarget, ref, 1 )
			target = ok and tonumber( value ) or 0
		end
		local state = tonumber( Engine.GetPlayerDataEx( controller, ranked, "challengeState", daily_slot ) ) or 1
		local progress = tonumber( Engine.GetPlayerDataEx( controller, ranked, "challengeProgress", daily_slot ) ) or 0
		local complete = state > math.max( 1, tiers )
		local reward = daily_reward_guid( ref )
		local advanced = reward ~= nil and string.lower( reward ) == advanced_guid or codx_dvar( "codx_loot_daily_kind" ) == "2"
		local done = codx_dvar( "codx_loot_daily_done" ) == "1" or codx_loot.daily_claimed == day
		if complete and not done then
			codx_loot.daily_claimed = day
			Engine.Exec( "set codx_loot_daily " .. ( advanced and 2 or 1 ) )
			done = true
		end
		local desc = ""
		if type( GetFieldForChallenge ) == "function" and AllChallengesTable then
			local ok, key = pcall( GetFieldForChallenge, ref, AllChallengesTable.Cols.Desc )
			if ok and type( key ) == "string" and key ~= "" then
				desc = Engine.Localize( key, target )
			end
		end
		return {
			ref = ref,
			desc = desc,
			target = target,
			progress = complete and target or math.min( progress, target ),
			done = done,
			advanced = advanced
		}
	end

	local function daily_state( state )
		local full = {
			topAnchor = true,
			bottomAnchor = false,
			leftAnchor = true,
			rightAnchor = false
		}
		for key, value in pairs( state ) do
			full[key] = value
		end
		return full
	end

	local function daily_image( state, material, color, alpha )
		state.material = RegisterMaterial( material )
		state.red = color.r
		state.green = color.g
		state.blue = color.b
		state.alpha = alpha
		local image = LUI.UIImage.new()
		image:registerAnimationState( "default", daily_state( state ) )
		image:animateToState( "default" )
		return image
	end

	local function daily_text( text, state, font, color, alignment )
		state.font = font
		state.alignment = alignment or LUI.Alignment.Left
		state.red = color.r
		state.green = color.g
		state.blue = color.b
		state.alpha = 1
		local label = LUI.UIText.new()
		label:registerAnimationState( "default", daily_state( state ) )
		label:animateToState( "default" )
		label:setText( text )
		return label
	end

	local function daily_card( menu, controller )
		if Engine.IsZombiesMode() then
			return
		end
		local info = codx_loot.daily( controller )
		if not info or not menu.list then
			return
		end
		local height = 92
		local pad = 8
		local image_width = 96
		local text_left = pad + image_width + pad
		local gold = Colors.mw1_green or Colors.yellow or Colors.white
		local grey = Colors.grey_c or Colors.white
		local body = CoD.TextSettings.BodyFont.Font
		local title = CoD.TextSettings.TitleFontSmall.Font
		local card = LUI.UIElement.new()
		card.id = "codx_daily_challenge"
		card:registerAnimationState( "default", {
			topAnchor = true,
			bottomAnchor = false,
			leftAnchor = true,
			rightAnchor = true,
			top = 0,
			height = height + pad,
			left = 0,
			right = 0
		} )
		card:animateToState( "default" )
		card:addElement( daily_image( {
			top = pad,
			height = height,
			left = 0,
			right = 0,
			rightAnchor = true
		}, "white", Colors.black, 0.55 ) )
		card:addElement( daily_image( {
			top = pad + ( height - image_width * 9 / 16 ) / 2 - 8,
			height = image_width * 9 / 16,
			left = pad,
			width = image_width
		}, info.advanced and "s1_supply_drop_mtx" or "s1_supply_drop", Colors.white, 1 ) )
		card:addElement( daily_text( Engine.Localize( info.advanced and "@LUA_MENU_SUPPLY_DROP_MTX" or "@LUA_MENU_SUPPLY_DROP" ), {
			top = pad + height - 22,
			height = 14,
			left = pad,
			width = image_width
		}, body, gold, LUI.Alignment.Center ) )
		local title_text = Engine.Localize( "@CHALLENGE_DAILY_CHALLENGE" )
		local desc_top = pad + 28
		if type( GetTextDimensions ) == "function" and type( CoD.DesignGridHelper ) == "function" then
			local _, _, title_width = GetTextDimensions( title_text, title, 18 )
			if ( title_width or 0 ) > CoD.DesignGridHelper( 6, 1 ) - text_left - pad then
				desc_top = pad + 46
			end
		end
		card:addElement( daily_text( title_text, {
			top = pad + 6,
			height = 18,
			left = text_left,
			right = -pad,
			rightAnchor = true
		}, title, Colors.white ) )
		card:addElement( daily_text( info.desc, {
			top = desc_top,
			height = 14,
			left = text_left,
			right = -pad,
			rightAnchor = true
		}, body, grey ) )
		local fraction = info.target > 0 and math.min( 1, info.progress / info.target ) or 0
		card:addElement( daily_image( {
			top = pad + height - 16,
			height = 6,
			left = text_left,
			right = -pad - 52,
			rightAnchor = true
		}, "white", Colors.white, 0.2 ) )
		if fraction > 0 then
			card:addElement( daily_image( {
				top = pad + height - 16,
				height = 6,
				left = text_left,
				width = math.max( 1, math.floor( 140 * fraction ) )
			}, "white", gold, 1 ) )
		end
		card:addElement( daily_text( info.progress .. " / " .. info.target, {
			top = pad + height - 20,
			height = 14,
			left = -pad - 48,
			right = -pad,
			leftAnchor = false,
			rightAnchor = true
		}, body, info.done and gold or grey, LUI.Alignment.Right ) )
		menu.list:addElement( card )
	end

	local function hook_lobby()
		if not LUI or not LUI.MenuBuilder or type( LUI.MenuBuilder.m_types_build ) ~= "table" then
			return false
		end
		local types = LUI.MenuBuilder.m_types_build
		local original = types.menu_xboxlive
		if type( original ) ~= "function" then
			return false
		end
		types.menu_xboxlive = function ( root, properties, ... )
			local menu = original( root, properties, ... )
			local controller = type( properties ) == "table" and ( properties.exclusiveController or properties.controller ) or nil
			if type( controller ) ~= "number" then
				controller = Engine.GetFirstActiveController()
			end
			local ok, err = pcall( daily_card, menu, controller )
			if not ok then
				codx_report( "daily challenge card", err )
			end
			return menu
		end
		return true
	end

	pcall( hook_lobby )
end
