//! Living war: hands out jobs for one side. It only knows what its own groups have seen, never the enemy's real numbers.
class WADE_LW_Commander
{
	protected static const int MAX_ATTACKERS = 4;

	//------------------------------------------------------------------------------------------------
	void Think(WADE_LW_War war, int side)
	{
		RunAttacks(war, side);

		array<int> free = {};
		int alive = 0;
		foreach (WADE_LW_Group group : war.m_aGroups)
		{
			if (group.m_iSide != side || !group.IsAlive())
				continue;

			alive += 1;
			if (group.m_iJob == WADE_LW_EJob.NONE && !group.m_bBusy && group.m_iContacts == 0)
				free.Insert(group.m_iId);
		}

		for (int i = free.Count() - 1; i >= 0; i--)
		{
			if (war.m_aGroups[free[i]].IsWeak())
			{
				Rest(war, war.m_aGroups[free[i]]);
				free.Remove(i);
			}
		}

		if (war.m_fTime >= war.m_aNextAttack[side] && !HasAttack(war, side))
			PlanAttack(war, side, free);

		while (!free.IsEmpty())
		{
			int pick = war.m_Random.Index(free.Count());
			GiveJob(war, war.m_aGroups[free[pick]], alive);
			free.Remove(pick);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void GiveJob(WADE_LW_War war, WADE_LW_Group group, int alive)
	{
		if (CountJob(war, group.m_iSide, WADE_LW_EJob.DEFEND) * 100 < alive * 45 && Defend(war, group))
			return;

		if (CountJob(war, group.m_iSide, WADE_LW_EJob.RESUPPLY) < 2 && Resupply(war, group))
			return;

		float ambush = 0.2;
		if (group.m_iSide == WADE_LW_ESide.INSURGENT)
			ambush = 0.5;

		if (war.m_Random.Chance(ambush) && Ambush(war, group))
			return;

		Patrol(war, group);
	}

	//------------------------------------------------------------------------------------------------
	protected int CountJob(WADE_LW_War war, int side, int job)
	{
		int count = 0;
		foreach (WADE_LW_Group group : war.m_aGroups)
		{
			if (group.m_iSide == side && group.IsAlive() && group.m_iJob == job)
				count += 1;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected void Rest(WADE_LW_War war, WADE_LW_Group group)
	{
		int home = war.FindHome(group, true);
		if (home < 0)
			home = war.FindHome(group, false);

		group.m_iJob = WADE_LW_EJob.REST;
		group.m_fWait = 7200;
		if (home >= 0)
			war.SendTo(group, home);
	}

	//------------------------------------------------------------------------------------------------
	//! Men of a side that guard a place or are on their way to do so.
	protected int CountGuards(WADE_LW_War war, int side, int place)
	{
		int men = 0;
		foreach (WADE_LW_Group group : war.m_aGroups)
		{
			if (group.m_iSide != side || !group.IsAlive() || group.m_iJob != WADE_LW_EJob.DEFEND)
				continue;

			if (group.m_iGoal == place || (group.m_iGoal < 0 && group.IsAt(place)))
				men += group.m_iMen;
		}

		return men;
	}

	//------------------------------------------------------------------------------------------------
	//! Enemies a side believes to be at a place. Old reports count for nothing.
	protected int GetKnownEnemies(WADE_LW_War war, int side, WADE_LW_Place place)
	{
		if (place.m_aSeenAt[side] < 0 || war.m_fTime - place.m_aSeenAt[side] > WADE_LW_Settings.REPORT_LIFE)
			return 0;

		return place.m_aSeenMen[side];
	}

	//------------------------------------------------------------------------------------------------
	protected bool Defend(WADE_LW_War war, WADE_LW_Group group)
	{
		int best = -1;
		float bestScore = 0.6;
		foreach (WADE_LW_Place place : war.m_aPlaces)
		{
			if (!place.IsHomeOf(group.m_iSide) || place.m_iKind == WADE_LW_EPlace.BASE)
				continue;

			int wanted = place.m_iValue * 3 + GetKnownEnemies(war, group.m_iSide, place) / 2;
			int missing = wanted - CountGuards(war, group.m_iSide, place.m_iId);
			if (missing <= 1)
				continue;

			float time = war.GetTravelTime(group, war.GetTimesTo(place.m_iId, group.m_iSide));
			float score = missing * war.m_Random.Range(0.6, 1.4) / (1 + time / 1800);
			if (score > bestScore)
			{
				best = place.m_iId;
				bestScore = score;
			}
		}

		if (best < 0)
			return false;

		group.m_iJob = WADE_LW_EJob.DEFEND;
		group.m_fWait = war.m_Random.Range(5400, 14400);
		war.SendTo(group, best);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Carries supplies from the base or a cache to the place that needs them most.
	protected bool Resupply(WADE_LW_War war, WADE_LW_Group group)
	{
		int needy = -1;
		float lowest = 22;
		foreach (WADE_LW_Place place : war.m_aPlaces)
		{
			if (!place.IsHomeOf(group.m_iSide) || !place.CanBeHeld() || place.m_fStock >= lowest)
				continue;

			if (IsSupplied(war, group.m_iSide, place.m_iId))
				continue;

			needy = place.m_iId;
			lowest = place.m_fStock;
		}

		if (needy < 0)
			return false;

		int source = -1;
		float bestTime = 14400;
		array<float> times = war.GetTimesTo(needy, group.m_iSide);
		foreach (WADE_LW_Place store : war.m_aPlaces)
		{
			bool gives = store.m_iKind == WADE_LW_EPlace.BASE || store.m_iKind == WADE_LW_EPlace.CACHE;
			if (!gives || !store.IsHomeOf(group.m_iSide) || store.m_fStock < WADE_LW_Settings.CARGO)
				continue;

			float time = war.GetTravelTime(group, war.GetTimesTo(store.m_iId, group.m_iSide));
			time += times[store.m_iId];
			if (time < bestTime)
			{
				source = store.m_iId;
				bestTime = time;
			}
		}

		if (source < 0)
			return false;

		group.m_iJob = WADE_LW_EJob.RESUPPLY;
		group.m_fCargo = 0;
		group.m_iDeliverTo = needy;
		war.SendTo(group, source);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsSupplied(WADE_LW_War war, int side, int place)
	{
		foreach (WADE_LW_Group group : war.m_aGroups)
		{
			if (group.m_iSide == side && group.IsAlive() && group.m_iDeliverTo == place)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Lies in wait beside a road the enemy is likely to use.
	protected bool Ambush(WADE_LW_War war, WADE_LW_Group group)
	{
		int enemy = WADE_LW_War.GetEnemy(group.m_iSide);
		int best = -1;
		float bestScore = 0;
		int count = war.m_aLegs.Count();
		for (int i = 0; i < count; i++)
		{
			WADE_LW_Leg leg = war.m_aLegs[i];
			if (leg.m_bOffRoad || leg.m_fLength < 700)
				continue;

			int likely = 1;
			if (war.m_aPlaces[leg.m_iFrom].m_iHolder == enemy)
				likely += 2;

			if (war.m_aPlaces[leg.m_iTo].m_iHolder == enemy)
				likely += 2;

			float time = war.GetTravelTime(group, war.GetTimesTo(leg.m_iFrom, group.m_iSide));
			float score = likely * war.m_Random.Range(0.3, 1.5) / (1 + time / 2400);
			if (score > bestScore)
			{
				best = i;
				bestScore = score;
			}
		}

		if (best < 0)
			return false;

		group.m_iJob = WADE_LW_EJob.AMBUSH;
		group.m_fWait = war.m_Random.Range(3600, 9000);
		float share = war.m_Random.Range(0.25, 0.75);
		war.SendToLeg(group, best, war.m_aLegs[best].m_fLength * share);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Walks to some place that isn't in enemy hands and has a look around.
	protected void Patrol(WADE_LW_War war, WADE_LW_Group group)
	{
		int best = -1;
		float bestScore = 0;
		foreach (WADE_LW_Place place : war.m_aPlaces)
		{
			if (place.m_iKind == WADE_LW_EPlace.CACHE || place.m_iKind == WADE_LW_EPlace.BASE || place.m_iHolder == WADE_LW_War.GetEnemy(group.m_iSide) || group.IsAt(place.m_iId))
				continue;

			float interest = 1;
			if (place.CanBeHeld() && place.m_iHolder == WADE_LW_ESide.NONE)
				interest = 2;

			float time = war.GetTravelTime(group, war.GetTimesTo(place.m_iId, group.m_iSide));
			float score = interest * war.m_Random.Range(0.2, 1) / (1 + time / 2400);
			if (score > bestScore)
			{
				best = place.m_iId;
				bestScore = score;
			}
		}

		if (best < 0)
			return;

		group.m_iJob = WADE_LW_EJob.PATROL;
		group.m_fWait = war.m_Random.Range(900, 2400);
		war.SendTo(group, best);
	}

	//------------------------------------------------------------------------------------------------
	//! Attacks
	//------------------------------------------------------------------------------------------------
	protected bool HasAttack(WADE_LW_War war, int side)
	{
		foreach (WADE_LW_Attack attack : war.m_aAttacks)
		{
			if (attack.m_iSide == side)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void PlanAttack(WADE_LW_War war, int side, array<int> free)
	{
		int target = PickTarget(war, side, free);
		if (target < 0)
			return;

		array<float> times = war.GetTimesTo(target, side);
		array<int> chosen = {};
		int men = 0;
		int wanted = GetExpectedDefenders(war, side, war.m_aPlaces[target]) * WADE_LW_Settings.ATTACK_ODDS + 4;
		while (men < wanted && chosen.Count() < MAX_ATTACKERS)
		{
			int best = -1;
			float bestTime;
			foreach (int id : free)
			{
				if (chosen.Contains(id))
					continue;

				float time = war.GetTravelTime(war.m_aGroups[id], times);
				if (best >= 0 && time >= bestTime)
					continue;

				best = id;
				bestTime = time;
			}

			if (best < 0)
				break;

			chosen.Insert(best);
			men += war.m_aGroups[best].m_iMen;
		}

		if (men < wanted)
			return;

		int rally = PickRally(war, side, target, war.m_aGroups[chosen[0]]);
		if (rally < 0)
			return;

		WADE_LW_Attack attack = new WADE_LW_Attack();
		attack.m_iSide = side;
		attack.m_iTarget = target;
		attack.m_iRally = rally;
		foreach (int member : chosen)
		{
			attack.m_aGroups.Insert(member);
			war.m_aGroups[member].m_iJob = WADE_LW_EJob.ATTACK;
			war.SendTo(war.m_aGroups[member], rally);
			free.RemoveItem(member);
		}

		war.m_aAttacks.Insert(attack);
	}

	//------------------------------------------------------------------------------------------------
	//! What a side has seen at a place, or a guess from how much the place matters.
	protected int GetExpectedDefenders(WADE_LW_War war, int side, WADE_LW_Place place)
	{
		int known = GetKnownEnemies(war, side, place);
		if (known > 0)
			return known;

		if (place.m_iHolder == WADE_LW_ESide.NONE)
			return 0;

		return place.m_iValue * 3;
	}

	//------------------------------------------------------------------------------------------------
	protected int PickTarget(WADE_LW_War war, int side, array<int> free)
	{
		int best = -1;
		float bestScore = 0;
		foreach (WADE_LW_Place place : war.m_aPlaces)
		{
			if (!place.CanBeHeld() || place.m_iHolder == side)
				continue;

			array<float> times = war.GetTimesTo(place.m_iId, side);
			float nearest = 999999;
			foreach (int id : free)
			{
				nearest = Math.Min(nearest, war.GetTravelTime(war.m_aGroups[id], times));
			}

			float score = (place.m_iValue * 4 + 6) * war.m_Random.Range(0.5, 1.5) - GetExpectedDefenders(war, side, place) * 0.5 - nearest / 1200;
			if (score > bestScore)
			{
				best = place.m_iId;
				bestScore = score;
			}
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! The next place on the way to the target where the groups can meet unseen.
	protected int PickRally(WADE_LW_War war, int side, int target, WADE_LW_Group leader)
	{
		int best = -1;
		float bestTime = 999999;
		foreach (WADE_LW_Leg leg : war.m_aLegs)
		{
			if (leg.m_iFrom != target && leg.m_iTo != target)
				continue;

			WADE_LW_Place place = war.m_aPlaces[leg.GetOtherEnd(target)];
			if (place.m_iKind == WADE_LW_EPlace.CACHE || place.m_iHolder == WADE_LW_War.GetEnemy(side))
				continue;

			float time = war.GetTravelTime(leader, war.GetTimesTo(place.m_iId, side)) + leg.GetTime();
			if (time < bestTime)
			{
				best = place.m_iId;
				bestTime = time;
			}
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected void RunAttacks(WADE_LW_War war, int side)
	{
		for (int i = war.m_aAttacks.Count() - 1; i >= 0; i--)
		{
			WADE_LW_Attack attack = war.m_aAttacks[i];
			if (attack.m_iSide == side && !RunAttack(war, attack))
			{
				war.m_aAttacks.Remove(i);
				float pause = war.m_Random.Range(0.6, 1.6);
				war.m_aNextAttack[side] = war.m_fTime + WADE_LW_Settings.ATTACK_PAUSE * pause;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Returns false once the attack is over.
	protected bool RunAttack(WADE_LW_War war, WADE_LW_Attack attack)
	{
		attack.m_fAge += WADE_LW_Settings.ORDERS;
		int men = 0;
		bool ready = true;
		for (int i = attack.m_aGroups.Count() - 1; i >= 0; i--)
		{
			WADE_LW_Group group = war.m_aGroups[attack.m_aGroups[i]];
			if (!group.IsAlive() || group.m_iJob != WADE_LW_EJob.ATTACK)
			{
				attack.m_aGroups.Remove(i);
				continue;
			}

			men += group.m_iMen;
			if (group.IsMoving())
				ready = false;
		}

		if (attack.m_aGroups.IsEmpty())
			return false;

		WADE_LW_Place target = war.m_aPlaces[attack.m_iTarget];
		if (target.m_iHolder == attack.m_iSide)
		{
			Finish(war, attack, true);
			return false;
		}

		if (attack.m_bLaunched)
		{
			if (attack.m_fAge < WADE_LW_Settings.RALLY_LIMIT)
				return true;

			Finish(war, attack, false);
			return false;
		}

		if (!ready && attack.m_fAge < WADE_LW_Settings.RALLY_LIMIT)
			return true;

		if (men < GetExpectedDefenders(war, attack.m_iSide, target))
		{
			Finish(war, attack, false);
			return false;
		}

		attack.m_bLaunched = true;
		attack.m_fAge = 0;
		foreach (int id : attack.m_aGroups)
		{
			war.SendTo(war.m_aGroups[id], attack.m_iTarget);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! After a success one group stays behind to guard the place. The others are free for new jobs.
	protected void Finish(WADE_LW_War war, WADE_LW_Attack attack, bool taken)
	{
		bool guarded = !taken;
		foreach (int id : attack.m_aGroups)
		{
			WADE_LW_Group group = war.m_aGroups[id];
			group.Stop();
			group.m_iJob = WADE_LW_EJob.NONE;
			if (guarded)
				continue;

			guarded = true;
			group.m_iJob = WADE_LW_EJob.DEFEND;
			group.m_fWait = war.m_Random.Range(5400, 14400);
			war.SendTo(group, attack.m_iTarget);
		}
	}
}
