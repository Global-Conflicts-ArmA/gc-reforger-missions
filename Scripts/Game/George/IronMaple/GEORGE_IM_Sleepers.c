//! A garrison or a patrol that is only brought into the world while players are near.
//! Until then it exists as a place, and it still counts as part of the enemy force.
class GEORGE_IM_Sleeper
{
	//! What has to be brought in to wake it.
	ref array<ref GEORGE_IM_Arrival> m_aPosts = {};
	//! Everyone who was brought in.
	ref array<SCR_AIGroup> m_aGroups = {};
	//! Middle of the garrison. A patrol knows its own place.
	vector m_vPlace;
	//! Null for a garrison.
	GEORGE_IM_CompanyPatrol m_Patrol;
	int m_iStrength;
	bool m_bAwake;
	float m_fAloneSince = -1;

	//------------------------------------------------------------------------------------------------
	void Add(notnull GEORGE_IM_Arrival post, int strength)
	{
		post.m_Sleeper = this;
		m_aPosts.Insert(post);
		m_iStrength += strength;
	}

	//------------------------------------------------------------------------------------------------
	vector GetPlace()
	{
		if (m_Patrol)
			return m_Patrol.GetPlace();

		return m_vPlace;
	}

	//------------------------------------------------------------------------------------------------
	//! Only a garrison or patrol without any losses that is not fighting may vanish again.
	bool IsUntouched()
	{
		if (m_Patrol && !m_Patrol.IsOnPatrol(m_aPosts[0].m_bMounted))
			return false;

		int living;
		foreach (SCR_AIGroup group : m_aGroups)
		{
			if (GEORGE_IM_Tools.IsInCombat(group))
				return false;

			living += GEORGE_IM_Tools.CountLiving(group);
		}

		return living == m_iStrength;
	}
}

//! Decides when players are near enough to bring somebody in, without them seeing it happen.
class GEORGE_IM_Watch
{
	//! From this much farther out they are brought in as soon as nobody has a clear view.
	static const float HIDDEN_EXTRA = 250;
	//! They vanish again when all players are this much farther away.
	static const float LEAVE_EXTRA = 600;
	//! A patrol nobody has seen yet does not come nearer than this.
	static const float KEEP_AWAY = 400;
	//! A patrol is never brought in nearer than this to a player.
	static const float TOO_NEAR = 300;
	protected static const float EYE_HEIGHT = 1.7;
	protected static const float GARRISON_SPREAD = 90;

	//------------------------------------------------------------------------------------------------
	static bool ShouldWake(vector place, bool garrison, float distance, notnull array<IEntity> players)
	{
		array<IEntity> watchers = {};
		foreach (IEntity player : players)
		{
			float away = vector.DistanceXZ(player.GetOrigin(), place);
			if (away < distance)
				return true;

			if (away < distance + HIDDEN_EXTRA)
				watchers.Insert(player);
		}

		if (watchers.IsEmpty())
			return false;

		foreach (IEntity watcher : watchers)
		{
			if (CanSee(watcher, place))
				return false;

			if (!garrison)
				continue;

			if (CanSee(watcher, GEORGE_IM_Tools.Ground(place + Vector(GARRISON_SPREAD, 0, 0))) || CanSee(watcher, GEORGE_IM_Tools.Ground(place - Vector(GARRISON_SPREAD, 0, 0))))
				return false;

			if (CanSee(watcher, GEORGE_IM_Tools.Ground(place + Vector(0, 0, GARRISON_SPREAD))) || CanSee(watcher, GEORGE_IM_Tools.Ground(place - Vector(0, 0, GARRISON_SPREAD))))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool CanSee(notnull IEntity player, vector place)
	{
		TraceParam trace = new TraceParam();
		trace.Start = player.GetOrigin() + Vector(0, EYE_HEIGHT, 0);
		trace.End = place + Vector(0, EYE_HEIGHT, 0);
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		array<IEntity> ignored = {player};
		IEntity vehicle = CompartmentAccessComponent.GetVehicleIn(player);
		if (vehicle)
			ignored.Insert(vehicle);

		trace.ExcludeArray = ignored;
		return GetGame().GetWorld().TraceMove(trace, null) >= 1;
	}
}
