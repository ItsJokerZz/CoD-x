do
	local function open_motd()
		if Lobby.IsInPrivateParty() and not Lobby.IsPrivatePartyHost() then
			return false
		end
		local controller = Engine.GetFirstActiveController()
		if not Engine.IsProfileSignedIn( controller ) or not codx_menus.motd_due() then
			return false
		end
		codx_menus.open_motd( controller, "CODX_MOTD_TITLE", "codx_logo" )
		return true
	end

	if LUI and type( LUI.MOTD ) == "table" then
		LUI.MOTD.TryForceOpenMOTD = open_motd
	else
		codx_report( "message of the day", "LUI.MOTD not found" )
	end
end

do
	local discord_link = "https://discord.gg/RjG4Whf"
	local featured = {
		{
			title = "Discord",
			image = "h1_motd_360x200_mp_crash",
			popup_image = "h1_motd_620x580_mp_crash",
			text = function ()
				return codx_text( "CODX_FEATURED_DISCORD", discord_link )
			end
		},
		{
			title = codx_text( "CODX_FEATURED_DEPOT_TITLE" ),
			image = "h1_motd_dlc_360x200_ch_mtx6_kits",
			popup_image = "h1_motd_dlc_620x580_ch_mtx6_kits",
			popup_action = "depot",
			text = function ()
				return "^3" .. codx_text( "CODX_FEATURED_DEPOT_SUB" ) .. "^7\n\n" .. codx_text( "CODX_FEATURED_DEPOT" )
			end
		},
		{
			title = codx_text( "CODX_FEATURED_MODS_TITLE" ),
			image = "h1_motd_360x200_mp_countdown",
			popup_image = "h1_motd_620x580_mp_countdown",
			text = function ()
				return codx_text( "CODX_FEATURED_MODS" )
			end
		}
	}
	local function featured_message( index )
		local entry = featured[index]
		if not entry then
			return nil
		end
		return {
			messageID = 9000 + index,
			action = "popup",
			action_title = entry.title,
			title = entry.title,
			image = entry.image,
			content_short = "",
			content_long = entry.text(),
			popup_action = entry.popup_action or "",
			popup_image = entry.popup_image,
			noHtml = true
		}
	end
	local zero_based = false
	if Engine and type( Engine.MarketingGetMessage ) == "function" and LUI and LUI.MarketingLocation then
		local original = Engine.MarketingGetMessage
		Engine.MarketingGetMessage = function ( controller, location, index, ... )
			local message = original( controller, location, index, ... )
			if message ~= nil or location ~= LUI.MarketingLocation.Featured or type( index ) ~= "number" then
				return message
			end
			if index == 0 then
				zero_based = true
			end
			return featured_message( zero_based and index + 1 or index )
		end
	else
		codx_report( "featured", "MarketingGetMessage not found" )
	end
end
