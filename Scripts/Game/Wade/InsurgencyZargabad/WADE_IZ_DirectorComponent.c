[ComponentEditorProps(category: "GC Missions/Wade", description: "Insurgency on Zargabad: red squares, ammo caches, intel, bomb strikes and the mobile headquarters.")]
class WADE_IZ_DirectorComponentClass : SCR_BaseGameModeComponentClass
{
}

//! Insurgency on Zargabad: the mission itself, after the Arma 3 mission by J0K3R and Darksidesix. Everything is decided on the server.
class WADE_IZ_DirectorComponent : SCR_BaseGameModeComponent
{
	static const int RED = 0xFFE60000;
	protected static const int KHAKI = 0xFF7D7A4B;
	protected static const int GREY = 0xFF303030;
	protected static const string TITLE = "Insurgency";
	protected static const string CACHES_KEY = "caches"; // Lobby parameter of the squad leader

	protected static const int TICK_MS = 250;
	protected static const int PER_SECOND = 4;
	protected static const int HEADQUARTERS_SECONDS = 30; // Between two updates of its map marker
	protected static const float KEEP = 60; // An awake square counts as this much closer, so squares don't take turns

	[Attribute("", UIWidgets.Object, "Numbers of the mission.")]
	protected ref WADE_IZ_Settings m_Settings;

	[Attribute("", UIWidgets.EditBox, "Names of the squares whose insurgents appear at 350 meters.")]
	protected ref array<string> m_aNearSquares;

	[Attribute("", UIWidgets.EditBox, "Names of the squares whose insurgents appear at 750 meters.")]
	protected ref array<string> m_aFarSquares;

	[Attribute("", UIWidgets.EditBox, "Names of the squares that can have an armored vehicle.")]
	protected ref array<string> m_aArmorSquares;

	[Attribute("", UIWidgets.Object, "Towns where the ammo cache can be.")]
	protected ref array<ref WADE_IZ_Town> m_aTowns;

	[Attribute("", UIWidgets.Object, "Vehicles that are replaced.")]
	protected ref array<ref WADE_IZ_VehicleSet> m_aVehicleSets;

	[Attribute("", UIWidgets.Object, "Service pads.")]
	protected ref array<ref WADE_IZ_PadConfig> m_aPadConfigs;

	[Attribute("IZ_Respawn", UIWidgets.EditBox, "Name of an entity where players arrive at the base.")]
	protected string m_sBase;

	[Attribute("IZ_MHQ", UIWidgets.EditBox, "Name of the vehicle that is the mobile headquarters.")]
	protected string m_sHeadquarters;

	[Attribute("RANGER_SL", UIWidgets.EditBox, "Part of the file name of the squad leader's character. Only the squad leader calls bombs.")]
	protected string m_sLeader;

	//! Where players step out at the mobile headquarters.
	[RplProp()]
	protected vector m_vHeadquarters;

	//! It is in one piece and stands still.
	[RplProp()]
	protected bool m_bHeadquartersReady;

	[RplProp()]
	protected vector m_vBase;

	protected static WADE_IZ_DirectorComponent s_Instance;

	protected ref WADE_INS_Players m_Players = new WADE_INS_Players();
	protected ref WADE_INS_Map m_Map = new WADE_INS_Map();
	protected ref WADE_INS_Houses m_Houses = new WADE_INS_Houses();
	protected ref WADE_IZ_Strikes m_Strikes;
	protected ref WADE_IZ_Cache m_Cache;
	protected ref array<ref WADE_IZ_Square> m_aSquares = {};
	protected ref array<ref WADE_IZ_PoolVehicle> m_aPool = {};
	protected ref array<ref WADE_IZ_Pad> m_aPads = {};
	protected ref array<IEntity> m_aRemains = {}; // Bodies and wrecks
	protected ref array<vector> m_aBlasts = {};
	protected WADE_IZ_PoolVehicle m_Headquarters;
	protected int m_iTick;
	protected int m_iDestroyed;
	protected bool m_bRunning;
	protected bool m_bFailed;

	//------------------------------------------------------------------------------------------------
	static WADE_IZ_DirectorComponent GetInstance()
	{
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	WADE_IZ_Settings GetSettings()
	{
		return m_Settings;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Map GetMap()
	{
		return m_Map;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Houses GetHouses()
	{
		return m_Houses;
	}

	//------------------------------------------------------------------------------------------------
	vector GetBase()
	{
		return m_vBase;
	}

	//------------------------------------------------------------------------------------------------
	vector GetHeadquarters()
	{
		return m_vHeadquarters;
	}

	//------------------------------------------------------------------------------------------------
	bool IsHeadquartersReady()
	{
		return m_bHeadquartersReady;
	}

	//------------------------------------------------------------------------------------------------
	bool IsWon()
	{
		return m_bRunning && m_iDestroyed >= m_Settings.m_iCaches;
	}

	//------------------------------------------------------------------------------------------------
	//! Shows a message to one player.
	static void TellPlayer(int player, string title, string text)
	{
		GC_AdminSession session = GC_AdminSession.GetManager();
		GC_LobbyPlayerController controller = GC_LobbyPlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(player));
		if (session && controller)
			controller.DeliverAdminMessage(session.NextMessageId(), 0, "Mission", GC_EAdminMessageAudience.FACTION, text, true, false, true, title);
	}

	//------------------------------------------------------------------------------------------------
	//! Start
	//------------------------------------------------------------------------------------------------
	protected bool Begin()
	{
		IEntity base = GetGame().GetWorld().FindEntityByName(m_sBase);
		if (!base || !m_Settings || !m_aTowns || m_aTowns.IsEmpty())
		{
			Print("WADE_IZ | Base, settings or towns missing", LogLevel.ERROR);
			return false;
		}

		m_vBase = base.GetOrigin();
		Replication.BumpMe();
		ReadCaches();
		m_Strikes = new WADE_IZ_Strikes(this);
		AddSquares(m_aNearSquares, 350);
		AddSquares(m_aFarSquares, 750);
		CollectVehicles();
		CollectPads();
		if (!HideCache())
			return false;

		m_bRunning = true;
		PrintFormat("WADE_IZ | Start: %1 squares, %2 vehicles, %3 pads, %4 caches", m_aSquares.Count(), m_aPool.Count(), m_aPads.Count(), m_Settings.m_iCaches);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The number the squad leader picked in the briefing.
	protected void ReadCaches()
	{
		GC_LobbyParameterValue choice = GC_LobbyManager.GetManager().GC_ReadParameter(WADE_INS_Tools.PLAYERS, CACHES_KEY);
		if (!choice)
			return;

		int caches = choice.GetSelectionKey().ToInt();
		if (caches > 0)
			m_Settings.m_iCaches = caches;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddSquares(array<string> names, float wake)
	{
		foreach (string name : names)
		{
			IEntity marker = GetGame().GetWorld().FindEntityByName(name);
			if (marker)
				m_aSquares.Insert(new WADE_IZ_Square(this, marker, wake, m_aArmorSquares.Contains(name)));
			else
				PrintFormat("WADE_IZ | Square missing: %1", name, level: LogLevel.ERROR);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void CollectVehicles()
	{
		foreach (WADE_IZ_VehicleSet group : m_aVehicleSets)
		{
			foreach (string name : group.m_aNames)
			{
				IEntity vehicle = GetGame().GetWorld().FindEntityByName(name);
				if (!vehicle)
				{
					PrintFormat("WADE_IZ | Vehicle missing: %1", name, level: LogLevel.ERROR);
					continue;
				}

				WADE_IZ_PoolVehicle entry = new WADE_IZ_PoolVehicle(vehicle, group.m_fDelay);
				m_aPool.Insert(entry);
				if (name == m_sHeadquarters)
					m_Headquarters = entry;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void CollectPads()
	{
		foreach (WADE_IZ_PadConfig config : m_aPadConfigs)
		{
			IEntity center = GetGame().GetWorld().FindEntityByName(config.m_sName);
			if (center)
				m_aPads.Insert(new WADE_IZ_Pad(center.GetOrigin(), config.m_vHalf));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Every town is as likely as any other, and so is every house in it.
	protected bool HideCache()
	{
		vector spot;
		float heading;
		for (int i = 0; i < 30; i++)
		{
			WADE_IZ_Town town = m_aTowns.GetRandomElement();
			if (!m_Houses.FindRoom(WADE_INS_Tools.Ground(town.m_vCenter), town.m_fRadius, spot, heading))
				continue;

			m_Cache = new WADE_IZ_Cache(m_iDestroyed);
			if (!m_Cache.Place(spot, heading))
				return false;

			PrintFormat("WADE_IZ | Cache in %1 at %2", town.m_sName, spot);
			return true;
		}

		Print("WADE_IZ | No house with a room for the cache", LogLevel.ERROR);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Course of the mission
	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager)
			return;

		if (m_bFailed || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			// The mission is over, or never got going.
			if (m_bFailed || m_bRunning)
				GetGame().GetCallqueue().Remove(Tick);

			return;
		}

		m_Players.Update(TICK_MS * 0.001);
		if (!m_bRunning)
		{
			m_bFailed = !Begin();
			return;
		}

		if (m_Cache)
		{
			m_Cache.Watch();
			if (m_Cache.IsDestroyed())
				OnCacheDestroyed();
		}

		SpawnSome();
		m_iTick++;
		if (m_iTick % PER_SECOND == 0)
			UpdateSecond(m_iTick / PER_SECOND);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateSecond(int second)
	{
		WakeSquares();
		foreach (WADE_IZ_Square square : m_aSquares)
		{
			if (square.IsAwake())
				square.Update();
		}

		foreach (WADE_IZ_PoolVehicle vehicle : m_aPool)
		{
			vehicle.Update(1);
		}

		foreach (WADE_IZ_Pad pad : m_aPads)
		{
			pad.Update(1);
		}

		m_Strikes.Update();
		UpdateHeadquarters(second);
		Explode();
		if (second % m_Settings.m_iCleanup == 0)
			CleanUp();
	}

	//------------------------------------------------------------------------------------------------
	//! Distance to the nearest player. Those in aircraft count too.
	float GetDistance(vector place)
	{
		float nearest = float.MAX;
		foreach (WADE_INS_Player player : m_Players.GetAll())
		{
			nearest = Math.Min(nearest, vector.DistanceXZ(player.m_vPosition, place));
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	bool IsPlayerInside(WADE_IZ_Square square, float height)
	{
		foreach (WADE_INS_Player player : m_Players.GetAll())
		{
			if (!square.Contains(player.m_vPosition))
				continue;

			vector ground = WADE_INS_Tools.Ground(player.m_vPosition);
			if (player.m_vPosition[1] - ground[1] < height)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Insurgents of any square. The unconscious don't hold one.
	bool IsFighterInside(WADE_IZ_Square square)
	{
		foreach (WADE_IZ_Square home : m_aSquares)
		{
			if (!home.IsAwake())
				continue;

			foreach (WADE_IZ_Squad squad : home.GetSquads())
			{
				foreach (IEntity man : squad.GetMen())
				{
					if (man && square.Contains(man.GetOrigin()) && WADE_INS_Tools.IsFit(man))
						return true;
				}
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Wakes the squares near the players, the closest first, until there are enough insurgents. The rest sleeps.
	protected void WakeSquares()
	{
		array<WADE_IZ_Square> near = {};
		array<float> distances = {};
		foreach (WADE_IZ_Square square : m_aSquares)
		{
			square.Measure();
			if (!square.IsNear())
			{
				if (square.IsAwake())
					square.Sleep();

				continue;
			}

			float distance = square.GetDistance();
			if (square.IsAwake())
				distance -= KEEP;

			int index;
			while (index < distances.Count() && distances[index] < distance)
			{
				index++;
			}

			distances.InsertAt(distance, index);
			near.InsertAt(square, index);
		}

		int fighters;
		foreach (WADE_IZ_Square candidate : near)
		{
			int more = candidate.CountFighters();
			fighters += more;
			if (more > 0 && fighters > m_Settings.m_iMostFighters)
			{
				if (candidate.IsAwake())
					candidate.Sleep();
			}
			else if (!candidate.IsAwake())
			{
				candidate.Wake();
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Puts two men into the world per tick, for the closest squares first.
	protected void SpawnSome()
	{
		for (int i = 0; i < 2; i++)
		{
			WADE_IZ_Squad next;
			float nearest = float.MAX;
			foreach (WADE_IZ_Square square : m_aSquares)
			{
				if (!square.IsAwake() || square.GetDistance() >= nearest)
					continue;

				WADE_IZ_Squad squad = square.FindWaiting();
				if (!squad)
					continue;

				next = squad;
				nearest = square.GetDistance();
			}

			if (!next)
				return;

			next.SpawnNext();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Caches and intel
	//------------------------------------------------------------------------------------------------
	void OnFighterKilled(IEntity man)
	{
		m_aRemains.Insert(man);
		if (WADE_INS_Tools.Chance(m_Settings.m_iIntel * 0.01))
			WADE_INS_Tools.SpawnAt(WADE_IZ_Prefabs.SUITCASE, man.GetOrigin(), Math.RandomFloat(0, 360));
	}

	//------------------------------------------------------------------------------------------------
	void TakeIntel(IEntity suitcase)
	{
		if (!suitcase || suitcase.IsDeleted() || !m_bRunning)
			return;

		WADE_INS_Tools.Remove(suitcase);
		if (!m_Cache)
			return;

		m_Cache.Hint();
		WADE_INS_Tools.Tell(TITLE, "New intel received on the location of an ammo cache. A marker has been added to the map.");
	}

	//------------------------------------------------------------------------------------------------
	//! The next cache is there at once.
	protected void OnCacheDestroyed()
	{
		vector place = m_Cache.GetPlace();
		m_iDestroyed++;
		m_Map.Mark("IZ_Destroyed_" + m_iDestroyed, "join", KHAKI, place, "");
		for (int i = 0; i <= 20; i += Math.RandomIntInclusive(1, 5))
		{
			m_aBlasts.Insert(place);
		}

		m_Cache = null;
		if (m_iDestroyed >= m_Settings.m_iCaches)
		{
			WADE_INS_Tools.Tell(TITLE, "All ammo caches have been destroyed!");
			return;
		}

		WADE_INS_Tools.Tell(TITLE, string.Format("%1 / %2 Ammo Caches have been destroyed", m_iDestroyed, m_Settings.m_iCaches));
		HideCache();
	}

	//------------------------------------------------------------------------------------------------
	//! The ammo of a cache goes up over several seconds.
	protected void Explode()
	{
		if (m_aBlasts.IsEmpty())
			return;

		vector place = m_aBlasts[0];
		m_aBlasts.RemoveOrdered(0);
		WADE_INS_Tools.SpawnAt(WADE_IZ_Prefabs.BLAST, place + "0 0.5 0", 0);
	}

	//------------------------------------------------------------------------------------------------
	//! Support
	//------------------------------------------------------------------------------------------------
	bool IsLeader(int player)
	{
		IEntity character = GetGame().GetPlayerManager().GetPlayerControlledEntity(player);
		if (!character || !character.GetPrefabData())
			return false;

		return character.GetPrefabData().GetPrefabName().Contains(m_sLeader);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateHeadquarters(int second)
	{
		if (!m_Headquarters)
			return;

		IEntity vehicle = m_Headquarters.GetVehicle();
		bool ready = vehicle && !m_Headquarters.IsLost() && WADE_IZ_Vehicles.GetSpeed(vehicle) < 0.5;
		if (ready)
		{
			vector exit = WADE_INS_Tools.Ground(vehicle.CoordToParent("-3 0 -5"));
			if (!m_bHeadquartersReady || vector.Distance(exit, m_vHeadquarters) > 1)
			{
				m_vHeadquarters = exit;
				Replication.BumpMe();
			}
		}

		if (ready != m_bHeadquartersReady)
		{
			m_bHeadquartersReady = ready;
			Replication.BumpMe();
		}

		if (vehicle && second % HEADQUARTERS_SECONDS == 1)
			m_Map.Mark("IZ_MHQ_Mark", "flag", GREY, vehicle.GetOrigin(), "MHQ");
	}

	//------------------------------------------------------------------------------------------------
	void AddWreck(IEntity wreck)
	{
		m_aRemains.Insert(wreck);
	}

	//------------------------------------------------------------------------------------------------
	protected void CleanUp()
	{
		foreach (IEntity remains : m_aRemains)
		{
			WADE_INS_Tools.Remove(remains);
		}

		m_aRemains.Clear();
	}

	//------------------------------------------------------------------------------------------------
	override void OnWorldPostProcess(World world)
	{
		super.OnWorldPostProcess(world);
		s_Instance = this;
		if (!SCR_Global.IsEditMode() && Replication.IsServer())
			GetGame().GetCallqueue().CallLater(Tick, TICK_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Tick);

		if (s_Instance == this)
			s_Instance = null;

		super.OnDelete(owner);
	}
}
