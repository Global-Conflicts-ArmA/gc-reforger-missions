//! One squad that goes around the three objectives for the whole match, on foot or in an armored vehicle.
//! Route, direction and pace change from leg to leg, and it is drawn toward an objective where players show up.
class GEORGE_IM_RovingPatrol
{
	protected static const float CONTACT_REACH = 350;
	protected static const float HUNT_REACH = 450;
	protected static const float STUCK_SECONDS = 90;

	protected ref array<vector> m_aTowns = {};
	protected ref GEORGE_IM_Armor m_Armor;
	protected SCR_AIGroup m_Squad;
	protected bool m_bMounted;
	protected bool m_bGettingOut;
	protected int m_iTown;
	protected int m_iDirection = 1;
	protected vector m_vGoal;
	protected bool m_bUnderway;
	protected float m_fSetOutAt;
	protected vector m_vLastPlace;
	protected float m_fLastMoved;
	protected int m_iStrength;

	//------------------------------------------------------------------------------------------------
	void GEORGE_IM_RovingPatrol(GEORGE_IM_EnemyForce force, GEORGE_IM_EnemyConfig config, notnull array<vector> towns)
	{
		m_aTowns.Copy(towns);
		m_iTown = Math.RandomInt(0, m_aTowns.Count());
		if (Math.RandomInt(0, 2) == 0)
			m_iDirection = -1;

		// It starts somewhere on the way to the next objective.
		vector here = m_aTowns[m_iTown];
		vector next = m_aTowns[NextTown()];
		vector start = GEORGE_IM_Tools.Ground(vector.Lerp(here, next, Math.RandomFloat(0.35, 0.65)));
		GEORGE_IM_Squad squad = config.m_aSquads.GetRandomElement();
		if (Math.RandomFloat01() < config.m_fMountedPatrolChance)
		{
			start = GEORGE_IM_Tools.NearestRoad(start, 600);
			m_Armor = force.SpawnArmor(start, GEORGE_IM_Tools.Heading(start, next), squad);
			if (m_Armor)
			{
				m_Squad = m_Armor.m_Riders;
				m_bMounted = m_Armor.m_Driver != null;
				m_bGettingOut = !m_bMounted;
			}
		}

		if (!m_Armor)
		{
			array<vector> taken = {};
			GEORGE_IM_Tools.FindPlace(start, 0, 80, 3, taken, start);
			m_Squad = force.SpawnGroup(start);
			if (m_Squad)
			{
				foreach (ResourceName soldier : squad.m_aSoldiers)
					force.SpawnSoldier(soldier, m_Squad, start);
			}
		}

		m_iStrength = GEORGE_IM_Tools.CountLiving(m_Squad);
		m_vLastPlace = start;
		m_fLastMoved = GEORGE_IM_Tools.Now();
		m_fSetOutAt = m_fLastMoved + 10;
	}

	//------------------------------------------------------------------------------------------------
	bool IsMounted()
	{
		return m_bMounted;
	}

	//------------------------------------------------------------------------------------------------
	protected int NextTown()
	{
		int count = m_aTowns.Count();
		return (m_iTown + m_iDirection + count) % count;
	}

	//------------------------------------------------------------------------------------------------
	void Update(notnull array<IEntity> players)
	{
		if (m_bMounted)
			UpdateMounted(players);
		else if (GEORGE_IM_Tools.CountLiving(m_Squad) > 0)
			UpdateOnFoot(players);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateMounted(notnull array<IEntity> players)
	{
		float now = GEORGE_IM_Tools.Now();
		if (!m_Armor.CanDrive())
		{
			Dismount("vehicle or driver lost");
			return;
		}

		vector place = m_Armor.m_Vehicle.GetOrigin();
		bool contact = GEORGE_IM_Tools.IsInCombat(m_Squad) || GEORGE_IM_Tools.IsInCombat(m_Armor.m_Gunner) || GEORGE_IM_Tools.CountLiving(m_Squad) < m_iStrength;
		if (contact && GEORGE_IM_Tools.FindNearest(players, place, CONTACT_REACH))
		{
			Dismount("contact");
			return;
		}

		if (!m_bUnderway)
		{
			m_vLastPlace = place;
			m_fLastMoved = now;
			if (now >= m_fSetOutAt)
			{
				PickGoal(players);
				m_vGoal = GEORGE_IM_Tools.NearestRoad(m_vGoal, 250);
				GEORGE_IM_Tools.SetHandBrake(m_Armor.m_Vehicle, false);
				GEORGE_IM_Tools.Order(m_Armor.m_Driver, GEORGE_IM_Tools.MOVE, m_vGoal, 12);
				m_bUnderway = true;
			}

			return;
		}

		if (vector.DistanceXZ(place, m_vGoal) < 25)
		{
			m_bUnderway = false;
			m_fSetOutAt = now + Math.RandomFloat(15, 75);
			return;
		}

		if (vector.DistanceXZ(place, m_vLastPlace) > 6)
		{
			m_vLastPlace = place;
			m_fLastMoved = now;
		}
		else if (now - m_fLastMoved > STUCK_SECONDS)
		{
			Dismount("stuck");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The squad goes on without its vehicle, which stays behind with its gunner.
	protected void Dismount(string reason)
	{
		PrintFormat("GEORGE_IM | Roving patrol dismounts: %1", reason);
		m_bMounted = false;
		m_bGettingOut = true;
		m_bUnderway = false;
		m_fSetOutAt = GEORGE_IM_Tools.Now() + 15;
		GEORGE_IM_Tools.Halt(m_Armor.m_Vehicle, m_Armor.m_Driver);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateOnFoot(notnull array<IEntity> players)
	{
		if (m_bGettingOut)
		{
			m_bGettingOut = GEORGE_IM_Tools.GetOut(m_Squad) > 0;
			return;
		}

		float now = GEORGE_IM_Tools.Now();
		vector place = GEORGE_IM_Tools.PlaceOf(m_Squad);
		AIWaypoint order = m_Squad.GetCurrentWaypoint();
		if (GEORGE_IM_Tools.IsInCombat(m_Squad))
		{
			IEntity prey = GEORGE_IM_Tools.FindNearest(players, place, HUNT_REACH);
			if (prey && (!order || vector.DistanceXZ(order.GetOrigin(), prey.GetOrigin()) > 75))
				GEORGE_IM_Tools.Order(m_Squad, GEORGE_IM_Tools.SEARCH, GEORGE_IM_Tools.Around(prey.GetOrigin(), 0, 25), 30);

			m_bUnderway = false;
			m_fSetOutAt = now + 20;
			return;
		}

		if (m_bUnderway)
		{
			if (order && vector.DistanceXZ(place, m_vGoal) > 25)
				return;

			m_bUnderway = false;
			m_fSetOutAt = now + Math.RandomFloat(10, 60);
			return;
		}

		if (now < m_fSetOutAt)
			return;

		PickGoal(players);
		GEORGE_IM_Tools.Order(m_Squad, GEORGE_IM_Tools.MOVE, m_vGoal, 20);
		m_bUnderway = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void PickGoal(notnull array<IEntity> players)
	{
		int next = -1;
		if (Math.RandomInt(0, 2) == 0)
		{
			foreach (int town, vector center : m_aTowns)
			{
				if (town != m_iTown && GEORGE_IM_Tools.FindNearest(players, center, 450))
					next = town;
			}
		}

		if (next < 0)
		{
			if (Math.RandomFloat01() < 0.25)
				m_iDirection = -m_iDirection;

			next = NextTown();
		}

		m_iTown = next;
		m_vGoal = GEORGE_IM_Tools.Around(m_aTowns[m_iTown], 40, 160);
	}
}
