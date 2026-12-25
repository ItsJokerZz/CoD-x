do
	local function local_member( state, slot, team )
		local ok, controller = pcall( Lobby.GetMemberControllerIndex, state, slot, team )
		if ok and type( controller ) == "number" and controller >= 0 and controller < 4 then
			return controller
		end
		return nil
	end

	local function local_value( read, state, slot, team )
		local controller = local_member( state, slot, team )
		if controller == nil then
			return nil
		end
		local ok, value = pcall( read, controller )
		return ok and value or nil
	end

	local function replace( name, read )
		local stock = Lobby[name]
		Lobby[name] = function ( state, slot, team, ... )
			local value = local_value( read, state, slot, team )
			if value then
				return value
			end
			return stock( state, slot, team, ... )
		end
	end

	local function hook_member_rank()
		if type( Lobby ) ~= "table" or type( Lobby.GetMemberRank ) ~= "function" or type( Lobby.GetMemberPrestigeLevel ) ~= "function" or type( Lobby.GetMemberControllerIndex ) ~= "function" or type( Lobby.GetRankForXP ) ~= "function" or Lobby.codxMemberRank then
			return
		end
		Lobby.codxMemberRank = true
		replace( "GetMemberRank", codx_stats.rank )
		replace( "GetMemberPrestigeLevel", codx_stats.prestige )
		if codx_stats.rank_icons and type( Lobby.GetMemberCustomRankIcons ) == "function" then
			replace( "GetMemberCustomRankIcons", codx_stats.rank_icons )
		end
	end

	hook_member_rank()
end
