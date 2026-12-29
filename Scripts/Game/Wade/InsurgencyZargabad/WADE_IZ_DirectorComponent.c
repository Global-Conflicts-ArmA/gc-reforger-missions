[ComponentEditorProps(category: "GC Missions/Wade", description: "Insurgency on Zargabad: the Insurgency mission with Darksidesix's ammo caches, intel, bomb strikes and mobile headquarters.")]
class WADE_IZ_DirectorComponentClass : WADE_INS_DirectorComponentClass
{
}

//! Insurgency on Zargabad: the Insurgency mission plus what is special about the Arma 3 mission by J0K3R and Darksidesix.
//! Everything is decided on the server.
class WADE_IZ_DirectorComponent : WADE_INS_DirectorComponent
{
	static const int RED = 0xFFE60000;
	protected static const int GREY = 0xFF303030;
	protected static const string TITLE = "Insurgency";
	protected static const string CACHES_KEY = "caches"; // Lobby parameters of the squad leader
	protected static const string RESPAWNS_KEY = "respawns";

	protected static const float NEAR_WAKE = 350;
	protected static const float FAR_WAKE = 750;
	protected static const float KEEP = 60; // An awake square counts as this much closer, so squares don't take turns
	protected static const int HEADQUARTERS_SECONDS = 30; // Between two updates of its map marker
	protected static const float WATCHED = 150; // Bodies and wrecks this close to players stay

	[Attribute("", UIWidgets.Object, "Numbers that only this version of the mission has.")]
	protected ref WADE_IZ_Settings m_Extra;

	[Attribute("", UIWidgets.EditBox, "Names of the squares whose insurgents appear at 350 meters. Those of all others appear at 750 meters.")]
	protected ref array<string> m_aNearSquares;

	[Attribute("", UIWidgets.EditBox, "Names of the squares that can have an armored vehicle.")]
	protected ref array<string> m_aArmorSquares;

	[Attribute("", UIWidgets.Object, "Vehicles that are replaced.")]
	protected ref array<ref WADE_IZ_VehicleSet> m_aVehicleSets;

	[Attribute("", UIWidgets.Object, "Service pads.")]
	protected ref array<ref WADE_IZ_PadConfig> m_aPadConfigs;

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

	//! The base, known to every player's game.
	[RplProp()]
	protected vector m_vHome;

	protected ref WADE_INS_Houses m_Houses = new WADE_INS_Houses();
	protected ref WADE_IZ_Strikes m_Strikes;
	protected ref array<WADE_IZ_Square> m_aGrid = {};
	protected ref array<ref WADE_IZ_PoolVehicle> m_aPool = {};
	protected ref array<ref WADE_IZ_Pad> m_aServicePads = {};
	protected ref array<IEntity> m_aRemains = {}; // Bodies and wrecks
	protected ref array<vector> m_aBlasts = {};
	protected WADE_IZ_PoolVehicle m_Headquarters;
	protected int m_iSecond;
	protected int m_iDestroyed;
	protected bool m_bNextCache;

	//------------------------------------------------------------------------------------------------
	static WADE_IZ_DirectorComponent Get()
	{
		return WADE_IZ_DirectorComponent.Cast(WADE_INS_DirectorComponent.GetInstance());
	}

	//------------------------------------------------------------------------------------------------
	WADE_IZ_Settings GetExtraSettings()
	{
		return m_Extra;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Houses GetHouses()
	{
		return m_Houses;
	}

	//------------------------------------------------------------------------------------------------
	vector GetHome()
	{
		return m_vHome;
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
	//! Enough points win, and so does the last ammo cache.
	override bool IsWon()
	{
		return super.IsWon() || (m_bRunning && m_iDestroyed >= m_Extra.m_iCaches);
	}

	//------------------------------------------------------------------------------------------------
	override int CountCaches()
	{
		return m_Extra.m_iCaches;
	}

	//------------------------------------------------------------------------------------------------
	override int CountCachesDestroyed()
	{
		return m_iDestroyed;
	}

	//------------------------------------------------------------------------------------------------
	//! Shows a message to one player.
	static void TellPlayer(int player, string title, string text)
	{
		GC_AdminSession session = GC_AdminSession.GetManager();
		GC_LobbyPlayerController controller = GC_LobbyPlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(player));
		if (session && controller)
			controller.DeliverAdminMessage(session.NextMessageId(), 0, "Mission", GC_EAdminMessageAudience.SELECTED_PLAYERS, text, true, false, true, title);
	}

	//------------------------------------------------------------------------------------------------
	//! Start
	//------------------------------------------------------------------------------------------------
	override protected bool Begin()
	{
		if (!m_Extra || !m_Settings)
		{
			Print("WADE_IZ | Settings missing", LogLevel.ERROR);
			return false;
		}

		ReadChoices();
		if (!super.Begin())
			return false;

		m_vHome = m_vBase;
		Replication.BumpMe();
		m_Strikes = new WADE_IZ_Strikes(this);
		CollectVehicles();
		CollectPads();
		PrintFormat("WADE_IZ | Start: %1 squares, %2 vehicles, %3 pads, %4 caches, %5 respawns", m_aGrid.Count(), m_aPool.Count(), m_aServicePads.Count(), m_Extra.m_iCaches, m_Settings.m_iTickets);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! What the squad leader picked in the briefing.
	protected void ReadChoices()
	{
		GC_LobbyParameterValue caches = GC_LobbyManager.GetManager().GC_ReadParameter(WADE_INS_Tools.PLAYERS, CACHES_KEY);
		if (caches && caches.GetSelectionKey().ToInt() > 0)
			m_Extra.m_iCaches = caches.GetSelectionKey().ToInt();

		GC_LobbyParameterValue respawns = GC_LobbyManager.GetManager().GC_ReadParameter(WADE_INS_Tools.PLAYERS, RESPAWNS_KEY);
		if (respawns && respawns.GetIntValue() > 0)
			m_Settings.m_iTickets = respawns.GetIntValue();
	}

	//------------------------------------------------------------------------------------------------
	//! The towns call this for each of their squares.
	void AddSquare(WADE_IZ_Square square, string name)
	{
		float wake = FAR_WAKE;
		if (m_aNearSquares.Contains(name))
			wake = NEAR_WAKE;

		square.Set(wake, m_aArmorSquares.Contains(name));
		m_aGrid.Insert(square);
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
				m_aServicePads.Insert(new WADE_IZ_Pad(center.GetOrigin(), config.m_vHalf));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Course of the mission
	//------------------------------------------------------------------------------------------------
	override protected void UpdateSecond()
	{
		m_iSecond++;
		WakeSquares();
		super.UpdateSecond();
		if (m_bNextCache)
			HideNextCache();

		foreach (WADE_IZ_PoolVehicle vehicle : m_aPool)
		{
			vehicle.Update(1);
		}

		foreach (WADE_IZ_Pad pad : m_aServicePads)
		{
			pad.Update(1);
		}

		m_Strikes.Update();
		UpdateHeadquarters();
		Explode();
		if (m_iSecond % m_Extra.m_iCleanup == 0)
			CleanUp();
	}

	//------------------------------------------------------------------------------------------------
	//! The truck for the patrol base is one of the vehicles that are replaced here, so the shared motorpool doesn't know it.
	override protected void LoadTrucks()
	{
		if (m_Settings.m_iSandbags <= 0)
			return;

		foreach (WADE_IZ_PoolVehicle entry : m_aPool)
		{
			IEntity vehicle = entry.GetVehicle();
			if (!vehicle || entry.IsLost() || !WADE_INS_Rules.IsRole(vehicle, "PatrolTruck"))
				continue;

			if (!m_aLoaded.Contains(vehicle) && vector.DistanceXZ(vehicle.GetOrigin(), m_vBase) < 150)
				m_aLoaded.Insert(vehicle);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Wakes the squares near the players, the closest first, until there are enough insurgents. The rest sleeps.
	protected void WakeSquares()
	{
		array<WADE_IZ_Square> near = {};
		array<float> distances = {};
		foreach (WADE_IZ_Square square : m_aGrid)
		{
			if (square.IsClear())
				continue;

			square.Measure();
			if (!square.IsNear())
			{
				if (square.IsAwake())
					square.FallAsleep();

				continue;
			}

			float distance = square.GetDistance();
			if (square.IsAwake())
				distance -= KEEP;

			int index = 0;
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
			if (more > 0 && fighters > m_Extra.m_iMostFighters)
			{
				if (candidate.IsAwake())
					candidate.FallAsleep();
			}
			else if (!candidate.IsAwake())
			{
				candidate.WakeUp();
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected void GetSquads(notnull array<WADE_INS_Squad> squads)
	{
		super.GetSquads(squads);
		foreach (WADE_IZ_Square square : m_aGrid)
		{
			square.GetExtras(squads);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Caches and intel
	//------------------------------------------------------------------------------------------------
	override protected WADE_INS_Cache MakeCache(string name, vector spot)
	{
		return new WADE_IZ_Cache(this, name, spot);
	}

	//------------------------------------------------------------------------------------------------
	//! The cache that is in place at the moment.
	WADE_IZ_Cache GetCache()
	{
		foreach (WADE_INS_Cache cache : m_aCaches)
		{
			if (cache.IsOpen())
				return WADE_IZ_Cache.Cast(cache);
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The next cache is there at once, in a square the insurgents still hold. The list of caches is in use while one goes up.
	override void OnCacheDestroyed(WADE_INS_Cache cache)
	{
		m_iDestroyed++;
		super.OnCacheDestroyed(cache);
		for (int i = 0; i <= 20; i += Math.RandomIntInclusive(1, 5))
		{
			m_aBlasts.Insert(cache.GetPlace());
		}

		if (m_iDestroyed >= m_Extra.m_iCaches)
		{
			WADE_INS_Tools.Tell(TITLE, "All ammo caches have been destroyed!");
			return;
		}

		WADE_INS_Tools.Tell(TITLE, string.Format("%1 / %2 ammo caches have been destroyed.", m_iDestroyed, m_Extra.m_iCaches));
		m_bNextCache = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void HideNextCache()
	{
		m_bNextCache = false;
		array<vector> used = {};
		foreach (WADE_INS_Cache cache : m_aCaches)
		{
			used.Insert(cache.GetPlace());
		}

		// Away from the players if there is still a red square like that.
		array<WADE_INS_Square> squares = {};
		CollectSquares(squares, true);
		if (!HideCacheIn(squares, used))
		{
			squares.Clear();
			CollectSquares(squares, false);
			HideCacheIn(squares, used);
		}

		// Nowhere left to hide one, so there is nothing left to find either.
		if (!GetCache())
			m_Extra.m_iCaches = m_iDestroyed;

		ShowPage();
	}

	//------------------------------------------------------------------------------------------------
	protected bool HideCacheIn(notnull array<WADE_INS_Square> squares, notnull array<vector> used)
	{
		vector spot;
		float heading;
		WADE_INS_Square square = FindRoom(squares, used, spot, heading);
		if (!square)
			return false;

		HideCache(square, spot, heading);
		return GetCache() != null;
	}

	//------------------------------------------------------------------------------------------------
	//! Dead insurgents sometimes leave a suitcase.
	override void OnControllableDestroyed(notnull SCR_InstigatorContextData instigatorContextData)
	{
		super.OnControllableDestroyed(instigatorContextData);
		IEntity victim = instigatorContextData.GetVictimEntity();
		if (!m_bRunning || !Replication.IsServer() || !victim)
			return;

		WADE_INS_PersonComponent person = WADE_INS_PersonComponent.Find(victim);
		if (!person || person.GetPerson() != WADE_INS_EPerson.FIGHTER)
			return;

		m_aRemains.Insert(victim);
		if (WADE_INS_Tools.Chance(m_Extra.m_iIntel * 0.01))
			WADE_INS_Tools.SpawnAt(WADE_IZ_Prefabs.SUITCASE, victim.GetOrigin(), Math.RandomFloat(0, 360));
	}

	//------------------------------------------------------------------------------------------------
	void TakeIntel(IEntity suitcase)
	{
		if (!suitcase || suitcase.IsDeleted() || !m_bRunning)
			return;

		WADE_INS_Tools.Remove(suitcase);
		WADE_IZ_Cache cache = GetCache();
		if (!cache)
			return;

		cache.Reveal(0, 0);
		m_Intel.Log("Papers in a suitcase show where an ammo cache could be.");
		WADE_INS_Tools.Tell(TITLE, "New intel received on the location of an ammo cache. A marker has been added to the map.");
	}

	//------------------------------------------------------------------------------------------------
	//! The ammo of a cache goes up over several seconds.
	protected void Explode()
	{
		if (m_aBlasts.IsEmpty())
			return;

		vector place = m_aBlasts[0];
		m_aBlasts.RemoveOrdered(0);
		WADE_INS_Tools.SpawnAt(WADE_INS_Prefabs.BLAST_CACHE, place + "0 0.5 0", 0);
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
	protected void UpdateHeadquarters()
	{
		if (!m_Headquarters)
			return;

		IEntity vehicle = m_Headquarters.GetVehicle();
		bool ready = vehicle && !m_Headquarters.IsLost() && WADE_IZ_Vehicles.GetSpeed(vehicle) < 0.5;
		if (ready)
		{
			vector place = WADE_INS_Tools.Ground(vehicle.CoordToParent("-3 0 -5"));
			if (!m_bHeadquartersReady || vector.Distance(place, m_vHeadquarters) > 1)
			{
				m_vHeadquarters = place;
				Replication.BumpMe();
			}
		}

		if (ready != m_bHeadquartersReady)
		{
			m_bHeadquartersReady = ready;
			Replication.BumpMe();
		}

		if (vehicle && m_iSecond % HEADQUARTERS_SECONDS == 1)
			m_Map.Mark("IZ_MHQ_Mark", "flag", GREY, vehicle.GetOrigin(), "MHQ");
	}

	//------------------------------------------------------------------------------------------------
	void AddRemains(IEntity remains)
	{
		m_aRemains.Insert(remains);
	}

	//------------------------------------------------------------------------------------------------
	//! Bodies near players stay, because the platoon may want to search them or take them along.
	protected void CleanUp()
	{
		for (int i = m_aRemains.Count() - 1; i >= 0; i--)
		{
			IEntity remains = m_aRemains[i];
			if (remains && m_Players.GetDistance(remains.GetOrigin()) < WATCHED)
				continue;

			WADE_INS_Tools.Remove(remains);
			m_aRemains.Remove(i);
		}
	}
}
