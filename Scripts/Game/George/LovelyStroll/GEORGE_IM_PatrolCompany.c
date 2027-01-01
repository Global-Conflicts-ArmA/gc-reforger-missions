//! One squad of the company that patrols outside the objectives, on foot or in an armored vehicle.
class GEORGE_IM_CompanyPatrol
{
	protected static const float CONTACT_REACH = 350;
	protected static const float SEARCH_REACH = 400;
	protected static const float STUCK_SECONDS = 90;
	//! A squad that finds nobody goes back to its patrol after this time.
	protected static const float QUIET_SECONDS = 240;
	//! Meters per second while the squad is only a place.
	protected static const float WALK_SPEED = 1.3;
	protected static const float DRIVE_SPEED = 6;

	protected SCR_AIGroup m_Squad;
	protected ref GEORGE_IM_Armor m_Armor;
	protected ref GEORGE_IM_AttackVehicle m_Attack;
	protected vector m_vObjective;
	protected float m_fNearest;
	protected float m_fFarthest;
	protected float m_fAngle;
	protected float m_fDirection = 1;
	protected bool m_bMounted;
	protected bool m_bGettingOut;
	protected bool m_bEngaged;
	protected vector m_vTarget;
	protected float m_fEngageAt;
	protected float m_fLastContact;
	protected bool m_bUnderway;
	protected vector m_vGoal;
	protected float m_fSetOutAt;
	protected vector m_vLastPlace;
	protected float m_fLastMoved;
	protected int m_iStrength;
	//! Not in the world yet. The squad only moves as a place until it is brought in.
	protected bool m_bAsleep;
	protected bool m_bAppearing;
	protected vector m_vPlace;
	protected float m_fMovedAt;

	//------------------------------------------------------------------------------------------------
	//! Without a squad the patrol starts as a place only and waits for Appear.
	void GEORGE_IM_CompanyPatrol(SCR_AIGroup squad, GEORGE_IM_Armor armor, vector objective, float nearest, float farthest, vector asleepAt = "0 0 0", bool mounted = false)
	{
		m_vObjective = objective;
		m_fNearest = nearest;
		m_fFarthest = farthest;
		m_vPlace = asleepAt;
		m_fMovedAt = GEORGE_IM_Tools.Now();
		if (squad)
		{
			TakeSquad(squad, armor);
		}
		else
		{
			m_bAsleep = true;
			m_bMounted = mounted;
		}

		vector place = GetPlace();
		m_fAngle = Math.Atan2(place[2] - objective[2], place[0] - objective[0]);
		if (Math.RandomInt(0, 2) == 0)
			m_fDirection = -1;

		m_vLastPlace = place;
		m_fLastMoved = GEORGE_IM_Tools.Now();
		m_fSetOutAt = m_fLastMoved + Math.RandomFloat(5, 40);
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeSquad(notnull SCR_AIGroup squad, GEORGE_IM_Armor armor)
	{
		m_Squad = squad;
		m_Armor = armor;
		m_bMounted = armor != null;
		m_iStrength = GEORGE_IM_Tools.CountLiving(squad);

		// Shots in the distance do not draw the whole company in. Who helps is decided by the company.
		SCR_AIGroupUtilityComponent utility = squad.GetGroupUtilityComponent();
		if (utility)
			utility.SetMaxAutonomousDistance(150);
	}

	//------------------------------------------------------------------------------------------------
	//! The squad is being brought in. It waits at its place until Appear.
	void Prepare()
	{
		m_bAppearing = true;
	}

	//------------------------------------------------------------------------------------------------
	//! The squad is in the world now. Without one, it is lost.
	void Appear(SCR_AIGroup squad, GEORGE_IM_Armor armor)
	{
		m_bAppearing = false;
		m_bAsleep = false;
		if (!squad)
		{
			m_bMounted = false;
			return;
		}

		TakeSquad(squad, armor);
		float now = GEORGE_IM_Tools.Now();
		m_bUnderway = false;
		m_fSetOutAt = now + 5;
		m_fLastContact = Math.Max(now, m_fEngageAt);
		m_vLastPlace = GetPlace();
		m_fLastMoved = now;
	}

	//------------------------------------------------------------------------------------------------
	//! The squad was taken out of the world and is only a place again.
	void Vanish(vector place)
	{
		m_vPlace = place;
		m_Squad = null;
		m_Armor = null;
		m_bAsleep = true;
		m_bUnderway = false;
		m_fMovedAt = GEORGE_IM_Tools.Now();
		m_fSetOutAt = m_fMovedAt;
	}

	//------------------------------------------------------------------------------------------------
	bool IsOnPatrol(bool mounted)
	{
		return !m_bAsleep && !m_bEngaged && !m_bGettingOut && m_bMounted == mounted;
	}

	//------------------------------------------------------------------------------------------------
	bool IsAlive()
	{
		if (m_bAsleep)
			return true;

		return GEORGE_IM_Tools.CountLiving(m_Squad) > 0;
	}

	//------------------------------------------------------------------------------------------------
	bool IsEngaged()
	{
		return m_bEngaged;
	}

	//------------------------------------------------------------------------------------------------
	bool IsMounted()
	{
		return m_bMounted;
	}

	//------------------------------------------------------------------------------------------------
	SCR_AIGroup GetSquad()
	{
		return m_Squad;
	}

	//------------------------------------------------------------------------------------------------
	vector GetPlace()
	{
		if (m_bAsleep)
			return m_vPlace;

		if (m_bMounted && m_Armor.m_Vehicle)
			return m_Armor.m_Vehicle.GetOrigin();

		if (!m_Squad)
			return m_vPlace;

		return GEORGE_IM_Tools.PlaceOf(m_Squad);
	}

	//------------------------------------------------------------------------------------------------
	//! Sends the squad to a place after a while.
	void Engage(vector target, float delay)
	{
		m_bEngaged = true;
		m_vTarget = target;
		m_fEngageAt = GEORGE_IM_Tools.Now() + delay;
		m_fLastContact = m_fEngageAt;
		m_bUnderway = false;
	}

	//------------------------------------------------------------------------------------------------
	void Update(notnull array<IEntity> players)
	{
		if (!IsAlive())
			return;

		if (m_bAsleep)
		{
			UpdateAsleep(players);
			return;
		}

		if (m_bGettingOut)
		{
			m_bGettingOut = GEORGE_IM_Tools.GetOut(m_Squad) > 0;
			return;
		}

		if (!m_bEngaged && IsInContact())
		{
			IEntity prey = GEORGE_IM_Tools.FindNearest(players, GetPlace(), CONTACT_REACH);
			if (prey)
				Engage(prey.GetOrigin(), 0);
		}

		if (m_bEngaged)
			UpdateEngaged(players);
		else
			UpdatePatrol();
	}

	//------------------------------------------------------------------------------------------------
	//! Follows the route, or goes to a fight, without anybody being there.
	protected void UpdateAsleep(notnull array<IEntity> players)
	{
		float now = GEORGE_IM_Tools.Now();
		float passed = now - m_fMovedAt;
		m_fMovedAt = now;
		if (m_bAppearing || (m_bEngaged && now < m_fEngageAt))
			return;

		vector goal = m_vTarget;
		if (!m_bEngaged)
		{
			if (!m_bUnderway)
			{
				if (now < m_fSetOutAt)
					return;

				m_vGoal = FindGoal();
				m_bUnderway = true;
			}

			goal = m_vGoal;
		}

		float speed = WALK_SPEED;
		if (m_bMounted)
			speed = DRIVE_SPEED;

		float left = vector.DistanceXZ(m_vPlace, goal);
		float step = speed * passed;
		vector next = goal;
		if (step < left)
			next = GEORGE_IM_Tools.Ground(vector.Lerp(m_vPlace, goal, step / left));

		// It waits at a distance until it may be brought in. It may still move away from players.
		IEntity near = GEORGE_IM_Tools.FindNearest(players, next, GEORGE_IM_Watch.KEEP_AWAY);
		if (near && vector.DistanceXZ(near.GetOrigin(), next) < vector.DistanceXZ(near.GetOrigin(), m_vPlace))
			return;

		if (step < left)
		{
			m_vPlace = next;
			return;
		}

		// Nobody was there, or they would be in the world by now.
		m_vPlace = goal;
		m_bEngaged = false;
		m_bUnderway = false;
		m_fSetOutAt = now + Math.RandomFloat(10, 60);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsInContact()
	{
		if (GEORGE_IM_Tools.IsInCombat(m_Squad) || GEORGE_IM_Tools.CountLiving(m_Squad) < m_iStrength)
			return true;

		return m_bMounted && GEORGE_IM_Tools.IsInCombat(m_Armor.m_Gunner);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateEngaged(notnull array<IEntity> players)
	{
		float now = GEORGE_IM_Tools.Now();
		if (now < m_fEngageAt)
			return;

		if (m_bMounted)
		{
			if (!m_Attack)
				m_Attack = new GEORGE_IM_AttackVehicle(m_Armor, m_vTarget);

			m_Attack.Update(players);
			if (m_Attack.IsDriving())
			{
				m_fLastContact = now;
				return;
			}
		}

		IEntity prey = GEORGE_IM_Tools.FindNearest(players, GEORGE_IM_Tools.PlaceOf(m_Squad), SEARCH_REACH);
		if (prey || GEORGE_IM_Tools.IsInCombat(m_Squad))
			m_fLastContact = now;

		if (now - m_fLastContact > QUIET_SECONDS && vector.DistanceXZ(GEORGE_IM_Tools.PlaceOf(m_Squad), m_vTarget) < SEARCH_REACH)
		{
			// The vehicle stays where it is, with its gunner.
			m_bGettingOut = m_bMounted;
			m_bMounted = false;
			m_Attack = null;
			m_bEngaged = false;
			m_iStrength = GEORGE_IM_Tools.CountLiving(m_Squad);
			m_fSetOutAt = now + 15;
			return;
		}

		if (m_bMounted)
			return;

		AIWaypoint order = m_Squad.GetCurrentWaypoint();
		if (prey)
		{
			if (!order || vector.DistanceXZ(order.GetOrigin(), prey.GetOrigin()) > 100)
				GEORGE_IM_Tools.Order(m_Squad, GEORGE_IM_Tools.SEARCH, GEORGE_IM_Tools.Around(prey.GetOrigin(), 0, 40), 30);
		}
		else if (!order || vector.DistanceXZ(order.GetOrigin(), m_vTarget) > 100)
		{
			GEORGE_IM_Tools.Order(m_Squad, GEORGE_IM_Tools.SEARCH, GEORGE_IM_Tools.Around(m_vTarget, 0, 80), 40);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdatePatrol()
	{
		float now = GEORGE_IM_Tools.Now();
		vector place = GetPlace();
		if (m_bMounted && !m_Armor.CanDrive())
		{
			m_bMounted = false;
			m_bGettingOut = true;
			m_bUnderway = false;
			return;
		}

		if (!m_bUnderway)
		{
			if (now < m_fSetOutAt)
				return;

			SetOut(now);
			return;
		}

		float reached = 25;
		if (vector.DistanceXZ(place, m_vGoal) < reached || (!m_bMounted && !m_Squad.GetCurrentWaypoint()))
		{
			m_bUnderway = false;
			m_fSetOutAt = now + Math.RandomFloat(10, 60);
			return;
		}

		if (vector.DistanceXZ(place, m_vLastPlace) > 6)
		{
			m_vLastPlace = place;
			m_fLastMoved = now;
		}
		else if (now - m_fLastMoved > STUCK_SECONDS)
		{
			// Try the other way around.
			m_fDirection = -m_fDirection;
			m_bUnderway = false;
			m_fSetOutAt = now;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected vector FindGoal()
	{
		vector goal;
		for (int i = 0; i < 10; i++)
		{
			m_fAngle += m_fDirection * Math.RandomFloat(0.4, 0.8);
			float distance = Math.RandomFloat(m_fNearest, m_fFarthest);
			goal = GEORGE_IM_Tools.Ground(m_vObjective + Vector(Math.Cos(m_fAngle) * distance, 0, Math.Sin(m_fAngle) * distance));
			if (m_bMounted)
				goal = GEORGE_IM_Tools.NearestRoad(goal, 300);

			if (!GEORGE_IM_Tools.IsWater(goal) && GEORGE_IM_Tools.Steepness(goal, 5) < 0.5)
				break;
		}

		return goal;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetOut(float now)
	{
		vector goal = FindGoal();
		m_vGoal = goal;
		m_bUnderway = true;
		m_vLastPlace = GetPlace();
		m_fLastMoved = now;
		if (!m_bMounted)
		{
			GEORGE_IM_Tools.Order(m_Squad, GEORGE_IM_Tools.MOVE, goal, 20);
			return;
		}

		GEORGE_IM_Tools.SetHandBrake(m_Armor.m_Vehicle, false);
		GEORGE_IM_Tools.Order(m_Armor.m_Driver, GEORGE_IM_Tools.MOVE, goal, 12);
	}
}

//! The company outside the objectives. When fighting breaks out, only a part of it goes there.
class GEORGE_IM_PatrolCompany
{
	protected static const float CONTACT_REACH = 600;
	protected static const float RESPONSE_PAUSE = 300;

	protected float m_fMinResponse;
	protected float m_fMaxResponse;
	protected ref array<ref GEORGE_IM_CompanyPatrol> m_aPatrols = {};
	protected float m_fNextResponse;

	//------------------------------------------------------------------------------------------------
	void GEORGE_IM_PatrolCompany(float minResponse, float maxResponse)
	{
		m_fMinResponse = minResponse;
		m_fMaxResponse = maxResponse;
	}

	//------------------------------------------------------------------------------------------------
	void Add(notnull GEORGE_IM_CompanyPatrol patrol)
	{
		m_aPatrols.Insert(patrol);
	}

	//------------------------------------------------------------------------------------------------
	int CountMounted()
	{
		int count;
		foreach (GEORGE_IM_CompanyPatrol patrol : m_aPatrols)
		{
			if (patrol.IsMounted())
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	int CountPatrols()
	{
		return m_aPatrols.Count();
	}

	//------------------------------------------------------------------------------------------------
	void Update(notnull array<IEntity> players, notnull array<SCR_AIGroup> defenders)
	{
		foreach (GEORGE_IM_CompanyPatrol patrol : m_aPatrols)
			patrol.Update(players);

		if (GEORGE_IM_Tools.Now() < m_fNextResponse)
			return;

		vector contact;
		if (FindContact(players, defenders, contact))
			Respond(contact);
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindContact(notnull array<IEntity> players, notnull array<SCR_AIGroup> defenders, out vector contact)
	{
		array<SCR_AIGroup> groups = {};
		groups.Copy(defenders);
		foreach (GEORGE_IM_CompanyPatrol patrol : m_aPatrols)
			groups.Insert(patrol.GetSquad());

		foreach (SCR_AIGroup group : groups)
		{
			if (!group || !GEORGE_IM_Tools.IsInCombat(group))
				continue;

			IEntity prey = GEORGE_IM_Tools.FindNearest(players, GEORGE_IM_Tools.PlaceOf(group), CONTACT_REACH);
			if (!prey)
				continue;

			contact = prey.GetOrigin();
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The nearest free squads go. Squads that are fighting already count as well, so that never more than the largest share is in action.
	protected void Respond(vector contact)
	{
		array<GEORGE_IM_CompanyPatrol> free = {};
		int living;
		int engaged;
		foreach (GEORGE_IM_CompanyPatrol patrol : m_aPatrols)
		{
			if (!patrol.IsAlive())
				continue;

			living++;
			if (patrol.IsEngaged())
				engaged++;
			else
				free.Insert(patrol);
		}

		m_fNextResponse = GEORGE_IM_Tools.Now() + RESPONSE_PAUSE;
		int wanted = Math.Round(living * Math.RandomFloat(m_fMinResponse, m_fMaxResponse)) - engaged;
		int sent;
		while (sent < wanted && !free.IsEmpty())
		{
			int nearest;
			foreach (int index, GEORGE_IM_CompanyPatrol candidate : free)
			{
				if (vector.DistanceXZ(candidate.GetPlace(), contact) < vector.DistanceXZ(free[nearest].GetPlace(), contact))
					nearest = index;
			}

			free[nearest].Engage(GEORGE_IM_Tools.Around(contact, 0, 60), Math.RandomFloat(20, 90));
			free.RemoveOrdered(nearest);
			sent++;
		}

		PrintFormat("GEORGE_IM | Company: contact at %1, %2 squads were fighting, %3 more sent, %4 left in all", contact, engaged, sent, living);
	}
}
