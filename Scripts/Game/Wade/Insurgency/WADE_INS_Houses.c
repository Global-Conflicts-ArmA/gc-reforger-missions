//! Insurgency: finds rooms on the ground floor of the houses in an area.
class WADE_INS_Houses
{
	protected static const int HOUSES = 14;
	protected static const int TRIES = 40;
	protected static const float ROOM = 0.8; // Free space to every side

	protected ref array<IEntity> m_aFound = {};

	//------------------------------------------------------------------------------------------------
	protected bool Collect(IEntity entity)
	{
		if (!SCR_DestructibleBuildingEntity.Cast(entity) || !entity.GetPrefabData())
			return true;

		string name = entity.GetPrefabData().GetPrefabName();
		name.ToLower();
		// Only the houses with an inside, and no places of worship.
		if (name.Contains("_full") && !name.Contains("mosque") && !name.Contains("minaret"))
			m_aFound.Insert(entity);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \param[out] spot free floor in a room
	//! \param[out] heading of the house
	bool FindRoom(vector center, float radius, out vector spot, out float heading)
	{
		m_aFound.Clear();
		GetGame().GetWorld().QueryEntitiesBySphere(center, radius, Collect, null, EQueryEntitiesFlags.STATIC);
		for (int i = 0; i < HOUSES && !m_aFound.IsEmpty(); i++)
		{
			int pick = m_aFound.GetRandomIndex();
			IEntity house = m_aFound[pick];
			m_aFound.Remove(pick);
			if (!FindFloor(house, spot))
				continue;

			heading = house.GetYawPitchRoll()[0];
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindFloor(IEntity house, out vector spot)
	{
		vector low, high;
		house.GetBounds(low, high);
		for (int i = 0; i < TRIES; i++)
		{
			vector local = Vector(Math.RandomFloat(low[0], high[0]) * 0.85, 0, Math.RandomFloat(low[2], high[2]) * 0.85);
			vector start = house.CoordToParent(local);
			start[1] = GetGame().GetWorld().GetSurfaceY(start[0], start[2]) + 1.3;

			// A floor below and a roof above, both part of this house.
			float down = Measure(start, start - "0 2 0", house);
			float up = Measure(start, start + "0 5 0", house);
			if (down < 0.5 || down >= 2 || up < 0.7 || up >= 5)
				continue;

			vector floor = start - Vector(0, down, 0);
			if (!IsFree(floor + "0 0.4 0") || !IsFree(floor + "0 1.2 0"))
				continue;

			spot = floor;
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Distance to the house along a line, or the whole length if it isn't in the way.
	protected float Measure(vector from, vector to, IEntity house)
	{
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = to;
		trace.Flags = TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		float share = GetGame().GetWorld().TraceMove(trace, null);
		float length = vector.Distance(from, to);
		if (share < 1 && (!trace.TraceEnt || trace.TraceEnt.GetRootParent() != house))
			return 0;

		return share * length;
	}

	//------------------------------------------------------------------------------------------------
	//! Looks from the middle out and back, because a line that starts inside a wall doesn't hit it.
	protected bool IsFree(vector middle)
	{
		for (int i = 0; i < 8; i++)
		{
			float angle = i * 45 * Math.DEG2RAD;
			vector side = middle + Vector(Math.Sin(angle) * ROOM, 0, Math.Cos(angle) * ROOM);
			if (!WADE_INS_Tools.IsClearLine(middle, side) || !WADE_INS_Tools.IsClearLine(side, middle))
				return false;
		}

		return true;
	}
}
