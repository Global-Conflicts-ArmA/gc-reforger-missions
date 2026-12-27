//! The garrison's mortar. Its crew fires high explosive at the last places where a Russian soldier actually saw
//! the enemy: never at player positions nobody has reported, and never close to friendly soldiers.
[BaseContainerProps()]
class WADE_CL_MortarPit
{
	[Attribute("{D1FFE458E8AC4BDB}Prefabs/Weapons/Mortars/2B14/Mortar_2B14.et", UIWidgets.ResourceNamePicker, "Mortar.", "et")]
	protected ResourceName m_sTube;

	[Attribute("{98EC9C526AFBA282}Prefabs/Weapons/Ammo/Ammo_Shell_82mm_HE_O832DU.et", UIWidgets.ResourceNamePicker, "High explosive shell for it.", "et")]
	protected ResourceName m_sShell;

	[Attribute("0 0 0", UIWidgets.EditBox, "Place of the mortar in its pit: right, up and forward in meters.")]
	protected vector m_vTubePlace;

	[Attribute("", UIWidgets.EditBox, "Crew: role, right, up, forward in meters, heading in degrees.")]
	protected ref array<string> m_aCrew;

	[Attribute("60", UIWidgets.EditBox, "Shells in the pit.", params: "0 500")]
	protected int m_iShells;

	[Attribute("5", UIWidgets.EditBox, "Rounds in one fire mission.", params: "1 20")]
	protected int m_iRounds;

	[Attribute("100", UIWidgets.EditBox, "Seconds between fire missions.", params: "30 900")]
	protected float m_fInterval;

	[Attribute("35", UIWidgets.EditBox, "Random error of each fire mission in meters.", params: "0 300")]
	protected float m_fScatter;

	[Attribute("240", UIWidgets.EditBox, "Oldest report the crew still fires at, in seconds.", params: "30 3600")]
	protected float m_fMaxAge;

	[Attribute("60", UIWidgets.EditBox, "Hold fire with friendly soldiers this close to the target, in meters.", params: "0 500")]
	protected float m_fSafeDistance;

	[Attribute("150", UIWidgets.EditBox, "Closest target in meters.", params: "80 1000")]
	protected float m_fMinRange;

	protected SCR_AIGroup m_Crew;
	protected IEntity m_Tube;
	protected IEntity m_Gunner;
	protected AIWaypoint m_FireOrder;
	protected FactionKey m_sOwnFaction;
	protected FactionKey m_sEnemyFaction;
	protected vector m_vPlace;
	protected bool m_bFiring;
	protected float m_fFiringSince;
	protected float m_fNextFire = -1;
	protected float m_fNextLook;
	protected int m_iToHand;
	protected int m_iHanded;
	protected ref array<vector> m_aSpots = {};
	protected ref array<float> m_aSpotTimes = {};

	protected static const ResourceName FIRE = "{C524700A27CFECDD}Prefabs/AI/Waypoints/AIWaypoint_ArtillerySupport.et";
	protected static const float LOOK_SECONDS = 5;
	protected static const float SPOT_SIZE = 40;
	protected static const int MAX_SPOTS = 24;
	protected static const int SHELLS_IN_HAND = 3;
	protected static const float TUBE_REACH = 9;

	//------------------------------------------------------------------------------------------------
	//! Brings in the tube and its crew. Called once by the director.
	void Man(notnull WADE_CL_DirectorScript director, notnull IEntity pit, FactionKey ownFaction, FactionKey enemyFaction)
	{
		m_sOwnFaction = ownFaction;
		m_sEnemyFaction = enemyFaction;
		vector transform[4];
		pit.GetWorldTransform(transform);
		transform[3] = m_vTubePlace.Multiply4(transform);
		m_vPlace = transform[3];
		m_Tube = WADE_CL_Tools.Spawn(m_sTube, transform);
		m_Crew = director.SpawnMen(pit, m_aCrew, true);
	}

	//------------------------------------------------------------------------------------------------
	SCR_AIGroup GetCrew()
	{
		return m_Crew;
	}

	//------------------------------------------------------------------------------------------------
	//! Called every couple of seconds. False once the mortar is out of the fight.
	bool Update()
	{
		if (!WADE_CL_Tools.IsAlive(m_Tube) || WADE_CL_Tools.CountLiving(m_Crew) == 0)
			return false;

		float now = WADE_CL_Tools.Now();
		if (now >= m_fNextLook)
		{
			m_fNextLook = now + LOOK_SECONDS;
			CollectReports();
		}

		if (m_bFiring)
		{
			UpdateFire(now - m_fFiringSince);
			return true;
		}

		if (m_aSpots.IsEmpty() || m_iShells <= 0)
			return true;

		// The first report still has to reach the pit. That also gives a platoon time to get off its landing zone.
		if (m_fNextFire < 0)
			m_fNextFire = now + Math.RandomFloat(45, 90);

		if (now >= m_fNextFire)
			TryFire(now);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	// Reports
	//------------------------------------------------------------------------------------------------
	//! Takes over what any friendly group has seen. It is kept here, so it outlives the soldier who saw it.
	protected void CollectReports()
	{
		AIWorld aiWorld = GetGame().GetAIWorld();
		if (!aiWorld)
			return;

		array<AIAgent> agents = {};
		aiWorld.GetAIAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_AIGroup group = SCR_AIGroup.Cast(agent);
			if (!group || !group.GetFaction() || group.GetFaction().GetFactionKey() != m_sOwnFaction)
				continue;

			SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
			if (!utility || !utility.m_Perception)
				continue;

			foreach (SCR_AITargetInfo target : utility.m_Perception.m_aTargets)
			{
				if (!target || !target.m_Faction || target.m_Faction.GetFactionKey() != m_sEnemyFaction)
					continue;

				if (target.m_eCategory == EAITargetInfoCategory.DESTROYED || target.m_eCategory == EAITargetInfoCategory.DISARMED || target.m_vWorldPos == vector.Zero)
					continue;

				Remember(target.m_vWorldPos, target.m_fTimestamp);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps the latest report for each spot, so there is another target when friendlies are on the newest one.
	protected void Remember(vector place, float time)
	{
		int oldest;
		foreach (int i, vector spot : m_aSpots)
		{
			if (vector.DistanceXZ(spot, place) < SPOT_SIZE)
			{
				if (time > m_aSpotTimes[i])
				{
					m_aSpots[i] = place;
					m_aSpotTimes[i] = time;
				}

				return;
			}

			if (m_aSpotTimes[i] < m_aSpotTimes[oldest])
				oldest = i;
		}

		if (m_aSpots.Count() >= MAX_SPOTS)
		{
			if (time <= m_aSpotTimes[oldest])
				return;

			m_aSpots.RemoveOrdered(oldest);
			m_aSpotTimes.RemoveOrdered(oldest);
		}

		m_aSpots.Insert(place);
		m_aSpotTimes.Insert(time);
	}

	//------------------------------------------------------------------------------------------------
	//! Newest report the mortar can hit without friendlies next to it.
	protected bool PickTarget(out vector target)
	{
		PerceptionManager perception = GetGame().GetPerceptionManager();
		if (!perception)
			return false;

		float now = perception.GetTime();
		float newest = m_fMaxAge;
		bool found;
		foreach (int i, vector spot : m_aSpots)
		{
			float age = now - m_aSpotTimes[i];
			if (age > newest || vector.DistanceXZ(spot, m_vPlace) < m_fMinRange || HasFriendlies(spot))
				continue;

			newest = age;
			target = spot;
			found = true;
		}

		return found;
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasFriendlies(vector place)
	{
		array<AIAgent> agents = {};
		GetGame().GetAIWorld().GetAIAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraCharacter soldier = SCR_ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!soldier || soldier.GetFactionKey() != m_sOwnFaction || !WADE_CL_Tools.IsAlive(soldier))
				continue;

			if (vector.DistanceXZ(soldier.GetOrigin(), place) < m_fSafeDistance)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	// Firing
	//------------------------------------------------------------------------------------------------
	protected void TryFire(float now)
	{
		vector spot;
		if (!PickTarget(spot))
			return;

		m_fNextFire = now + 10;
		m_Gunner = FindGunner();
		if (!m_Gunner)
		{
			if (!m_Crew.GetCurrentWaypoint())
				WADE_CL_Tools.Order(m_Crew, WADE_CL_Tools.MOVE, m_vPlace, 3);

			return;
		}

		SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.Cast(m_Tube.FindComponent(SCR_AIVehicleUsageComponent));
		SCR_AIGroupUtilityComponent utility = m_Crew.GetGroupUtilityComponent();
		if (!usage || !utility)
			return;

		m_iHanded = 0;
		m_iToHand = Math.Min(m_iShells, m_iRounds);
		int rounds = m_iToHand;
		HandShells();
		if (m_iHanded == 0)
			return;

		utility.AddUsableVehicle(usage);
		vector target = WADE_CL_Tools.Scatter(spot, m_fScatter);
		WADE_CL_Tools.ClearOrders(m_Crew);
		SCR_AIWaypointArtillerySupport order = SCR_AIWaypointArtillerySupport.Cast(WADE_CL_Tools.SpawnAt(FIRE, target, 0));
		if (!order)
			return;

		order.SetCompletionRadius(5);
		order.SetTargetShotCount(rounds, false);
		order.SetAmmoType(SCR_EAIArtilleryAmmoType.HIGH_EXPLOSIVE, false);
		m_Crew.AddWaypoint(order);
		m_FireOrder = order;
		m_iShells -= rounds;
		m_bFiring = true;
		m_fFiringSince = now;
		m_fNextFire = now + m_fInterval;
		PrintFormat("WADE_CL | Mortar: %1 rounds at %2, range %3 m, %4 shells left", rounds, target, Math.Round(vector.DistanceXZ(target, m_vPlace)), m_iShells);
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity FindGunner()
	{
		array<AIAgent> agents = {};
		m_Crew.GetAgents(agents);
		array<IEntity> living = {};
		foreach (AIAgent agent : agents)
		{
			if (agent && WADE_CL_Tools.IsAlive(agent.GetControlledEntity()))
				living.Insert(agent.GetControlledEntity());
		}

		return WADE_CL_Tools.FindNearest(living, m_vPlace, TUBE_REACH);
	}

	//------------------------------------------------------------------------------------------------
	protected array<IEntity> FindShells(InventoryStorageManagerComponent inventory)
	{
		array<IEntity> shells = {};
		SCR_PrefabNamePredicate filter = new SCR_PrefabNamePredicate();
		filter.prefabName = m_sShell;
		inventory.FindItems(shells, filter, EStoragePurpose.PURPOSE_ANY);
		return shells;
	}

	//------------------------------------------------------------------------------------------------
	//! The gunner fires the shells he has on him, so he gets the next ones as he goes.
	protected void HandShells()
	{
		InventoryStorageManagerComponent inventory = InventoryStorageManagerComponent.Cast(m_Gunner.FindComponent(InventoryStorageManagerComponent));
		if (!inventory)
			return;

		int held = FindShells(inventory).Count();
		while (m_iToHand > 0 && held < SHELLS_IN_HAND)
		{
			if (!inventory.TrySpawnPrefabToStorage(m_sShell, null, -1, EStoragePurpose.PURPOSE_DEPOSIT))
				return;

			held++;
			m_iHanded++;
			m_iToHand--;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateFire(float seconds)
	{
		bool gunner = WADE_CL_Tools.IsAlive(m_Gunner);
		if (gunner)
			HandShells();

		array<AIWaypoint> orders = {};
		m_Crew.GetWaypoints(orders);
		if (gunner && m_FireOrder && orders.Contains(m_FireOrder) && seconds < m_fInterval - 10)
			return;

		// Put unused shells back, then let the crew stand by in the pit.
		int left = m_iToHand;
		if (gunner)
		{
			InventoryStorageManagerComponent inventory = InventoryStorageManagerComponent.Cast(m_Gunner.FindComponent(InventoryStorageManagerComponent));
			foreach (IEntity shell : FindShells(inventory))
			{
				if (inventory.TryDeleteItem(shell))
					left++;
			}
		}

		m_iShells += left;
		m_iToHand = 0;
		m_bFiring = false;
		PrintFormat("WADE_CL | Mortar: fire mission over after %1 s, %2 shells unused, %3 left", Math.Round(seconds), left, m_iShells);
		LeaveTube();
		WADE_CL_Tools.Order(m_Crew, WADE_CL_Tools.MOVE, m_vPlace, 3);
	}

	//------------------------------------------------------------------------------------------------
	//! Between fire missions the crew can use its rifles.
	protected void LeaveTube()
	{
		m_Gunner = null;
		SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.Cast(m_Tube.FindComponent(SCR_AIVehicleUsageComponent));
		SCR_AIGroupUtilityComponent utility = m_Crew.GetGroupUtilityComponent();
		if (!usage || !utility)
			return;

		utility.RemoveUsableVehicle(usage);
		TurretCompartmentSlot seat = usage.GetTurretCompartmentSlot();
		if (!seat)
			return;

		ChimeraCharacter occupant = ChimeraCharacter.Cast(seat.GetOccupant());
		if (occupant && occupant.GetCompartmentAccessComponent())
			occupant.GetCompartmentAccessComponent().GetOutVehicle(EGetOutType.ANIMATED, -1, ECloseDoorAfterActions.INVALID, false);
	}
}
