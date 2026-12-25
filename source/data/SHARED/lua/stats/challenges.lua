do
	local function challenges_on()
		return Engine.GetDvarBool( "cg_unlockall_challenges" ) == true
	end

	local function challenge_tiers( ref )
		if type( ref ) ~= "string" or string.find( ref, "^ch_daily_" ) or type( GetChallengeTierCount ) ~= "function" then
			return 0
		end
		local ok, tiers = pcall( GetChallengeTierCount, ref )
		return ok and tonumber( tiers ) or 0
	end

	local function needed_tiers( ref )
		local tier = codx_stats.needed_tier and codx_stats.needed_tier( ref ) or nil
		if tier == 0 then
			return challenge_tiers( ref )
		end
		return tier or 0
	end

	local function target_for( ref, tiers )
		if tiers <= 0 or type( GetChallengeTarget ) ~= "function" then
			return nil
		end
		local ok, target = pcall( GetChallengeTarget, ref, tiers )
		return ok and tonumber( target ) or nil
	end

	local function hook_challenges()
		if not Engine or type( Engine.GetChallengeState ) ~= "function" or type( Engine.GetChallengeProgress ) ~= "function" then
			return
		end
		local stock_state = Engine.GetChallengeState
		local stock_progress = Engine.GetChallengeProgress
		Engine.GetChallengeState = function ( controller, ref, ... )
			local tiers = challenges_on() and challenge_tiers( ref ) or 0
			if tiers > 0 then
				return tiers + 1
			end
			local needed = needed_tiers( ref )
			if needed > 0 then
				return math.max( tonumber( stock_state( controller, ref, ... ) ) or 0, needed + 1 )
			end
			return stock_state( controller, ref, ... )
		end
		Engine.GetChallengeProgress = function ( controller, ref, ... )
			local target = challenges_on() and target_for( ref, challenge_tiers( ref ) ) or nil
			if target then
				return target
			end
			target = target_for( ref, needed_tiers( ref ) )
			if target and target > ( tonumber( stock_progress( controller, ref, ... ) ) or 0 ) then
				return target
			end
			return stock_progress( controller, ref, ... )
		end
	end

	hook_challenges()
end
