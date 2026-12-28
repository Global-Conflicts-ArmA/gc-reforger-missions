//! A place where people live. They stroll along its streets, alone or in small groups.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class WADE_CL_CivilianPlace
{
	[Attribute("", UIWidgets.EditBox, "Name for the log.")]
	string m_sName;

	[Attribute("0 0 0", UIWidgets.Coords, "Center of the place.")]
	vector m_vCenter;

	[Attribute("150", UIWidgets.EditBox, "Distance from the center in which people walk around, in meters.", params: "20 1000")]
	float m_fRadius;

	[Attribute("3", UIWidgets.EditBox, "How many walk alone or in pairs.", params: "0 20")]
	int m_iPairs;

	[Attribute("2", UIWidgets.EditBox, "How many walk in groups of two or three.", params: "0 20")]
	int m_iGroups;

	//! Points on the edges of its streets.
	ref array<vector> m_aStreets = {};
	//! Where people stroll to.
	ref array<AIWaypoint> m_aStrolls = {};
}

//! A few people who keep together.
class WADE_CL_CivilianGroup
{
	SCR_AIGroup m_Group;
	WADE_CL_CivilianPlace m_Place;
	//! When they start to run, negative while they stay.
	float m_fRunAt = -1;
	bool m_bRunning;
}

//! Somebody who still has to be brought into the world. One group at a time, so the server does not stall.
class WADE_CL_CivilianArrival
{
	WADE_CL_CivilianPlace m_Place;
	int m_iPeople;
}

//! Chalk Line: people on foot in the towns and cars on the road. When the platoon gets close to Orlovets, or close
//! enough that the people there hear it shoot, all of them run for the next town, on the road that leads away from
//! the platoon. No more cars come through after that.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Chalk Line civilians")]
class WADE_CL_CivilianScript : GC_MissionScript
{
	[Attribute("", UIWidgets.Object, "The town that is fought over. Its people leave.")]
	protected ref WADE_CL_CivilianPlace m_Town;

	[Attribute("", UIWidgets.Object, "Other places with people. They stay.")]
	protected ref array<ref WADE_CL_CivilianPlace> m_aOtherPlaces;

	[Attribute("", UIWidgets.Object, "Roads from the middle of the town to the next one. Everybody takes the same one.")]
	protected ref array<ref WADE_CL_CivilianRoad> m_aWaysOut;

	[Attribute("450", UIWidgets.EditBox, "People leave when a player is this close to the center of the town, in meters.", params: "0 3000")]
	protected float m_fNear;

	[Attribute("1200", UIWidgets.EditBox, "From this distance on they leave as soon as they hear shooting, in meters.", params: "0 3000")]
	protected float m_fShooting;

	[Attribute("20", UIWidgets.EditBox, "Longest time until somebody starts to run, in seconds.", params: "0 600")]
	protected float m_fHesitate;

	[Attribute("500", UIWidgets.EditBox, "Whoever is this far from the town, in meters, and out of the players' sight is taken out of the world.", params: "100 5000")]
	protected float m_fGone;

	[Attribute("300", UIWidgets.EditBox, "Nobody appears or disappears while a player is closer than this, in meters.", params: "0 3000")]
	protected float m_fUnseen;

	[Attribute("", UIWidgets.Object, "Cars on the road.")]
	protected ref WADE_CL_CivilianTraffic m_Traffic;

	[Attribute("", UIWidgets.ResourceNamePicker, "People, picked at random.", "et")]
	protected ref array<ResourceName> m_aPeople;

	[Attribute("{DF688F0BC937BFC7}Prefabs/Groups/CIV/Group_CIV_Base.et", UIWidgets.ResourceNamePicker, "Empty civilian AI group.", "et")]
	protected ResourceName m_sGroup;

	[Attribute("UK", UIWidgets.EditBox, "Faction of the players.")]
	protected FactionKey m_sPlayers;

	protected GC_LobbyManager m_Manager;
	protected ref array<ref WADE_CL_CivilianArrival> m_aArrivals = {};
	protected ref array<ref WADE_CL_CivilianGroup> m_aGroups = {};
	//! The way out of town, once along each side of the road.
	protected ref array<ref array<AIWaypoint>> m_aLanes = {};
	protected bool m_bLeaving;

	protected static ref WADE_CL_CivilianScript s_Running;

	protected static const int TICK_MS = 1000;
	protected static const int STROLL_PLACES = 6;
	protected static const float STROLL_REACH = 6;
	//! Chance per second that somebody who has arrived strolls on.
	protected static const float STROLL_CHANCE = 0.08;
	protected static const float STREET_STEP = 15;
	//! Meters from the middle of the road to the people who run along it.
	protected static const float LANE = 3.5;
	protected static const float LANE_REACH = 8;
	//! Meters from the middle of a street to the people who stroll along it, so the cars get past them.
	protected static const float STREET_EDGE = 4.5;
	//! Height above the ground that has to be free where somebody appears, so nobody starts out on a roof.
	protected static const float ROOM = 6;
	protected static const int ROOM_TRIES = 6;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return m_Town && m_aWaysOut && !m_aWaysOut.IsEmpty() && m_aPeople && !m_aPeople.IsEmpty() && !m_sGroup.IsEmpty() && (!m_Traffic || m_Traffic.IsValid());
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
		Settle(m_Town);
		if (m_aOtherPlaces)
		{
			foreach (WADE_CL_CivilianPlace place : m_aOtherPlaces)
			{
				Settle(place);
			}
		}

		if (m_Traffic)
			m_Traffic.Open();

		GetGame().GetCallqueue().CallLater(Tick, TICK_MS, true);
		PrintFormat("WADE_CL | %1 groups of civilians on their way", m_aArrivals.Count());
		return true;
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

		float now = WADE_CL_Tools.Now();
		array<IEntity> players = {};
		WADE_CL_Tools.CollectPlayers(m_sPlayers, players);
		if (!m_aArrivals.IsEmpty())
		{
			Arrive(m_aArrivals[0]);
			m_aArrivals.RemoveOrdered(0);
		}

		if (!m_bLeaving && IsFightClose(players))
			Leave(players, now);

		for (int i = m_aGroups.Count() - 1; i >= 0; i--)
		{
			if (!UpdateGroup(m_aGroups[i], players, now))
				m_aGroups.Remove(i);
		}

		if (m_Traffic)
			m_Traffic.Update(this, players, now);
	}

	//------------------------------------------------------------------------------------------------
	//! True where no player is close enough to see somebody appear or disappear.
	bool IsUnseen(vector place, notnull array<IEntity> players)
	{
		return WADE_CL_Tools.CountNear(players, place, m_fUnseen) == 0;
	}

	//------------------------------------------------------------------------------------------------
	ResourceName PickPerson()
	{
		return m_aPeople.GetRandomElement();
	}

	//------------------------------------------------------------------------------------------------
	SCR_AIGroup SpawnGroup(vector place)
	{
		return WADE_CL_Tools.SpawnGroup(m_sGroup, place);
	}

	//------------------------------------------------------------------------------------------------
	// Everyday life
	//------------------------------------------------------------------------------------------------
	//! Finds the streets of a place and plans its people.
	protected void Settle(notnull WADE_CL_CivilianPlace place)
	{
		FindStreets(place);
		if (place.m_aStreets.IsEmpty())
		{
			PrintFormat("WADE_CL | No streets in %1", place.m_sName, level: LogLevel.WARNING);
			return;
		}

		place.m_aStrolls.Clear();
		for (int i = 0; i < STROLL_PLACES; i++)
		{
			AIWaypoint stroll = AIWaypoint.Cast(WADE_CL_Tools.SpawnAt(WADE_CL_Tools.PATROL, WADE_CL_Tools.Ground(place.m_aStreets.GetRandomElement()), 0));
			if (!stroll)
				continue;

			stroll.SetCompletionRadius(STROLL_REACH);
			place.m_aStrolls.Insert(stroll);
		}

		for (int i = 0; i < place.m_iPairs + place.m_iGroups; i++)
		{
			WADE_CL_CivilianArrival arrival = new WADE_CL_CivilianArrival();
			arrival.m_Place = place;
			arrival.m_iPeople = Math.RandomIntInclusive(1, 2);
			if (i >= place.m_iPairs)
				arrival.m_iPeople++;

			m_aArrivals.Insert(arrival);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void FindStreets(notnull WADE_CL_CivilianPlace place)
	{
		place.m_aStreets.Clear();
		ChimeraAIWorld world = ChimeraAIWorld.Cast(GetGame().GetAIWorld());
		if (!world || !world.GetRoadNetworkManager())
			return;

		vector corner = Vector(place.m_fRadius, 1000, place.m_fRadius);
		array<BaseRoad> roads = {};
		world.GetRoadNetworkManager().GetRoadsInAABB(place.m_vCenter - corner, place.m_vCenter + corner, roads);
		foreach (BaseRoad road : roads)
		{
			array<vector> points = {};
			road.GetPoints(points);
			vector last = vector.Zero;
			int end = points.Count() - 1;
			foreach (int i, vector point : points)
			{
				if (end < 1 || vector.DistanceXZ(point, place.m_vCenter) > place.m_fRadius || vector.DistanceXZ(point, last) < STREET_STEP)
					continue;

				vector ahead = Level(points[Math.Min(i + 1, end)] - points[Math.Max(i - 1, 0)]);
				float side = STREET_EDGE;
				if (Math.RandomFloat01() < 0.5)
					side = -side;

				place.m_aStreets.Insert(point + Vector(ahead[2], 0, -ahead[0]) * side);
				last = point;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Arrive(notnull WADE_CL_CivilianArrival arrival)
	{
		vector street = arrival.m_Place.m_aStreets.GetRandomElement();
		WADE_CL_CivilianGroup people = new WADE_CL_CivilianGroup();
		people.m_Place = arrival.m_Place;
		people.m_Group = SpawnGroup(WADE_CL_Tools.Ground(street));
		if (!people.m_Group)
			return;

		for (int i = 0; i < arrival.m_iPeople; i++)
		{
			WADE_CL_Tools.SpawnSoldier(PickPerson(), people.m_Group, FindRoom(street), Math.RandomFloat(0, 360));
		}

		m_aGroups.Insert(people);
	}

	//------------------------------------------------------------------------------------------------
	//! A place on the ground close to a point of the street, with nothing above it.
	protected vector FindRoom(vector street)
	{
		for (int i = 0; i < ROOM_TRIES; i++)
		{
			vector clear;
			if (!SCR_WorldTools.FindEmptyTerrainPosition(clear, WADE_CL_Tools.Scatter(street, 4), 5, 0.6, 2))
				continue;

			clear = WADE_CL_Tools.Ground(clear);
			TraceParam trace = new TraceParam();
			trace.Start = clear + Vector(0, ROOM, 0);
			trace.End = clear + "0 0.3 0";
			trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
			trace.LayerMask = EPhysicsLayerPresets.Projectile;
			if (GetGame().GetWorld().TraceMove(trace, null) >= 1)
				return clear;
		}

		return WADE_CL_Tools.Ground(street);
	}

	//------------------------------------------------------------------------------------------------
	//! False once a group needs no more care.
	protected bool UpdateGroup(notnull WADE_CL_CivilianGroup people, notnull array<IEntity> players, float now)
	{
		if (WADE_CL_Tools.CountLiving(people.m_Group) == 0)
			return false;

		if (people.m_bRunning)
		{
			TakeAway(people.m_Group, players);
			return true;
		}

		if (m_bLeaving && people.m_Place == m_Town)
		{
			if (people.m_fRunAt < 0)
				people.m_fRunAt = now + Math.RandomFloat(0, m_fHesitate);

			if (now >= people.m_fRunAt)
				RunAway(people);

			return true;
		}

		if (!people.m_Group.GetCurrentWaypoint() && !people.m_Place.m_aStrolls.IsEmpty() && Math.RandomFloat01() < STROLL_CHANCE)
			people.m_Group.AddWaypoint(people.m_Place.m_aStrolls.GetRandomElement());

		return true;
	}

	//------------------------------------------------------------------------------------------------
	// Getting out of the way
	//------------------------------------------------------------------------------------------------
	protected bool IsFightClose(notnull array<IEntity> players)
	{
		if (WADE_CL_Tools.CountNear(players, m_Town.m_vCenter, m_fNear) > 0)
			return true;

		return WADE_CL_Tools.CountNear(players, m_Town.m_vCenter, m_fShooting) > 0 && IsShootingHeard();
	}

	//------------------------------------------------------------------------------------------------
	//! True when somebody in the town is worried by what he hears. A single shot far away is not enough for that.
	protected bool IsShootingHeard()
	{
		foreach (WADE_CL_CivilianGroup people : m_aGroups)
		{
			if (people.m_Place != m_Town || !people.m_Group)
				continue;

			array<AIAgent> agents = {};
			people.m_Group.GetAgents(agents);
			foreach (AIAgent agent : agents)
			{
				SCR_AIUtilityComponent utility = SCR_AIUtilityComponent.Cast(agent.FindComponent(SCR_AIUtilityComponent));
				if (utility && utility.m_ThreatSystem && utility.m_ThreatSystem.GetState() != EAIThreatState.SAFE)
					return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void Leave(notnull array<IEntity> players, float now)
	{
		m_bLeaving = true;
		if (m_Traffic)
			m_Traffic.Close();

		WADE_CL_CivilianRoad way = PickWayOut(players);
		array<vector> places = WADE_CL_Tools.ReadPlaces(way.m_sPlaces);
		MarkLane(places, LANE);
		MarkLane(places, -LANE);
		PrintFormat("WADE_CL | The people of %1 leave: %2", m_Town.m_sName, way.m_sName);
	}

	//------------------------------------------------------------------------------------------------
	//! The road that leads away from the nearest player.
	protected WADE_CL_CivilianRoad PickWayOut(notnull array<IEntity> players)
	{
		WADE_CL_CivilianRoad best = m_aWaysOut[0];
		IEntity nearest = WADE_CL_Tools.FindNearest(players, m_Town.m_vCenter, m_fShooting);
		if (!nearest)
			return best;

		vector danger = Level(nearest.GetOrigin() - m_Town.m_vCenter);
		float least = 2;
		foreach (WADE_CL_CivilianRoad way : m_aWaysOut)
		{
			array<vector> places = WADE_CL_Tools.ReadPlaces(way.m_sPlaces);
			if (places.Count() < 2)
				continue;

			float toward = vector.Dot(Level(places[places.Count() - 1] - m_Town.m_vCenter), danger);
			if (toward >= least)
				continue;

			least = toward;
			best = way;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected vector Level(vector direction)
	{
		direction[1] = 0;
		return direction.Normalized();
	}

	//------------------------------------------------------------------------------------------------
	//! Lays the way out along one side of the road, so cars and people do not get in each other's way.
	protected void MarkLane(notnull array<vector> places, float side)
	{
		array<AIWaypoint> lane = {};
		int last = places.Count() - 1;
		foreach (int i, vector place : places)
		{
			vector ahead = Level(places[Math.Min(i + 1, last)] - places[Math.Max(i - 1, 0)]);
			vector beside = WADE_CL_Tools.Ground(place + Vector(ahead[2], 0, -ahead[0]) * side);
			AIWaypoint order = AIWaypoint.Cast(WADE_CL_Tools.SpawnAt(WADE_CL_Tools.MOVE_ANYWAY, beside, 0));
			if (!order)
				continue;

			order.SetCompletionRadius(LANE_REACH);
			lane.Insert(order);
		}

		m_aLanes.Insert(lane);
	}

	//------------------------------------------------------------------------------------------------
	//! Sends a group down the road from wherever it is.
	protected void RunAway(notnull WADE_CL_CivilianGroup people)
	{
		people.m_bRunning = true;
		array<AIWaypoint> strolls = {};
		people.m_Group.GetWaypoints(strolls);
		foreach (AIWaypoint stroll : strolls)
		{
			people.m_Group.RemoveWaypoint(stroll);
		}

		array<AIWaypoint> lane = m_aLanes[Math.RandomInt(0, m_aLanes.Count())];
		vector start = WADE_CL_Tools.GetPlaceOf(people.m_Group);
		int nearest;
		float shortest = float.MAX;
		foreach (int i, AIWaypoint order : lane)
		{
			float distance = vector.DistanceXZ(order.GetOrigin(), start);
			if (distance >= shortest)
				continue;

			shortest = distance;
			nearest = i;
		}

		for (int i = nearest + 1; i < lane.Count(); i++)
		{
			people.m_Group.AddWaypoint(lane[i]);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Removes those who are far enough from the town and out of sight.
	protected void TakeAway(notnull SCR_AIGroup group, notnull array<IEntity> players)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			IEntity person = agent.GetControlledEntity();
			if (person && vector.DistanceXZ(person.GetOrigin(), m_Town.m_vCenter) > m_fGone && IsUnseen(person.GetOrigin(), players))
				SCR_EntityHelper.DeleteEntityAndChildren(person);
		}
	}
}
