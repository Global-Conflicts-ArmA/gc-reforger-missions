//! A squad on its loop.
class WADE_CL_Patrol
{
	string m_sRoute;
	SCR_AIGroup m_Group;
	ref array<vector> m_aPlaces = {};
}

//! A vehicle that drives a road back and forth.
class WADE_CL_RoadPatrol
{
	ref WADE_CL_CrewedVehicle m_Unit;
	ref array<vector> m_aPlaces = {};
	bool m_bBack;
}

//! Something the director still has to bring into the world. One at a time, so the server does not stall.
class WADE_CL_Arrival
{
	string m_sPlace;
	ref WADE_CL_PostType m_Post;
	ref WADE_CL_PatrolRoute m_Route;
	ref WADE_CL_SetVehicle m_Vehicle;
	bool m_bMortar;
}

//! Chalk Line: the Russian defense of Orlovets. When the match starts it picks one of the enemy sets made for the
//! platoon's landing zone and mans its positions, patrols, mortar and vehicles. When the town falls, the patrols
//! come back to retake it and the reserve in Berezino counterattacks. How the battle stands is kept in flags of the
//! mission, which its events read.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Chalk Line enemy director")]
class WADE_CL_DirectorScript : GC_MissionScript
{
	[Attribute("0", UIWidgets.EditBox, "Enemy set to use, counted from 1. Zero picks a random one that fits the landing zone.", params: "0 40")]
	protected int m_iSet;

	[Attribute("20", UIWidgets.EditBox, "Players from which the whole set turns up. Against fewer, some positions stay empty and fewer patrols go out.", params: "1 128")]
	protected float m_fFullStrengthPlayers;

	[Attribute("", UIWidgets.ResourceNamePicker, "Empty AI group of the defenders.", "et")]
	protected ResourceName m_sGroup;

	[Attribute("", UIWidgets.Object, "Jobs and the soldiers for them.")]
	protected ref array<ref WADE_CL_Role> m_aRoles;

	[Attribute("", UIWidgets.Object, "Kinds of positions.")]
	protected ref array<ref WADE_CL_PostType> m_aPostTypes;

	[Attribute("", UIWidgets.Object, "Loops for the patrols.")]
	protected ref array<ref WADE_CL_PatrolRoute> m_aRoutes;

	[Attribute("", UIWidgets.EditBox, "Patrol squads to choose from, each a line of roles.")]
	protected ref array<string> m_aPatrolSquads;

	[Attribute("", UIWidgets.Object, "Enemy sets, one of which is used in each match.")]
	protected ref array<ref WADE_CL_EnemySet> m_aSets;

	[Attribute("", UIWidgets.Object, "The garrison's mortar.")]
	protected ref WADE_CL_MortarPit m_Mortar;

	[Attribute("", UIWidgets.Object, "The reserve that counterattacks after the town is lost.")]
	protected ref WADE_CL_Counterattack m_Counterattack;

	[Attribute("0 0 0", UIWidgets.Coords, "Center of the town.")]
	protected vector m_vTown;

	[Attribute("200", UIWidgets.EditBox, "Distance from the center that still counts as holding the town, in meters.", params: "10 2000")]
	protected float m_fTownRadius;

	[Attribute("240", UIWidgets.EditBox, "Seconds without a living player in the town, during the counterattack, until it is lost.", params: "10 3600")]
	protected float m_fLostSeconds;

	[Attribute("RHS_AFRF", UIWidgets.EditBox, "Faction of the defenders.")]
	protected FactionKey m_sFaction;

	[Attribute("UK", UIWidgets.EditBox, "Faction of the players.")]
	protected FactionKey m_sEnemyFaction;

	[Attribute("lz", UIWidgets.EditBox, "Key of the mission parameter in which the players choose their landing zone.")]
	protected string m_sZoneParameter;

	protected GC_LobbyManager m_Manager;
	protected WADE_CL_EnemySet m_Set;
	protected ref array<ref WADE_CL_Arrival> m_aArrivals = {};
	protected ref array<ref WADE_CL_Patrol> m_aPatrols = {};
	protected ref array<ref WADE_CL_RoadPatrol> m_aRoadPatrols = {};
	protected ref array<ref WADE_CL_CrewedVehicle> m_aVehicles = {};
	protected ref array<SCR_AIGroup> m_aGarrison = {};
	protected ref array<ref WADE_CL_Sentry> m_aSentries = {};
	//! Part of the set that turns up.
	protected float m_fShare = 1;
	protected int m_iSoldiers;
	protected bool m_bMortar;
	protected float m_fNextUpdate;
	protected float m_fEmptySince = -1;

	protected static ref WADE_CL_DirectorScript s_Running;

	//! Mission flags. The first one is called by an event, the others by this script.
	protected static const string TOWN_SEIZED = "town_seized";
	protected static const string ATTACK_STARTED = "attack_started";
	protected static const string ATTACK_BROKEN = "attack_broken";
	protected static const string TOWN_LOST = "town_lost";

	//! Smallest part of a set, against very few players.
	protected static const float SMALLEST_SHARE = 0.5;
	protected static const int TICK_MS = 400;
	protected static const float UPDATE_SECONDS = 2;
	protected static const float HUNT_REACH = 300;
	protected static const float POST_REACH = 25;
	protected static const float PATROL_REACH = 400;

	//------------------------------------------------------------------------------------------------
	static WADE_CL_DirectorScript GetRunning()
	{
		return s_Running;
	}

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return !m_sGroup.IsEmpty() && m_aRoles && !m_aRoles.IsEmpty() && m_aSets && !m_aSets.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || !IsValid())
			return false;

		if (s_Running == this)
			return true;

		s_Running = this;
		m_Manager = manager;
		int index = PickSet(WADE_CL_Tools.ReadChoice(manager, m_sEnemyFaction, m_sZoneParameter));
		m_Set = m_aSets[index];
		int players = GetGame().GetPlayerManager().GetPlayerCount();
		m_fShare = Math.Clamp(players / m_fFullStrengthPlayers, SMALLEST_SHARE, 1);
		PrintFormat("WADE_CL | Enemy set %1: %2, share %3 against %4 players", index + 1, m_Set.m_sName, m_fShare, players);
		PlanArrivals();
		GetGame().GetCallqueue().CallLater(Tick, TICK_MS, true);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! A random set among those made for a landing zone.
	protected int PickSet(string zone)
	{
		if (m_iSet > 0 && m_iSet <= m_aSets.Count())
			return m_iSet - 1;

		array<int> fitting = {};
		foreach (int i, WADE_CL_EnemySet candidate : m_aSets)
		{
			if (candidate.m_sLandingZone.IsEmpty() || candidate.m_sLandingZone == zone)
				fitting.Insert(i);
		}

		if (fitting.IsEmpty())
			return Math.RandomInt(0, m_aSets.Count());

		return fitting.GetRandomElement();
	}

	//------------------------------------------------------------------------------------------------
	protected void CallFlag(string flag)
	{
		if (!m_Manager.GetFlag(flag) && m_Manager.CallFlag(flag))
			PrintFormat("WADE_CL | Flag %1", flag);
	}

	//------------------------------------------------------------------------------------------------
	protected void Stop()
	{
		GetGame().GetCallqueue().Remove(Tick);
		if (s_Running == this)
			s_Running = null;
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager != m_Manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			Stop();
			return;
		}

		if (!m_aArrivals.IsEmpty())
		{
			Arrive(m_aArrivals[0]);
			m_aArrivals.RemoveOrdered(0);
			if (m_aArrivals.IsEmpty())
				PrintFormat("WADE_CL | Defense complete: %1 soldiers, %2 patrols, %3 vehicles", m_iSoldiers, m_aPatrols.Count(), m_aVehicles.Count());
		}

		for (int i = m_aSentries.Count() - 1; i >= 0; i--)
		{
			WADE_CL_Sentry sentry = m_aSentries[i];
			if (!sentry.Update())
				m_aSentries.Remove(i);
		}

		float now = WADE_CL_Tools.Now();
		if (now < m_fNextUpdate)
			return;

		m_fNextUpdate = now + UPDATE_SECONDS;
		array<IEntity> players = {};
		WADE_CL_Tools.CollectPlayers(m_sEnemyFaction, players);
		UpdatePatrols(players);
		UpdateRoadPatrols();
		if (m_bMortar)
			m_bMortar = m_Mortar.Update();

		UpdateCounterattack(players, now);
	}

	//------------------------------------------------------------------------------------------------
	// Manning the set
	//------------------------------------------------------------------------------------------------
	protected void PlanArrivals()
	{
		foreach (WADE_CL_Garrison garrison : m_Set.m_aGarrison)
		{
			WADE_CL_PostType post = FindPost(garrison.m_sType);
			if (!post)
				continue;

			array<string> places = {};
			places.Copy(garrison.m_aPlaces);
			int manned = Math.Ceil(places.Count() * m_fShare);
			while (places.Count() > manned)
			{
				places.Remove(Math.RandomInt(0, places.Count()));
			}

			foreach (string place : places)
			{
				WADE_CL_Arrival position = new WADE_CL_Arrival();
				position.m_sPlace = place;
				position.m_Post = post;
				m_aArrivals.Insert(position);
			}
		}

		if (m_Mortar && !m_Set.m_sMortarPit.IsEmpty())
		{
			WADE_CL_Arrival mortar = new WADE_CL_Arrival();
			mortar.m_sPlace = m_Set.m_sMortarPit;
			mortar.m_bMortar = true;
			m_aArrivals.Insert(mortar);
		}

		if (m_Set.m_aVehicles)
		{
			foreach (WADE_CL_SetVehicle vehicle : m_Set.m_aVehicles)
			{
				WADE_CL_Arrival ride = new WADE_CL_Arrival();
				ride.m_Vehicle = vehicle;
				m_aArrivals.Insert(ride);
			}
		}

		array<string> routes = {};
		routes.Copy(m_Set.m_aPatrols);
		int patrols = Math.Round(m_Set.m_iPatrols * m_fShare);
		for (int i; i < patrols && !routes.IsEmpty(); i++)
		{
			int pick = Math.RandomInt(0, routes.Count());
			WADE_CL_PatrolRoute route = FindRoute(routes[pick]);
			routes.Remove(pick);
			if (!route)
				continue;

			WADE_CL_Arrival patrol = new WADE_CL_Arrival();
			patrol.m_Route = route;
			m_aArrivals.Insert(patrol);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_CL_PostType FindPost(string name)
	{
		foreach (WADE_CL_PostType post : m_aPostTypes)
		{
			if (post.m_sName == name)
				return post;
		}

		PrintFormat("WADE_CL | Unknown kind of position: %1", name, level: LogLevel.ERROR);
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_CL_PatrolRoute FindRoute(string name)
	{
		foreach (WADE_CL_PatrolRoute route : m_aRoutes)
		{
			if (route.m_sName == name)
				return route;
		}

		PrintFormat("WADE_CL | Unknown patrol route: %1", name, level: LogLevel.ERROR);
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! A random soldier for a job.
	ResourceName PickCharacter(string name)
	{
		foreach (WADE_CL_Role role : m_aRoles)
		{
			if (role.m_sName == name)
				return role.m_aCharacters.GetRandomElement();
		}

		PrintFormat("WADE_CL | Unknown role: %1", name, level: LogLevel.ERROR);
		return m_aRoles[0].m_aCharacters.GetRandomElement();
	}

	//------------------------------------------------------------------------------------------------
	protected void Arrive(WADE_CL_Arrival arrival)
	{
		if (arrival.m_Route)
		{
			SendPatrol(arrival.m_Route);
			return;
		}

		if (arrival.m_Vehicle)
		{
			BringVehicle(arrival.m_Vehicle);
			return;
		}

		IEntity place = GetGame().GetWorld().FindEntityByName(arrival.m_sPlace);
		if (!place)
		{
			PrintFormat("WADE_CL | Position %1 not found", arrival.m_sPlace, level: LogLevel.ERROR);
			return;
		}

		if (arrival.m_bMortar)
		{
			m_Mortar.Man(this, place, m_sFaction, m_sEnemyFaction);
			m_iSoldiers += WADE_CL_Tools.CountLiving(m_Mortar.GetCrew());
			m_bMortar = true;
			return;
		}

		ManPost(arrival.m_Post, place);
	}

	//------------------------------------------------------------------------------------------------
	protected void ManPost(WADE_CL_PostType post, IEntity place)
	{
		SCR_AIGroup group = SpawnMen(place, post.m_aSoldiers, post.m_fGuardRadius <= 0);
		if (!group)
			return;

		m_aGarrison.Insert(group);
		if (!post.m_sGun.IsEmpty())
		{
			vector transform[4];
			place.GetWorldTransform(transform);
			transform[3] = post.m_vGunPlace.Multiply4(transform);
			IEntity gun = WADE_CL_Tools.Spawn(post.m_sGun, transform);
			BaseCompartmentSlot seat;
			if (gun)
				seat = WADE_CL_Tools.FindSeat(gun, ECompartmentType.TURRET);

			if (seat && !post.m_sGunner.IsEmpty())
				WADE_CL_Tools.SpawnInSeat(PickCharacter(post.m_sGunner), group, seat);
		}

		// A crew keeps its position. It does not walk off to look into every sound.
		WADE_CL_Tools.LimitReach(group, POST_REACH);
		if (post.m_fGuardRadius > 0)
			WADE_CL_Tools.AddOrder(group, WADE_CL_Tools.DEFEND, place.GetOrigin(), post.m_fGuardRadius);
		else
			HoldSpots(group);

		m_iSoldiers += WADE_CL_Tools.CountLiving(group);
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps everyone in a prepared position on his spot.
	protected void HoldSpots(notnull SCR_AIGroup group)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			WADE_CL_Sentry sentry = WADE_CL_Sentry.Create(agent.GetControlledEntity());
			if (sentry)
				m_aSentries.Insert(sentry);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Spawns soldiers at places measured from an entity: role, right, up, forward in meters, heading in degrees.
	//! With posts, each of them keeps the spot he starts on.
	SCR_AIGroup SpawnMen(notnull IEntity place, array<string> soldiers, bool posts)
	{
		SCR_AIGroup group = WADE_CL_Tools.SpawnGroup(m_sGroup, place.GetOrigin());
		if (!group || !soldiers)
			return group;

		vector transform[4];
		place.GetWorldTransform(transform);
		float heading = WADE_CL_Tools.HeadingOf(transform[2]);
		foreach (string soldier : soldiers)
		{
			array<string> parts = {};
			soldier.Split(" ", parts, true);
			if (parts.Count() != 5)
				continue;

			vector local = Vector(parts[1].ToFloat(), parts[2].ToFloat(), parts[3].ToFloat());
			vector spot = WADE_CL_Tools.Floor(local.Multiply4(transform));
			float sector = heading + parts[4].ToFloat();
			IEntity man = WADE_CL_Tools.SpawnSoldier(PickCharacter(parts[0]), group, spot, sector);
			if (posts)
				WADE_CL_PostBehavior.Assign(man, spot, sector);
		}

		return group;
	}

	//------------------------------------------------------------------------------------------------
	//! Spawns a vehicle whose crew is given as roles.
	WADE_CL_CrewedVehicle SpawnCrewed(string label, ResourceName vehicle, string driver, string gunner, array<string> passengers, vector place, float heading)
	{
		ResourceName driverPrefab;
		if (!driver.IsEmpty())
			driverPrefab = PickCharacter(driver);

		ResourceName gunnerPrefab;
		if (!gunner.IsEmpty())
			gunnerPrefab = PickCharacter(gunner);

		array<ResourceName> riders = {};
		if (passengers)
		{
			foreach (string passenger : passengers)
			{
				riders.Insert(PickCharacter(passenger));
			}
		}

		return WADE_CL_Tools.SpawnVehicle(label, vehicle, m_sGroup, driverPrefab, gunnerPrefab, riders, place, heading);
	}

	//------------------------------------------------------------------------------------------------
	protected void BringVehicle(WADE_CL_SetVehicle vehicle)
	{
		array<vector> places = WADE_CL_Tools.ReadPlaces(vehicle.m_sPlaces);
		if (places.Count() < 2)
			return;

		vector start = places[0];
		vector next = places[1];
		float heading = WADE_CL_Tools.HeadingOf(next - start);
		WADE_CL_CrewedVehicle unit = SpawnCrewed(vehicle.m_sName, vehicle.m_sVehicle, vehicle.m_sDriver, vehicle.m_sGunner, vehicle.m_aPassengers, start, heading);
		if (!unit)
			return;

		m_aVehicles.Insert(unit);
		m_iSoldiers += unit.m_iSoldiers;
		if (!vehicle.m_bDrives)
		{
			WADE_CL_Tools.SetHandBrake(unit.m_Vehicle, true);
			return;
		}

		WADE_CL_RoadPatrol patrol = new WADE_CL_RoadPatrol();
		patrol.m_Unit = unit;
		patrol.m_aPlaces = places;
		m_aRoadPatrols.Insert(patrol);
	}

	//------------------------------------------------------------------------------------------------
	// Patrols
	//------------------------------------------------------------------------------------------------
	//! Puts a squad anywhere on its loop, going either way round.
	protected void SendPatrol(WADE_CL_PatrolRoute route)
	{
		array<vector> places = WADE_CL_Tools.ReadPlaces(route.m_sPlaces);
		if (places.Count() < 3 || m_aPatrolSquads.IsEmpty())
			return;

		WADE_CL_Patrol patrol = new WADE_CL_Patrol();
		patrol.m_sRoute = route.m_sName;
		int first = Math.RandomInt(0, places.Count());
		int step = 1;
		if (Math.RandomInt(0, 2) == 1)
			step = places.Count() - 1;

		for (int i; i < places.Count(); i++)
		{
			patrol.m_aPlaces.Insert(places[(first + i * step) % places.Count()]);
		}

		vector start = patrol.m_aPlaces[0];
		vector ahead = vector.Direction(start, patrol.m_aPlaces[1]);
		ahead[1] = 0;
		ahead.Normalize();
		patrol.m_Group = WADE_CL_Tools.SpawnGroup(m_sGroup, start);
		if (!patrol.m_Group)
			return;

		array<string> roles = {};
		m_aPatrolSquads.GetRandomElement().Split(" ", roles, true);
		foreach (int i, string role : roles)
		{
			vector place = WADE_CL_Tools.Ground(start - ahead * (3 * i));
			WADE_CL_Tools.SpawnSoldier(PickCharacter(role), patrol.m_Group, place, WADE_CL_Tools.HeadingOf(ahead));
		}

		m_iSoldiers += WADE_CL_Tools.CountLiving(patrol.m_Group);
		m_aPatrols.Insert(patrol);
		WADE_CL_Tools.LimitReach(patrol.m_Group, PATROL_REACH);
		WalkLoop(patrol);
		PrintFormat("WADE_CL | Patrol %1 starts at %2", patrol.m_sRoute, start);
	}

	//------------------------------------------------------------------------------------------------
	protected void WalkLoop(WADE_CL_Patrol patrol)
	{
		int count = patrol.m_aPlaces.Count();
		for (int i = 1; i <= count; i++)
		{
			WADE_CL_Tools.AddOrder(patrol.m_Group, WADE_CL_Tools.PATROL, patrol.m_aPlaces[i % count], 10);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Patrols walk their loops until the town is lost. Then they come back and hunt whoever took it.
	protected void UpdatePatrols(notnull array<IEntity> players)
	{
		bool lost = m_Manager.GetFlag(TOWN_SEIZED);
		foreach (WADE_CL_Patrol patrol : m_aPatrols)
		{
			if (WADE_CL_Tools.CountLiving(patrol.m_Group) == 0)
				continue;

			if (lost)
			{
				WADE_CL_Tools.Hunt(patrol.m_Group, players, m_vTown, HUNT_REACH);
				continue;
			}

			if (!patrol.m_Group.GetCurrentWaypoint() && !WADE_CL_Tools.IsInCombat(patrol.m_Group))
				WalkLoop(patrol);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateRoadPatrols()
	{
		foreach (WADE_CL_RoadPatrol patrol : m_aRoadPatrols)
		{
			WADE_CL_CrewedVehicle unit = patrol.m_Unit;
			if (!unit.CanDrive() || unit.m_Driver.GetCurrentWaypoint() || WADE_CL_Tools.IsInCombat(unit.m_Driver) || WADE_CL_Tools.IsInCombat(unit.m_Gunner))
				continue;

			int count = patrol.m_aPlaces.Count();
			for (int i = 1; i < count; i++)
			{
				int index = i;
				if (patrol.m_bBack)
					index = count - 1 - i;

				WADE_CL_Tools.AddOrder(unit.m_Driver, WADE_CL_Tools.MOVE, patrol.m_aPlaces[index], 12);
			}

			patrol.m_bBack = !patrol.m_bBack;
		}
	}

	//------------------------------------------------------------------------------------------------
	// Counterattack
	//------------------------------------------------------------------------------------------------
	protected void UpdateCounterattack(notnull array<IEntity> players, float now)
	{
		if (!m_Counterattack || !m_Manager.GetFlag(TOWN_SEIZED))
			return;

		m_Counterattack.Launch(this);
		m_Counterattack.Update(players, m_vTown);
		WADE_CL_EAttackState state = m_Counterattack.GetState();
		if (state == WADE_CL_EAttackState.BROKEN)
		{
			CallFlag(ATTACK_BROKEN);
			return;
		}

		if (state != WADE_CL_EAttackState.ATTACKING)
			return;

		CallFlag(ATTACK_STARTED);
		if (WADE_CL_Tools.CountNear(players, m_vTown, m_fTownRadius) > 0)
		{
			m_fEmptySince = -1;
			return;
		}

		if (m_fEmptySince < 0)
			m_fEmptySince = now;

		if (now - m_fEmptySince > m_fLostSeconds)
			CallFlag(TOWN_LOST);
	}

	//------------------------------------------------------------------------------------------------
	//! One line for the log and for testing.
	string Describe()
	{
		int patrols;
		foreach (WADE_CL_Patrol patrol : m_aPatrols)
		{
			patrols += WADE_CL_Tools.CountLiving(patrol.m_Group);
		}

		int garrison;
		foreach (SCR_AIGroup group : m_aGarrison)
		{
			garrison += WADE_CL_Tools.CountLiving(group);
		}

		int reserve;
		foreach (WADE_CL_CrewedVehicle unit : m_Counterattack.GetColumn())
		{
			reserve += unit.CountLiving();
		}

		return string.Format("set %1, garrison %2, patrols %3, reserve %4 (%5)", m_Set.m_sName, garrison, patrols, reserve, typename.EnumToString(WADE_CL_EAttackState, m_Counterattack.GetState()));
	}
}
