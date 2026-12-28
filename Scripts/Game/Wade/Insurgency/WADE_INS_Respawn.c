//! Insurgency: brings the dead back in waves, at the patrol base if the platoon has one and at the airfield otherwise.
class WADE_INS_Respawn
{
	protected static const float DANGER = 120; // No wave lands this close to insurgents
	protected static const float RETRY = 30;

	protected WADE_INS_DirectorComponent m_Director;
	protected IEntity m_Generator;
	protected vector m_vPatrolBase;
	protected float m_fPatrolHeading;
	protected float m_fUntilWave;
	protected float m_fEmpty;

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
		m_Generator = generator;
		m_vPatrolBase = spot;
		m_fPatrolHeading = heading;
		m_Director.GetMap().Mark("INS_PatrolBase", "recon-outpost", WADE_INS_Map.SITUATION, spot, "Patrol base");
		m_Director.GetIntel().Log("Patrol base set up at grid " + WADE_INS_Tools.Grid(spot) + ".");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second.
	void Update()
	{
		if (m_Generator && WADE_INS_Tools.IsWrecked(m_Generator))
		{
			m_Generator = null;
			m_Director.GetMap().Unmark("INS_PatrolBase");
			m_Director.ShowPage();
		}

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
