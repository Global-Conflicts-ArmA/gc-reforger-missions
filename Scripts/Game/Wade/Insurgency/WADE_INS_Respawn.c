//! Insurgency: brings the dead back in waves, at the patrol base if the platoon has one and at the airfield otherwise.
class WADE_INS_Respawn
{
	protected static const float DANGER = 120; // No wave lands this close to insurgents
	protected static const float RETRY = 30;
	protected static const float RAID_LASTS = 900;

	protected WADE_INS_DirectorComponent m_Director;
	protected IEntity m_Generator;
	protected vector m_vPatrolBase;
	protected float m_fPatrolHeading;
	protected float m_fUntilWave;
	protected float m_fEmpty;
	protected float m_fUntilRaid;
	protected float m_fRaid; // Seconds since the insurgents came for the patrol base
	protected float m_fOverrun;
	protected ref WADE_INS_Squad m_Raiders;
	protected ref array<IEntity> m_aSandbags = {};
	protected int m_iSupplies; // Sandbag walls the platoon can still build

	//------------------------------------------------------------------------------------------------
	void WADE_INS_Respawn(WADE_INS_DirectorComponent director)
	{
		m_Director = director;
	}

	//------------------------------------------------------------------------------------------------
	void Begin()
	{
		GC_LobbyManager.GetManager().GC_SetFactionRespawnTickets(WADE_INS_Tools.PLAYERS, m_Director.GetSettings().m_iTickets);
		Schedule(m_Director.GetSettings().m_fWave);
	}

	//------------------------------------------------------------------------------------------------
	protected void Schedule(float seconds)
	{
		m_fUntilWave = seconds;
		GC_LobbyManager.GetManager().GC_AnnounceRespawnWave(WADE_INS_Tools.PLAYERS, seconds);
	}

	//------------------------------------------------------------------------------------------------
	int CountTickets()
	{
		return GC_LobbyManager.GetManager().GC_GetFactionRespawnTickets(WADE_INS_Tools.PLAYERS);
	}

	//------------------------------------------------------------------------------------------------
	//! True once everybody is dead and nobody can come back.
	bool IsLost()
	{
		return m_fEmpty > 20;
	}

	//------------------------------------------------------------------------------------------------
	bool HasPatrolBase()
	{
		return m_Generator != null;
	}

	//------------------------------------------------------------------------------------------------
	vector GetPatrolBase()
	{
		return m_vPatrolBase;
	}

	//------------------------------------------------------------------------------------------------
	//! Unloads a truck. A new patrol base replaces the old one.
	bool SetPatrolBase(IEntity truck)
	{
		vector place = truck.GetOrigin();
		if (vector.DistanceXZ(place, m_Director.GetBase()) < m_Director.GetSettings().m_fPatrolBaseDistance)
			return false;

		// Behind the truck, on whichever side has room.
		float heading = truck.GetYawPitchRoll()[0];
		vector spot;
		if (!SCR_WorldTools.FindEmptyTerrainPosition(spot, WADE_INS_Tools.Offset(place, heading + 180, 9), 15, 2, 2))
			return false;

		IEntity generator = WADE_INS_Tools.SpawnOnGround(WADE_INS_Prefabs.GENERATOR, spot, heading);
		if (!generator)
			return false;

		WADE_INS_Tools.Remove(m_Generator);
		RemoveSandbags();
		m_iSupplies = m_Director.GetSettings().m_iSandbags;
		m_Generator = generator;
		m_Director.SetPatrolPost(true, spot);
		m_vPatrolBase = spot;
		m_fPatrolHeading = heading;
		PlanRaid();
		m_Director.GetMap().Mark("INS_PatrolBase", "recon-outpost", WADE_INS_Map.SITUATION, spot, "Patrol base");
		m_Director.GetIntel().Log("Patrol base set up at grid " + WADE_INS_Tools.Grid(spot) + ".");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	float GetPatrolHeading()
	{
		return m_fPatrolHeading;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts the patrol base of the last session back.
	void Restore(vector place, float heading, int sandbags, int supplies)
	{
		place = WADE_INS_Tools.Ground(place);
		m_Generator = WADE_INS_Tools.SpawnOnGround(WADE_INS_Prefabs.GENERATOR, place, heading);
		if (!m_Generator)
			return;

		m_vPatrolBase = place;
		m_fPatrolHeading = heading;
		m_iSupplies = sandbags;
		while (m_iSupplies > 0 && BuildSandbags())
		{
		}

		m_iSupplies = supplies;
		m_Director.SetPatrolPost(true, place);
		PlanRaid();
		m_Director.GetMap().Mark("INS_PatrolBase", "recon-outpost", WADE_INS_Map.SITUATION, place, "Patrol base");
	}

	//------------------------------------------------------------------------------------------------
	int CountSandbags()
	{
		return m_aSandbags.Count();
	}

	//------------------------------------------------------------------------------------------------
	int GetSupplies()
	{
		return m_iSupplies;
	}

	//------------------------------------------------------------------------------------------------
	//! A truck brought more.
	void AddSupplies(int walls)
	{
		m_iSupplies += walls;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts the next wall into a ring around the generator, with a gap for every way in.
	bool BuildSandbags()
	{
		if (!m_Generator || m_iSupplies <= 0 || m_aSandbags.Count() >= 24)
			return false;

		int index = m_aSandbags.Count();
		float radius = 13;
		if (index >= 12)
			radius = 19;

		// Three walls to a side, and an opening between the sides.
		int side = index % 4;
		int step = (index / 4) % 3 - 1;
		float heading = m_fPatrolHeading + side * 90 + 45;
		vector spot = WADE_INS_Tools.Offset(m_vPatrolBase, heading, radius);
		spot = WADE_INS_Tools.Offset(spot, heading + 90, step * 3.2);
		IEntity wall = WADE_INS_Tools.SpawnOnGround(WADE_INS_Prefabs.SANDBAG, spot, heading);
		if (!wall)
			return false;

		m_aSandbags.Insert(wall);
		m_iSupplies--;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveSandbags()
	{
		foreach (IEntity wall : m_aSandbags)
		{
			WADE_INS_Tools.Remove(wall);
		}

		m_aSandbags.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected void PlanRaid()
	{
		m_Raiders = null;
		m_fRaid = 0;
		m_fOverrun = 0;
		m_fUntilRaid = Math.RandomFloat(1200, 2400) * m_Director.GetMorale().GetPause();
	}

	//------------------------------------------------------------------------------------------------
	//! Now and then insurgents come for the patrol base. They wreck the generator if nobody stops them.
	protected void UpdateRaid()
	{
		if (!m_Generator)
			return;

		if (!m_Raiders)
		{
			m_fUntilRaid -= 1;
			if (m_fUntilRaid > 0)
				return;

			// Nobody fights over a place without players.
			if (m_Director.GetPlayers().GetDistance(m_vPatrolBase) > 500)
			{
				m_fUntilRaid = 120;
				return;
			}

			m_Raiders = m_Director.Attack(m_vPatrolBase, Math.RandomIntInclusive(7, 11));
			return;
		}

		m_fRaid += 1;
		if (m_Raiders.IsGone() || m_fRaid > RAID_LASTS)
		{
			PlanRaid();
			return;
		}

		if (m_Raiders.CountFit() == 0 && m_Raiders.CountWaiting() == 0)
		{
			PlanRaid();
			m_Director.AddScore(20);
			m_Director.GetIntel().Log("The attack on the patrol base is beaten.");
			return;
		}

		if (m_Raiders.CountFitNear(m_vPatrolBase, 30) == 0 || m_Director.GetPlayers().GetDistance(m_vPatrolBase) < 60)
		{
			m_fOverrun = 0;
			return;
		}

		m_fOverrun += 1;
		if (m_fOverrun < 30)
			return;

		WADE_INS_Tools.Remove(m_Generator);
		LosePatrolBase();
	}

	//------------------------------------------------------------------------------------------------
	protected void LosePatrolBase()
	{
		m_Generator = null;
		m_Raiders = null;
		m_iSupplies = 0;
		m_aSandbags.Clear();
		m_Director.SetPatrolPost(false, vector.Zero);
		m_Director.GetMap().Unmark("INS_PatrolBase");
		m_Director.AddScore(-20);
		m_Director.GetIntel().Log("The patrol base is lost.");
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second.
	void Update()
	{
		if (m_Generator && WADE_INS_Tools.IsWrecked(m_Generator))
			LosePatrolBase();

		UpdateRaid();

		if (m_Director.GetPlayers().Count() == 0 && CountTickets() == 0 && !GC_LobbyManager.GetManager().GC_IsRespawnWavePending())
			m_fEmpty += 1;
		else
			m_fEmpty = 0;

		m_fUntilWave -= 1;
		if (m_fUntilWave > 0)
			return;

		if (CountTickets() <= 0)
		{
			m_fUntilWave = RETRY;
			return;
		}

		GC_LobbyManager.GetManager().GC_QueueRespawnWave({WADE_INS_Tools.PLAYERS}, 0, true, false, PickLocation());
		Schedule(m_Director.GetSettings().m_fWave);
	}

	//------------------------------------------------------------------------------------------------
	protected GC_RespawnLocation PickLocation()
	{
		GC_PositionRespawnLocation location = new GC_PositionRespawnLocation();
		location.m_bSnapToTerrain = true;
		location.m_fSpacing = 2;
		location.m_iColumns = 5;
		if (m_Generator && !m_Director.IsEnemyNear(m_vPatrolBase, DANGER))
		{
			location.m_vPosition = WADE_INS_Tools.Offset(m_vPatrolBase, m_fPatrolHeading + 180, 4);
			location.m_fHeading = m_fPatrolHeading;
			return location;
		}

		location.m_vPosition = m_Director.GetRespawnPoint();
		location.m_fHeading = m_Director.GetRespawnHeading();
		return location;
	}
}
