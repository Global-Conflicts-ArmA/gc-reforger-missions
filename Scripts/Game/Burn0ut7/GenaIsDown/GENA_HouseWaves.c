//! Server only. Sends a squad against the crew's house every few minutes while it is running.
class GENA_HouseWaves
{
	protected static const ResourceName SEARCH_WAYPOINT = "{B3E7B8DC2BAB8ACC}Prefabs/AI/Waypoints/AIWaypoint_SearchAndDestroy.et";
	protected static const ResourceName DEFEND_WAYPOINT = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";
	protected static const float SHORTEST_PAUSE = 180;
	protected static const float LONGEST_PAUSE = 300;
	//! Attackers never appear closer than this to a player.
	protected static const float SAFE_DISTANCE = 120;
	//! The next squad waits while more attackers than this are still alive.
	protected static const int MOST_ALIVE = 10;
	//! Seconds until the next try when a squad had to wait.
	protected static const float RETRY = 30;

	protected ref array<ResourceName> m_aSquads;
	protected ref array<vector> m_aPlaces;
	protected ref array<AIGroup> m_aSent = {};
	protected vector m_vHouse;
	protected int m_iCount;
	protected int m_iLastPlace = -1;
	protected bool m_bRunning;
	//! Every squad gets the same two waypoints.
	protected AIWaypoint m_Search;
	protected AIWaypoint m_Defend;

	//------------------------------------------------------------------------------------------------
	void GENA_HouseWaves(notnull array<ResourceName> squads, notnull array<vector> places, vector house)
	{
		m_aSquads = squads;
		m_aPlaces = places;
		m_vHouse = house;
		m_Search = SpawnWaypoint(SEARCH_WAYPOINT, 25);
		m_Defend = SpawnWaypoint(DEFEND_WAYPOINT, 40);
	}

	//------------------------------------------------------------------------------------------------
	//! Squads that are already on their way stay, and still count when it starts again.
	void SetRunning(bool run)
	{
		if (run == m_bRunning)
			return;

		m_bRunning = run;
		if (run)
			Wait(ChoosePause());
		else
			GetGame().GetCallqueue().Remove(TrySend);
	}

	//------------------------------------------------------------------------------------------------
	void ~GENA_HouseWaves()
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(TrySend);
	}

	//------------------------------------------------------------------------------------------------
	//! One single call. The next one is only ordered when this one has been dealt with.
	protected void Wait(float seconds)
	{
		if (m_aSquads.IsEmpty())
			return;

		GetGame().GetCallqueue().CallLater(TrySend, seconds * 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected void TrySend()
	{
		int place = -1;
		if (CountAlive() <= MOST_ALIVE)
			place = ChoosePlace();

		if (place < 0)
		{
			Wait(RETRY);
			return;
		}

		m_iLastPlace = place;
		Send(m_aPlaces[place]);
		Wait(ChoosePause());
	}

	//------------------------------------------------------------------------------------------------
	protected float ChoosePause()
	{
		return Math.RandomFloat(SHORTEST_PAUSE, LONGEST_PAUSE);
	}

	//------------------------------------------------------------------------------------------------
	protected int CountAlive()
	{
		int alive;
		foreach (AIGroup group : m_aSent)
		{
			if (group)
				alive += group.GetAgentsCount();
		}

		return alive;
	}

	//------------------------------------------------------------------------------------------------
	//! \return Index of a random place away from every player and from the last squad's place, or -1.
	protected int ChoosePlace()
	{
		array<int> free = {};
		foreach (int i, vector place : m_aPlaces)
		{
			if (i != m_iLastPlace && IsFree(place))
				free.Insert(i);
		}

		if (free.IsEmpty())
			return -1;

		return free.GetRandomElement();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsFree(vector place)
	{
		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int player : players)
		{
			IEntity character = GetGame().GetPlayerManager().GetPlayerControlledEntity(player);
			if (character && vector.DistanceXZ(character.GetOrigin(), place) < SAFE_DISTANCE)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Send(vector place)
	{
		AIGroup group = AIGroup.Cast(Spawn(m_aSquads.GetRandomElement(), place));
		if (!group)
			return;

		if (m_Search)
			group.AddWaypoint(m_Search);
		if (m_Defend)
			group.AddWaypoint(m_Defend);

		m_aSent.Insert(group);
		m_iCount++;
		PrintFormat("GENA | attack %1 on the house from %2", m_iCount, place);
	}

	//------------------------------------------------------------------------------------------------
	protected AIWaypoint SpawnWaypoint(ResourceName prefab, float radius)
	{
		AIWaypoint waypoint = AIWaypoint.Cast(Spawn(prefab, m_vHouse));
		if (waypoint)
			waypoint.SetCompletionRadius(radius);

		return waypoint;
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity Spawn(ResourceName prefab, vector place)
	{
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		place[1] = GetGame().GetWorld().GetSurfaceY(place[0], place[2]);
		params.Transform[3] = place;
		return GetGame().SpawnEntityPrefab(Resource.Load(prefab), GetGame().GetWorld(), params);
	}
}
