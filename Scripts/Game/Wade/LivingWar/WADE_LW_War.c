//! Living war: the whole war as plain numbers. It knows nothing about the game world, so it runs the same with or
//! without players near, and the time a server was off can be worked out in one go.
class WADE_LW_War
{
	string m_sMap;
	float m_fMapSize;
	ref WADE_LW_Random m_Random = new WADE_LW_Random();
	ref array<ref WADE_LW_Place> m_aPlaces = {};
	ref array<ref WADE_LW_Leg> m_aLegs = {};
	ref array<ref WADE_LW_Group> m_aGroups = {};
	ref array<ref WADE_LW_Contact> m_aContacts = {};
	ref array<ref WADE_LW_Attack> m_aAttacks = {};
	ref WADE_LW_Commander m_Commander = new WADE_LW_Commander();

	//! Places and legs that come with the map. Everything after them was added by the campaign.
	int m_iMapPlaces;
	int m_iMapLegs;

	//! Seconds since the campaign began, and times the mission has been started.
	float m_fTime;
	int m_iSession;
	int m_iWinner = WADE_LW_ESide.NONE;
	float m_fCacheTimer;
	//! Real date of the last save, in seconds since 1970. 0 if it was never saved.
	int m_iSavedAt;
	//! Seconds of the time the server was off still to work out. Not part of the war file: that is finished before anything is saved.
	protected float m_fAbsenceLeft;
	//! Men each side can still send forward.
	ref array<float> m_aPool = {0, 0};
	ref array<float> m_aNextOrders = {0, 0};
	ref array<float> m_aNextAttack = {0, 0};
	//! Men lost, fights and places taken so far, by side.
	ref array<int> m_aLost = {0, 0};
	ref array<int> m_aTaken = {0, 0};
	int m_iFights;
	//! The latest events, for the admin view only.
	ref array<string> m_aLog = {};
	//! Walking times by goal and side, see GetTimesTo.
	protected ref array<ref array<float>> m_aTimes = {};

	//------------------------------------------------------------------------------------------------
	static float Distance(float x1, float z1, float x2, float z2)
	{
		float dx = x2 - x1;
		float dz = z2 - z1;
		return Math.Sqrt(dx * dx + dz * dz);
	}

	//------------------------------------------------------------------------------------------------
	static int GetEnemy(int side)
	{
		return 1 - side;
	}

	//------------------------------------------------------------------------------------------------
	//! Building the map
	//------------------------------------------------------------------------------------------------
	WADE_LW_Place AddPlace(string name, int kind, float x, float z, int value, int holder)
	{
		WADE_LW_Place place = new WADE_LW_Place();
		place.m_iId = m_aPlaces.Count();
		place.m_sName = name;
		place.m_iKind = kind;
		place.m_fX = x;
		place.m_fZ = z;
		place.m_iValue = value;
		place.m_iHolder = holder;
		m_aPlaces.Insert(place);
		return place;
	}

	//------------------------------------------------------------------------------------------------
	//! Points are written as "x z x z", from the first place to the second.
	void AddLeg(int from, int to, bool offRoad, string points)
	{
		WADE_LW_Leg leg = new WADE_LW_Leg();
		leg.m_iFrom = from;
		leg.m_iTo = to;
		leg.m_bOffRoad = offRoad;

		array<string> numbers = {};
		points.Split(" ", numbers, true);
		int count = numbers.Count();
		for (int i = 0; i + 1 < count; i += 2)
		{
			leg.AddPoint(numbers[i].ToInt(), numbers[i + 1].ToInt());
		}

		m_aLegs.Insert(leg);
		m_aTimes.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! Call once, after the last place and leg of the map.
	void CloseMap(string name, float size)
	{
		m_sMap = name;
		m_fMapSize = size;
		m_iMapPlaces = m_aPlaces.Count();
		m_iMapLegs = m_aLegs.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Adds a hidden cache with a footpath to the place it belongs to.
	WADE_LW_Place AddCache(int parent, float x, float z)
	{
		WADE_LW_Place home = m_aPlaces[parent];
		WADE_LW_Place cache = AddPlace("Cache at " + home.m_sName, WADE_LW_EPlace.CACHE, x, z, 3, WADE_LW_ESide.INSURGENT);
		cache.m_iParent = parent;
		cache.m_fStock = 40;

		WADE_LW_Leg leg = new WADE_LW_Leg();
		leg.m_iFrom = parent;
		leg.m_iTo = cache.m_iId;
		leg.m_bOffRoad = true;
		leg.AddPoint(home.m_fX, home.m_fZ);
		leg.AddPoint(x, z);
		m_aLegs.Insert(leg);
		m_aTimes.Clear();
		return cache;
	}

	//------------------------------------------------------------------------------------------------
	//! Starts a new campaign on a freshly built map.
	void Begin(int seed)
	{
		m_Random.SetState(seed);
		m_Random.Next();
		m_Random.Next();

		foreach (WADE_LW_Place place : m_aPlaces)
		{
			place.m_fStock = 0;
			if (place.m_iHolder != WADE_LW_ESide.NONE)
				place.m_fStock = 30;

			if (place.m_iKind == WADE_LW_EPlace.BASE)
				place.m_fStock = WADE_LW_Settings.STOCK_MAX;
		}

		// no two campaigns start alike: one place on each side begins without a master
		LosePlace(WADE_LW_ESide.ARMY);
		LosePlace(WADE_LW_ESide.INSURGENT);

		for (int i = 0; i < WADE_LW_Settings.CACHES; i++)
		{
			HideCache();
		}

		AddGroups(WADE_LW_ESide.ARMY, WADE_LW_Settings.ARMY_GROUPS, WADE_LW_Settings.ARMY_MEN);
		AddGroups(WADE_LW_ESide.INSURGENT, WADE_LW_Settings.INSURGENT_GROUPS, WADE_LW_Settings.INSURGENT_MEN);
		m_aPool[WADE_LW_ESide.ARMY] = WADE_LW_Settings.ARMY_POOL;
		m_aPool[WADE_LW_ESide.INSURGENT] = WADE_LW_Settings.INSURGENT_POOL;
		m_aNextAttack[WADE_LW_ESide.ARMY] = m_Random.Range(1800, 5400);
		m_aNextAttack[WADE_LW_ESide.INSURGENT] = m_Random.Range(1800, 5400);
		m_iSession = 1;
	}

	//------------------------------------------------------------------------------------------------
	protected void LosePlace(int side)
	{
		array<int> own = {};
		foreach (WADE_LW_Place place : m_aPlaces)
		{
			if (place.m_iHolder == side && place.CanBeHeld() && place.m_iValue < 3)
				own.Insert(place.m_iId);
		}

		if (own.IsEmpty())
			return;

		WADE_LW_Place lost = m_aPlaces[own[m_Random.Index(own.Count())]];
		lost.m_iHolder = WADE_LW_ESide.NONE;
		m_aTimes.Clear();
		lost.m_fStock = 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts a cache somewhere in the country around a place the insurgents hold, well away from everything else.
	bool HideCache()
	{
		array<int> parents = {};
		foreach (WADE_LW_Place place : m_aPlaces)
		{
			if (place.m_iHolder == WADE_LW_ESide.INSURGENT && place.CanBeHeld() && !HasCache(place.m_iId))
				parents.Insert(place.m_iId);
		}

		for (int i = 0; i < 40 && !parents.IsEmpty(); i++)
		{
			int parent = parents[m_Random.Index(parents.Count())];
			float angle = m_Random.Range(0, 6.2832);
			float range = m_Random.Range(450, 850);
			float x = Math.Round(m_aPlaces[parent].m_fX + Math.Sin(angle) * range);
			float z = Math.Round(m_aPlaces[parent].m_fZ + Math.Cos(angle) * range);
			if (!IsHidden(x, z) || !IsGoodGround(m_aPlaces[parent], x, z))
				continue;

			AddCache(parent, x, z);
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasCache(int parent)
	{
		foreach (WADE_LW_Place place : m_aPlaces)
		{
			if (place.m_iParent == parent && place.m_bStanding)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a cache could stand here and be reached on foot. Only the game knows the ground, see WADE_LW_GameWar.
	protected bool IsGoodGround(WADE_LW_Place parent, float x, float z)
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! True for a spot inside the map, at least 400 m from every place and 200 m from every road.
	protected bool IsHidden(float x, float z)
	{
		if (Math.Min(x, z) < 200 || Math.Max(x, z) > m_fMapSize - 200)
			return false;

		foreach (WADE_LW_Place place : m_aPlaces)
		{
			if (Distance(x, z, place.m_fX, place.m_fZ) < 400)
				return false;
		}

		foreach (WADE_LW_Leg leg : m_aLegs)
		{
			if (leg.m_bOffRoad)
				continue;

			for (float along = 0; along < leg.m_fLength; along += 100)
			{
				if (Distance(x, z, leg.GetX(along), leg.GetZ(along)) < 200)
					return false;
			}
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddGroups(int side, int count, int men)
	{
		array<int> homes = {};
		foreach (WADE_LW_Place place : m_aPlaces)
		{
			if (place.IsHomeOf(side))
				homes.Insert(place.m_iId);
		}

		for (int i = 0; i < count; i++)
		{
			WADE_LW_Group group = new WADE_LW_Group();
			group.m_iId = m_aGroups.Count();
			group.m_iSide = side;
			group.m_iMaxMen = men;
			group.m_iMen = men - m_Random.Index(3);
			group.m_fMorale = m_Random.Range(65, 95);
			group.m_fAmmo = m_Random.Range(70, 100);
			group.m_iPlace = homes[i % homes.Count()];
			UpdatePosition(group);
			m_aGroups.Insert(group);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Works out where on the map a group stands.
	void UpdatePosition(WADE_LW_Group group)
	{
		if (group.m_iLeg < 0)
		{
			group.m_fX = m_aPlaces[group.m_iPlace].m_fX;
			group.m_fZ = m_aPlaces[group.m_iPlace].m_fZ;
			return;
		}

		group.m_fX = m_aLegs[group.m_iLeg].GetX(group.m_fAlong);
		group.m_fZ = m_aLegs[group.m_iLeg].GetZ(group.m_fAlong);
	}

	//------------------------------------------------------------------------------------------------
	//! Running
	//------------------------------------------------------------------------------------------------
	//! The war goes on while the server is off, but no longer than ABSENCE_MAX.
	void BeginAbsence(float seconds)
	{
		m_fAbsenceLeft = Math.Clamp(seconds, 0, WADE_LW_Settings.ABSENCE_MAX);
	}

	//------------------------------------------------------------------------------------------------
	//! Works out some more of the time the server was off. Returns true once that is done.
	bool RunAbsence(int steps)
	{
		for (int i = 0; i < steps && m_fAbsenceLeft > 0; i++)
		{
			Step(WADE_LW_Settings.ABSENCE_STEP);
			m_fAbsenceLeft -= WADE_LW_Settings.ABSENCE_STEP;
		}

		if (m_fAbsenceLeft > 0)
			return false;

		m_iSession += 1;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void Step(float seconds)
	{
		if (m_iWinner != WADE_LW_ESide.NONE)
			return;

		m_fTime += seconds;
		FindContacts(seconds);
		Fight(seconds);
		foreach (WADE_LW_Group group : m_aGroups)
		{
			if (group.m_bAwake)
			{
				StepAwake(group, seconds);
				continue;
			}

			if (!group.IsAlive())
			{
				Reform(group, seconds);
				continue;
			}

			group.m_fSlip = Math.Max(group.m_fSlip - seconds, 0);
			Move(group, seconds);
			Recover(group, seconds);
			CountDown(group, seconds);
		}

		RunPlaces(seconds);
		RunCaches(seconds);
		for (int side = 0; side < 2; side++)
		{
			if (m_fTime < m_aNextOrders[side])
				continue;

			float pause = m_Random.Range(0.7, 1.3);
			m_aNextOrders[side] = m_fTime + WADE_LW_Settings.ORDERS * pause;
			m_Commander.Think(this, side);
		}

		CheckEnd();
	}

	//------------------------------------------------------------------------------------------------
	//! Movement
	//------------------------------------------------------------------------------------------------
	//! Seconds on foot from every place to the goal. Groups walk around towns their enemy holds if they can.
	//! The answers are kept until a place changes hands or a cache adds a path, because groups ask all the time.
	array<float> GetTimesTo(int goal, int side)
	{
		int slot = goal * 2 + side;
		while (m_aTimes.Count() <= slot)
		{
			m_aTimes.Insert(null);
		}

		if (!m_aTimes[slot])
			m_aTimes[slot] = FindTimesTo(goal, side);

		return m_aTimes[slot];
	}

	//------------------------------------------------------------------------------------------------
	protected array<float> FindTimesTo(int goal, int side)
	{
		int count = m_aPlaces.Count();
		array<float> times = {};
		array<bool> done = {};
		for (int i = 0; i < count; i++)
		{
			times.Insert(999999);
			done.Insert(false);
		}

		int enemy = GetEnemy(side);
		times[goal] = 0;
		for (int round = 0; round < count; round++)
		{
			int best = -1;
			for (int k = 0; k < count; k++)
			{
				if (!done[k] && times[k] < 999999 && (best < 0 || times[k] < times[best]))
					best = k;
			}

			if (best < 0)
				break;

			done[best] = true;
			float detour = 0;
			if (best != goal && m_aPlaces[best].CanBeHeld() && m_aPlaces[best].m_iHolder == enemy)
				detour = 3000;

			foreach (WADE_LW_Leg leg : m_aLegs)
			{
				if (leg.m_iFrom != best && leg.m_iTo != best)
					continue;

				int other = leg.GetOtherEnd(best);
				float walk = leg.GetTime();
				float time = times[best] + detour + walk;
				if (time < times[other])
					times[other] = time;
			}
		}

		return times;
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds a group needs to a place, given the times from GetTimesTo.
	float GetTravelTime(WADE_LW_Group group, array<float> times)
	{
		if (group.m_iLeg < 0)
			return times[group.m_iPlace];

		WADE_LW_Leg leg = m_aLegs[group.m_iLeg];
		float speed = leg.GetSpeed();
		float back = times[leg.m_iFrom] + group.m_fAlong / speed;
		float ahead = times[leg.m_iTo] + (leg.m_fLength - group.m_fAlong) / speed;
		return Math.Min(back, ahead);
	}

	//------------------------------------------------------------------------------------------------
	void SendTo(WADE_LW_Group group, int goal)
	{
		group.Stop();
		group.m_iGoal = goal;
		group.m_fStill = 0;
		TurnToward(group, goal);
	}

	//------------------------------------------------------------------------------------------------
	//! Sends a group to a point along a leg.
	void SendToLeg(WADE_LW_Group group, int leg, float along)
	{
		group.Stop();
		group.m_iStopLeg = leg;
		group.m_fStopAlong = along;
		group.m_fStill = 0;
		TurnToward(group, GetNearEnd(group, leg));
	}

	//------------------------------------------------------------------------------------------------
	protected int GetNearEnd(WADE_LW_Group group, int leg)
	{
		WADE_LW_Leg stop = m_aLegs[leg];
		float toFirst = GetTravelTime(group, GetTimesTo(stop.m_iFrom, group.m_iSide));
		float toSecond = GetTravelTime(group, GetTimesTo(stop.m_iTo, group.m_iSide));
		if (toFirst <= toSecond)
			return stop.m_iFrom;

		return stop.m_iTo;
	}

	//------------------------------------------------------------------------------------------------
	//! A group that gets new orders halfway along a leg walks on or turns around, whichever is quicker.
	protected void TurnToward(WADE_LW_Group group, int goal)
	{
		if (group.m_iLeg < 0)
			return;

		array<float> times = GetTimesTo(goal, group.m_iSide);
		WADE_LW_Leg leg = m_aLegs[group.m_iLeg];
		float speed = leg.GetSpeed();
		float back = times[leg.m_iFrom] + group.m_fAlong / speed;
		float ahead = times[leg.m_iTo] + (leg.m_fLength - group.m_fAlong) / speed;
		group.m_bBackward = back < ahead;
	}

	//------------------------------------------------------------------------------------------------
	protected void Move(WADE_LW_Group group, float seconds)
	{
		if (!group.IsMoving())
		{
			group.m_fStill += seconds;
			return;
		}

		if (group.m_iContacts > 0)
			return;

		float left = seconds;
		for (int i = 0; i < 6 && left > 0 && group.IsMoving(); i++)
		{
			if (group.m_iLeg < 0)
				LeavePlace(group);
			else
				left = WalkLeg(group, left);
		}

		UpdatePosition(group);
	}

	//------------------------------------------------------------------------------------------------
	protected void LeavePlace(WADE_LW_Group group)
	{
		if (group.m_iStopLeg >= 0)
		{
			WADE_LW_Leg stop = m_aLegs[group.m_iStopLeg];
			if (group.m_iPlace == stop.m_iFrom || group.m_iPlace == stop.m_iTo)
			{
				Enter(group, group.m_iStopLeg);
				return;
			}
		}

		int goal = group.m_iGoal;
		if (goal < 0)
			goal = GetNearEnd(group, group.m_iStopLeg);

		if (group.m_iPlace == goal)
		{
			Arrive(group);
			return;
		}

		array<float> times = GetTimesTo(goal, group.m_iSide);
		int enemy = GetEnemy(group.m_iSide);
		int best = -1;
		float bestTime = 999999;
		int count = m_aLegs.Count();
		for (int i = 0; i < count; i++)
		{
			WADE_LW_Leg leg = m_aLegs[i];
			if (leg.m_iFrom != group.m_iPlace && leg.m_iTo != group.m_iPlace)
				continue;

			int other = leg.GetOtherEnd(group.m_iPlace);
			float time = leg.GetTime();
			time += times[other];
			if (other != goal && m_aPlaces[other].CanBeHeld() && m_aPlaces[other].m_iHolder == enemy)
				time += 3000;

			if (time < bestTime)
			{
				best = i;
				bestTime = time;
			}
		}

		if (best < 0)
		{
			group.Stop();
			return;
		}

		Enter(group, best);
	}

	//------------------------------------------------------------------------------------------------
	protected void Enter(WADE_LW_Group group, int index)
	{
		WADE_LW_Leg leg = m_aLegs[index];
		group.m_iLeg = index;
		group.m_bBackward = leg.m_iTo == group.m_iPlace;
		group.m_fAlong = 0;
		if (group.m_bBackward)
			group.m_fAlong = leg.m_fLength;
	}

	//------------------------------------------------------------------------------------------------
	//! How far along its leg a group wants to go.
	float GetLegTarget(WADE_LW_Group group)
	{
		if (group.m_iLeg == group.m_iStopLeg)
			return group.m_fStopAlong;

		if (group.m_bBackward)
			return 0;

		return m_aLegs[group.m_iLeg].m_fLength;
	}

	//------------------------------------------------------------------------------------------------
	//! Returns the seconds left over at the end of the leg.
	protected float WalkLeg(WADE_LW_Group group, float seconds)
	{
		WADE_LW_Leg leg = m_aLegs[group.m_iLeg];
		bool stops = group.m_iLeg == group.m_iStopLeg;
		float target = GetLegTarget(group);
		float step = leg.GetSpeed() * seconds;
		float gap = target - group.m_fAlong;
		if (gap > step)
		{
			group.m_fAlong += step;
			return 0;
		}

		if (gap < -step)
		{
			group.m_fAlong -= step;
			return 0;
		}

		group.m_fAlong = target;
		if (stops)
		{
			Arrive(group);
			return 0;
		}

		group.m_iPlace = leg.m_iTo;
		if (group.m_bBackward)
			group.m_iPlace = leg.m_iFrom;

		group.m_iLeg = -1;
		if (group.m_iPlace == group.m_iGoal)
			Arrive(group);

		return seconds - Math.AbsFloat(gap) / leg.GetSpeed();
	}

	//------------------------------------------------------------------------------------------------
	protected void Arrive(WADE_LW_Group group)
	{
		group.Stop();
		group.m_fStill = 0;
		if (group.m_iJob == WADE_LW_EJob.RETREAT)
		{
			group.m_iJob = WADE_LW_EJob.REST;
			group.m_fWait = 7200;
		}

		if (group.m_iJob != WADE_LW_EJob.RESUPPLY)
			return;

		WADE_LW_Place place = m_aPlaces[group.m_iPlace];
		if (group.m_fCargo <= 0 && place.IsHomeOf(group.m_iSide) && place.m_iId != group.m_iDeliverTo)
		{
			group.m_fCargo = Math.Min(place.m_fStock, WADE_LW_Settings.CARGO);
			place.m_fStock -= group.m_fCargo;
			if (group.m_fCargo > 0)
			{
				SendTo(group, group.m_iDeliverTo);
				return;
			}
		}

		if (place.IsHomeOf(group.m_iSide))
			place.m_fStock = Math.Min(place.m_fStock + group.m_fCargo, WADE_LW_Settings.STOCK_MAX);

		group.m_fCargo = 0;
		group.m_iDeliverTo = -1;
		group.m_iJob = WADE_LW_EJob.NONE;
	}

	//------------------------------------------------------------------------------------------------
	protected void CountDown(WADE_LW_Group group, float seconds)
	{
		if (group.IsMoving() || group.m_iContacts > 0 || group.m_iJob == WADE_LW_EJob.ATTACK)
			return;

		group.m_fWait -= seconds;
		bool rested = group.m_iJob == WADE_LW_EJob.REST && group.m_iMen * 10 >= group.m_iMaxMen * 8 && group.m_fMorale > 70 && group.m_fAmmo > 80;
		if (group.m_fWait <= 0 || rested)
		{
			group.m_fWait = 0;
			group.m_iJob = WADE_LW_EJob.NONE;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Contact and fighting
	//------------------------------------------------------------------------------------------------
	protected WADE_LW_Contact GetContact(int first, int second)
	{
		foreach (WADE_LW_Contact contact : m_aContacts)
		{
			if (contact.m_iFirst == first && contact.m_iSecond == second)
				return contact;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Notes at the nearest place that a group was seen.
	void Report(WADE_LW_Group seen)
	{
		int side = GetEnemy(seen.m_iSide);
		WADE_LW_Place nearest;
		float best = WADE_LW_Settings.REPORT_RANGE;
		foreach (WADE_LW_Place place : m_aPlaces)
		{
			float distance = Distance(place.m_fX, place.m_fZ, seen.m_fX, seen.m_fZ);
			if (distance > best || place.m_iKind == WADE_LW_EPlace.CACHE)
				continue;

			best = distance;
			nearest = place;
		}

		if (!nearest)
			return;

		// reports made within a minute add up, later ones replace what was known
		if (m_fTime - nearest.m_aSeenAt[side] > 60)
			nearest.m_aSeenMen[side] = 0;

		int men = CountMenNear(seen.m_iSide, seen.m_fX, seen.m_fZ, WADE_LW_Settings.SIGHT);
		nearest.m_aSeenMen[side] = Math.Max(nearest.m_aSeenMen[side], men);
		int now = m_fTime;
		nearest.m_aSeenAt[side] = now;
	}

	//------------------------------------------------------------------------------------------------
	int CountMenNear(int side, float x, float z, float range)
	{
		int men = 0;
		foreach (WADE_LW_Group group : m_aGroups)
		{
			if (group.m_iSide == side && group.IsAlive() && Distance(group.m_fX, group.m_fZ, x, z) <= range)
				men += group.m_iMen;
		}

		return men;
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanFight(WADE_LW_Group group)
	{
		return group.IsAlive() && !group.m_bAwake && group.m_fSlip <= 0;
	}

	//------------------------------------------------------------------------------------------------
	protected void FindContacts(float seconds)
	{
		for (int i = m_aContacts.Count() - 1; i >= 0; i--)
		{
			WADE_LW_Group first = m_aGroups[m_aContacts[i].m_iFirst];
			WADE_LW_Group second = m_aGroups[m_aContacts[i].m_iSecond];
			if (!CanFight(first) || !CanFight(second) || Distance(first.m_fX, first.m_fZ, second.m_fX, second.m_fZ) > WADE_LW_Settings.KEEP_CONTACT)
				m_aContacts.Remove(i);
		}

		foreach (WADE_LW_Group army : m_aGroups)
		{
			if (army.m_iSide != WADE_LW_ESide.ARMY || !CanFight(army))
				continue;

			foreach (WADE_LW_Group cell : m_aGroups)
			{
				if (cell.m_iSide != WADE_LW_ESide.INSURGENT || !CanFight(cell))
					continue;

				if (Math.AbsFloat(army.m_fX - cell.m_fX) > WADE_LW_Settings.SIGHT || Math.AbsFloat(army.m_fZ - cell.m_fZ) > WADE_LW_Settings.SIGHT)
					continue;

				if (Distance(army.m_fX, army.m_fZ, cell.m_fX, cell.m_fZ) > WADE_LW_Settings.SIGHT)
					continue;

				if (!GetContact(army.m_iId, cell.m_iId))
					Meet(army, cell, seconds);
			}
		}

		foreach (WADE_LW_Group group : m_aGroups)
		{
			group.m_iContacts = 0;
		}

		foreach (WADE_LW_Contact contact : m_aContacts)
		{
			m_aGroups[contact.m_iFirst].m_iContacts = m_aGroups[contact.m_iFirst].m_iContacts + 1;
			m_aGroups[contact.m_iSecond].m_iContacts = m_aGroups[contact.m_iSecond].m_iContacts + 1;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Two hostile groups are in sight of each other. Sooner or later one notices the other.
	protected void Meet(WADE_LW_Group army, WADE_LW_Group cell, float seconds)
	{
		float notice = seconds / WADE_LW_Settings.NOTICE;
		WADE_LW_Group ambusher;
		WADE_LW_Group victim;
		if (IsLyingInWait(cell) && army.IsMoving())
		{
			ambusher = cell;
			victim = army;
		}
		else if (IsLyingInWait(army) && cell.IsMoving())
		{
			ambusher = army;
			victim = cell;
		}

		if (ambusher)
		{
			// a cell lets a force pass that is too strong for it
			if (CountMenNear(victim.m_iSide, victim.m_fX, victim.m_fZ, 200) > ambusher.m_iMen * 2.5)
				return;

			notice *= 2;
		}
		else if (cell.IsMoving() && cell.m_iJob != WADE_LW_EJob.ATTACK && cell.m_iMen < army.m_iMen)
		{
			notice *= 0.4;
		}

		if (!m_Random.Chance(notice))
			return;

		if (army.m_iContacts == 0 && cell.m_iContacts == 0)
			m_iFights += 1;

		WADE_LW_Contact contact = new WADE_LW_Contact();
		contact.m_iFirst = army.m_iId;
		contact.m_iSecond = cell.m_iId;
		m_aContacts.Insert(contact);
		army.m_iContacts = army.m_iContacts + 1;
		cell.m_iContacts = cell.m_iContacts + 1;
		Report(army);
		Report(cell);
		if (ambusher)
			Shoot(ambusher, victim, WADE_LW_Settings.AMBUSH_VOLLEY, 1);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLyingInWait(WADE_LW_Group group)
	{
		return group.m_iJob == WADE_LW_EJob.AMBUSH && !group.IsMoving();
	}

	//------------------------------------------------------------------------------------------------
	protected float GetCover(WADE_LW_Group group)
	{
		if (IsLyingInWait(group))
			return WADE_LW_Settings.COVER_AMBUSH;

		if (group.IsMoving())
			return 1;

		if (group.m_iLeg < 0 && group.m_fStill >= WADE_LW_Settings.DIG_IN && m_aPlaces[group.m_iPlace].m_iHolder == group.m_iSide)
			return WADE_LW_Settings.COVER_DUG_IN;

		return WADE_LW_Settings.COVER_HALTED;
	}

	//------------------------------------------------------------------------------------------------
	//! One group fires on another for some minutes. Its fire is split between everyone it is fighting.
	protected void Shoot(WADE_LW_Group shooter, WADE_LW_Group target, float minutes, float cover)
	{
		if (!shooter.IsAlive() || !target.IsAlive())
			return;

		float skill = WADE_LW_Settings.INSURGENT_SKILL;
		if (shooter.m_iSide == WADE_LW_ESide.ARMY)
			skill = WADE_LW_Settings.ARMY_SKILL;

		if (shooter.m_fAmmo < 5)
			skill *= 0.15;

		float share = minutes / Math.Max(shooter.m_iContacts, 1);
		int hits = m_Random.Events(shooter.m_iMen * WADE_LW_Settings.FIRE * skill * share / cover);
		shooter.m_fAmmo = Math.Max(shooter.m_fAmmo - WADE_LW_Settings.AMMO_PER_MINUTE * share, 0);
		if (hits > 0)
			Lose(target, hits);
	}

	//------------------------------------------------------------------------------------------------
	//! Takes men from a group. Also used for losses near players.
	void Lose(WADE_LW_Group group, int men)
	{
		men = Math.Min(men, group.m_iMen);
		group.m_iMen -= men;
		m_aLost[group.m_iSide] = m_aLost[group.m_iSide] + men;
		group.m_fMorale = Math.Max(group.m_fMorale - WADE_LW_Settings.MORALE_PER_LOSS * men / group.m_iMaxMen, 0);
		if (!group.IsAlive())
			WipeOut(group);
	}

	//------------------------------------------------------------------------------------------------
	protected void WipeOut(WADE_LW_Group group)
	{
		group.Stop();
		group.m_iJob = WADE_LW_EJob.NONE;
		group.m_fCargo = 0;
		group.m_iDeliverTo = -1;
		group.m_fWait = 0;
		group.m_fReform = WADE_LW_Settings.REFORM * m_Random.Range(0.7, 1.4);
	}

	//------------------------------------------------------------------------------------------------
	protected void Fight(float seconds)
	{
		float minutes = seconds / 60;
		foreach (WADE_LW_Contact contact : m_aContacts)
		{
			WADE_LW_Group first = m_aGroups[contact.m_iFirst];
			WADE_LW_Group second = m_aGroups[contact.m_iSecond];
			contact.m_fAge += seconds;
			float firstCover = GetCover(first);
			float secondCover = GetCover(second);
			Shoot(first, second, minutes, secondCover);
			Shoot(second, first, minutes, firstCover);
		}

		foreach (WADE_LW_Group group : m_aGroups)
		{
			if (group.m_iContacts > 0 && group.IsAlive() && WantsOut(group))
				BreakOff(group);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool WantsOut(WADE_LW_Group group)
	{
		return group.m_fMorale < WADE_LW_Settings.MORALE_BREAK || group.m_iMen * 3 < group.m_iMaxMen || group.m_fAmmo < 3;
	}

	//------------------------------------------------------------------------------------------------
	//! A beaten group slips away to the nearest place that is still its own.
	void BreakOff(WADE_LW_Group group)
	{
		foreach (WADE_LW_Contact contact : m_aContacts)
		{
			int other = -1;
			if (contact.m_iFirst == group.m_iId)
				other = contact.m_iSecond;
			else if (contact.m_iSecond == group.m_iId)
				other = contact.m_iFirst;

			if (other >= 0)
				m_aGroups[other].m_fMorale = Math.Min(m_aGroups[other].m_fMorale + 8, 100);
		}

		DropContacts(group);
		group.m_fCargo = 0;
		group.m_iDeliverTo = -1;
		group.m_fSlip = WADE_LW_Settings.SLIP;
		group.m_iJob = WADE_LW_EJob.RETREAT;
		int home = FindHome(group, false);
		if (home >= 0)
		{
			SendTo(group, home);
			return;
		}

		group.Stop();
		group.m_iJob = WADE_LW_EJob.REST;
		group.m_fWait = 3600;
	}

	//------------------------------------------------------------------------------------------------
	protected void DropContacts(WADE_LW_Group group)
	{
		for (int i = m_aContacts.Count() - 1; i >= 0; i--)
		{
			if (m_aContacts[i].m_iFirst == group.m_iId || m_aContacts[i].m_iSecond == group.m_iId)
				m_aContacts.Remove(i);
		}

		group.m_iContacts = 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Groups that real soldiers stand in for
	//------------------------------------------------------------------------------------------------
	//! From now on real soldiers walk and fight for this group. It keeps its orders, and gets new ones like any other.
	void Wake(WADE_LW_Group group)
	{
		DropContacts(group);
		group.m_bAwake = true;
		group.m_bBusy = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Hands a group back to the map, at the nearest point of its road or at its place.
	void PutToSleep(WADE_LW_Group group)
	{
		group.m_bAwake = false;
		group.m_bBusy = false;
		UpdatePosition(group);
	}

	//------------------------------------------------------------------------------------------------
	//! Tells the war where the real soldiers of a group are, and whether they are fighting.
	void Track(WADE_LW_Group group, float x, float z, bool busy)
	{
		group.m_fX = x;
		group.m_fZ = z;
		group.m_bBusy = busy;
		if (!group.IsAlive())
			return;

		if (busy)
			ReportAround(group);

		if (!group.IsMoving())
			return;

		if (group.m_iLeg < 0)
			LeavePlace(group);

		if (group.m_iLeg < 0)
			return;

		WADE_LW_Leg leg = m_aLegs[group.m_iLeg];
		group.m_fAlong = leg.GetNearest(x, z, group.m_fAlong, WADE_LW_Settings.TRACK_REACH);
		float target = GetLegTarget(group);
		if (busy || Math.AbsFloat(target - group.m_fAlong) > WADE_LW_Settings.ARRIVED)
			return;

		if (Distance(x, z, leg.GetX(target), leg.GetZ(target)) > WADE_LW_Settings.ARRIVED)
			return;

		// close enough: the last few steps count as walked
		group.m_fAlong = target;
		WalkLeg(group, 0.1);
	}

	//------------------------------------------------------------------------------------------------
	//! Takes real soldiers who fell from their group. A beaten group turns back.
	void LoseReal(WADE_LW_Group group, int men)
	{
		Lose(group, men);
		CheckNerve(group);
	}

	//------------------------------------------------------------------------------------------------
	//! Takes ammunition that real soldiers fired from their group, in percent of a full load.
	void UseAmmo(WADE_LW_Group group, float ammo)
	{
		group.m_fAmmo = Math.Max(group.m_fAmmo - ammo, 0);
		CheckNerve(group);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckNerve(WADE_LW_Group group)
	{
		if (group.IsAlive() && group.m_iJob != WADE_LW_EJob.RETREAT && WantsOut(group))
			BreakOff(group);
	}

	//------------------------------------------------------------------------------------------------
	protected void StepAwake(WADE_LW_Group group, float seconds)
	{
		group.m_fSlip = Math.Max(group.m_fSlip - seconds, 0);
		if (!group.IsAlive() || group.m_bBusy)
			return;

		if (!group.IsMoving())
			group.m_fStill += seconds;

		Recover(group, seconds);
		CountDown(group, seconds);
	}

	//------------------------------------------------------------------------------------------------
	//! A group in a real fight reports the enemies around it that are real as well.
	protected void ReportAround(WADE_LW_Group group)
	{
		foreach (WADE_LW_Group other : m_aGroups)
		{
			if (other.m_iSide != group.m_iSide && other.m_bAwake && other.IsAlive() && Distance(group.m_fX, group.m_fZ, other.m_fX, other.m_fZ) <= WADE_LW_Settings.SIGHT)
				Report(other);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The nearest own place without a known enemy, or -1. With stock, it must also have supplies.
	int FindHome(WADE_LW_Group group, bool stock)
	{
		int best = -1;
		float bestTime = 999999;
		foreach (WADE_LW_Place place : m_aPlaces)
		{
			if (!place.IsHomeOf(group.m_iSide) || (stock && place.m_fStock < 10))
				continue;

			if (CountMenNear(GetEnemy(group.m_iSide), place.m_fX, place.m_fZ, WADE_LW_Settings.KEEP_CONTACT) > 0)
				continue;

			float time = GetTravelTime(group, GetTimesTo(place.m_iId, group.m_iSide));
			if (time < bestTime)
			{
				best = place.m_iId;
				bestTime = time;
			}
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Men and supplies
	//------------------------------------------------------------------------------------------------
	protected void Recover(WADE_LW_Group group, float seconds)
	{
		if (group.m_iContacts > 0)
			return;

		float hours = seconds / 3600;
		WADE_LW_Place place = m_aPlaces[group.m_iPlace];
		if (group.IsMoving() || group.m_iLeg >= 0 || !place.IsHomeOf(group.m_iSide))
		{
			group.m_fMorale = Math.Min(group.m_fMorale + 6 * hours, 100);
			return;
		}

		group.m_fMorale = Math.Min(group.m_fMorale + 40 * hours, 100);
		float ammo = Math.Min(100 - group.m_fAmmo, 120 * hours);
		ammo = Math.Min(ammo, place.m_fStock / WADE_LW_Settings.AMMO_COST);
		group.m_fAmmo += ammo;
		place.m_fStock -= ammo * WADE_LW_Settings.AMMO_COST;
		if (group.m_iMen >= group.m_iMaxMen || m_aPool[group.m_iSide] < 1 || place.m_fStock < WADE_LW_Settings.MAN_COST)
			return;

		if (!m_Random.Chance(hours * 6))
			return;

		group.m_iMen += 1;
		m_aPool[group.m_iSide] = m_aPool[group.m_iSide] - 1;
		place.m_fStock -= WADE_LW_Settings.MAN_COST;
	}

	//------------------------------------------------------------------------------------------------
	//! A wiped out group comes back after a while, at the base or at a cache, if there are men left to fill it.
	protected void Reform(WADE_LW_Group group, float seconds)
	{
		group.m_fReform = Math.Max(group.m_fReform - seconds, 0);
		int men = group.m_iMaxMen * 2 / 3;
		if (group.m_fReform > 0 || m_aPool[group.m_iSide] < men)
			return;

		array<int> homes = {};
		foreach (WADE_LW_Place place : m_aPlaces)
		{
			bool source = place.m_iKind == WADE_LW_EPlace.BASE || place.m_iKind == WADE_LW_EPlace.CACHE;
			if (source && place.IsHomeOf(group.m_iSide))
				homes.Insert(place.m_iId);
		}

		if (homes.IsEmpty())
			return;

		m_aPool[group.m_iSide] = m_aPool[group.m_iSide] - men;
		group.m_iMen = men;
		group.m_fMorale = 65;
		group.m_fAmmo = 80;
		group.m_fStill = 0;
		group.m_fSlip = 0;
		group.m_iLeg = -1;
		group.m_iPlace = homes[m_Random.Index(homes.Count())];
		UpdatePosition(group);
	}

	//------------------------------------------------------------------------------------------------
	protected void RunPlaces(float seconds)
	{
		float hours = seconds / 3600;
		m_aPool[WADE_LW_ESide.ARMY] = m_aPool[WADE_LW_ESide.ARMY] + WADE_LW_Settings.ARMY_RECRUITS * hours;
		m_aPool[WADE_LW_ESide.INSURGENT] = m_aPool[WADE_LW_ESide.INSURGENT] + WADE_LW_Settings.INSURGENT_RECRUITS * hours;
		foreach (WADE_LW_Place place : m_aPlaces)
		{
			if (place.m_iHolder == WADE_LW_ESide.NONE || !place.m_bStanding || place.m_iKind == WADE_LW_EPlace.JUNCTION)
			{
				if (place.CanBeHeld())
					RunCapture(place, seconds);

				continue;
			}

			float stock = WADE_LW_Settings.TOWN_STOCK * place.m_iValue;
			float recruits = WADE_LW_Settings.ARMY_RECRUITS_TOWN * place.m_iValue;
			if (place.m_iHolder == WADE_LW_ESide.INSURGENT)
				recruits = WADE_LW_Settings.INSURGENT_RECRUITS_TOWN * place.m_iValue;

			if (place.m_iKind == WADE_LW_EPlace.BASE)
			{
				stock = WADE_LW_Settings.BASE_STOCK;
				recruits = 0;
			}

			if (place.m_iKind == WADE_LW_EPlace.CACHE)
			{
				stock = WADE_LW_Settings.CACHE_STOCK;
				recruits = WADE_LW_Settings.INSURGENT_RECRUITS_CACHE;
			}

			place.m_fStock = Math.Min(place.m_fStock + stock * hours, WADE_LW_Settings.STOCK_MAX);
			m_aPool[place.m_iHolder] = m_aPool[place.m_iHolder] + recruits * hours;
			if (place.CanBeHeld())
				RunCapture(place, seconds);
		}

		m_aPool[0] = Math.Min(m_aPool[0], WADE_LW_Settings.POOL_MAX);
		m_aPool[1] = Math.Min(m_aPool[1], WADE_LW_Settings.POOL_MAX);
	}

	//------------------------------------------------------------------------------------------------
	//! A place changes hands once one side has stood in it alone for a while.
	protected void RunCapture(WADE_LW_Place place, float seconds)
	{
		int side = WADE_LW_ESide.NONE;
		if (IsStaying(WADE_LW_ESide.ARMY, place.m_iId) && place.m_iHolder != WADE_LW_ESide.ARMY)
			side = WADE_LW_ESide.ARMY;
		else if (IsStaying(WADE_LW_ESide.INSURGENT, place.m_iId) && place.m_iHolder != WADE_LW_ESide.INSURGENT)
			side = WADE_LW_ESide.INSURGENT;

		if (side == WADE_LW_ESide.NONE || CountMenNear(side, place.m_fX, place.m_fZ, WADE_LW_Settings.SIGHT) < 3 || CountMenNear(GetEnemy(side), place.m_fX, place.m_fZ, WADE_LW_Settings.SIGHT) > 0)
		{
			place.m_fCapture = Math.Max(place.m_fCapture - seconds, 0);
			return;
		}

		if (place.m_iCapturer != side)
		{
			place.m_iCapturer = side;
			place.m_fCapture = 0;
		}

		place.m_fCapture += seconds;
		if (place.m_fCapture < WADE_LW_Settings.CAPTURE)
			return;

		place.m_iHolder = side;
		m_aTimes.Clear();
		place.m_fCapture = 0;
		place.m_fStock *= 0.5;
		m_aTaken[side] = m_aTaken[side] + 1;
		if (side == WADE_LW_ESide.ARMY)
			Log("Takistan Army took " + place.m_sName);
		else
			Log("Insurgents took " + place.m_sName);
	}

	//------------------------------------------------------------------------------------------------
	//! Only a group that halts in a place can take it. Passing through isn't enough.
	protected bool IsStaying(int side, int place)
	{
		foreach (WADE_LW_Group group : m_aGroups)
		{
			if (group.m_iSide == side && group.IsAlive() && group.IsAt(place) && !group.IsMoving())
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void RunCaches(float seconds)
	{
		int standing = 0;
		foreach (WADE_LW_Place cache : m_aPlaces)
		{
			if (cache.m_iKind != WADE_LW_EPlace.CACHE || !cache.m_bStanding)
				continue;

			standing += 1;
			foreach (WADE_LW_Group group : m_aGroups)
			{
				if (group.m_iSide != WADE_LW_ESide.ARMY || !group.IsAlive() || Distance(group.m_fX, group.m_fZ, cache.m_fX, cache.m_fZ) > WADE_LW_Settings.CACHE_FIND_RANGE)
					continue;

				if (m_Random.Chance(WADE_LW_Settings.CACHE_FOUND * seconds / 3600))
				{
					DestroyCache(cache.m_iId);
					break;
				}
			}
		}

		// the insurgents dig a new cache after some hours, as long as they still have one to fill it from
		if (standing == 0 || standing >= WADE_LW_Settings.CACHES)
		{
			m_fCacheTimer = 0;
			return;
		}

		m_fCacheTimer += seconds;
		if (m_fCacheTimer < WADE_LW_Settings.CACHE_REBUILD)
			return;

		m_fCacheTimer = 0;
		if (HideCache())
			Log("Insurgents set up a new cache");
	}

	//------------------------------------------------------------------------------------------------
	void DestroyCache(int id)
	{
		WADE_LW_Place cache = m_aPlaces[id];
		if (!cache.m_bStanding)
			return;

		cache.m_bStanding = false;
		cache.m_fStock = 0;
		Log(cache.m_sName + " was destroyed");
	}

	//------------------------------------------------------------------------------------------------
	//! Score and end
	//------------------------------------------------------------------------------------------------
	int CountMen(int side)
	{
		int men = 0;
		foreach (WADE_LW_Group group : m_aGroups)
		{
			if (group.m_iSide == side)
				men += group.m_iMen;
		}

		return men;
	}

	//------------------------------------------------------------------------------------------------
	//! Worth of the towns, passes and oilfield a side holds.
	int GetGround(int side)
	{
		int ground = 0;
		foreach (WADE_LW_Place place : m_aPlaces)
		{
			if (place.CanBeHeld() && place.m_iHolder == side)
				ground += place.m_iValue;
		}

		return ground;
	}

	//------------------------------------------------------------------------------------------------
	int CountCaches()
	{
		int caches = 0;
		foreach (WADE_LW_Place place : m_aPlaces)
		{
			if (place.m_iKind == WADE_LW_EPlace.CACHE && place.m_bStanding)
				caches += 1;
		}

		return caches;
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckEnd()
	{
		if (CountCaches() == 0)
		{
			m_iWinner = WADE_LW_ESide.ARMY;
			Log("The insurgents have no strongholds left");
			return;
		}

		int soldiers = CountMen(WADE_LW_ESide.ARMY);
		if (m_aPool[WADE_LW_ESide.ARMY] < 6 && soldiers < 20)
		{
			m_iWinner = WADE_LW_ESide.INSURGENT;
			Log("The Takistan Army has collapsed");
		}
	}

	//------------------------------------------------------------------------------------------------
	string GetClock()
	{
		int minutes = m_fTime / 60 + 360;
		int day = minutes / 1440 + 1;
		int hour = minutes % 1440 / 60;
		int minute = minutes % 60;
		return string.Format("Day %1 %2:%3", day, hour.ToString(2), minute.ToString(2));
	}

	//------------------------------------------------------------------------------------------------
	protected void Log(string text)
	{
		m_aLog.Insert(GetClock() + " " + text);
		if (m_aLog.Count() > 12)
			m_aLog.RemoveOrdered(0);
	}
}
