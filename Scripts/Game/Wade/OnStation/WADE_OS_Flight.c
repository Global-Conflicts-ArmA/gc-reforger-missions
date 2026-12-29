//! On Station: one Kiowa, with everything the tasks need to know about it. Measured once a second.
class WADE_OS_Aircraft
{
	static const float LANDED_HEIGHT = 1.4; // Meters between the origin of the airframe and the ground
	static const float LANDED_SPEED = 1.2; // Meters per second
	static const vector MAST = "0 3.4 0"; // Where the sight sits

	//! Name of the airframe in the world.
	string m_sName;
	IEntity m_Body;
	protected vector m_vPlace;
	protected vector m_vVelocity;
	protected float m_fHeight;
	protected float m_fLandedFor;
	protected int m_iCrew;
	protected int m_iPilot;
	protected bool m_bFlyable;
	protected bool m_bGhost;

	//------------------------------------------------------------------------------------------------
	void Update(float seconds)
	{
		if (m_bGhost)
			return;

		m_iCrew = 0;
		m_iPilot = 0;
		m_bFlyable = false;
		if (!m_Body)
			return;

		DamageManagerComponent damage = DamageManagerComponent.Cast(m_Body.FindComponent(DamageManagerComponent));
		m_bFlyable = !damage || (damage.GetState() != EDamageState.DESTROYED && damage.GetMovementDamage() < 1);
		m_vPlace = m_Body.GetOrigin();
		m_vVelocity = vector.Zero;
		if (m_Body.GetPhysics())
			m_vVelocity = m_Body.GetPhysics().GetVelocity();

		m_fHeight = MeasureHeight();
		if (m_fHeight < LANDED_HEIGHT && m_vVelocity.Length() < LANDED_SPEED)
			m_fLandedFor += seconds;
		else
			m_fLandedFor = 0;

		CountCrew();
	}

	//------------------------------------------------------------------------------------------------
	//! Height over whatever is below: ground, a roof, a pier or water.
	protected float MeasureHeight()
	{
		TraceParam trace = new TraceParam();
		trace.Start = m_vPlace + "0 0.5 0";
		trace.End = m_vPlace - "0 300 0";
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS | TraceFlags.OCEAN;
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		trace.Exclude = m_Body;
		float part = GetGame().GetWorld().TraceMove(trace, null);
		return Math.Max(part * 300.5 - 0.5, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected void CountCrew()
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		array<BaseCompartmentSlot> seats = {};
		WADE_OS_Tools.CollectSeats(m_Body, seats);
		foreach (BaseCompartmentSlot seat : seats)
		{
			IEntity occupant = seat.GetOccupant();
			if (!occupant || !WADE_OS_Tools.IsAlive(occupant))
				continue;

			int playerId = playerManager.GetPlayerIdFromControlledEntity(occupant);
			if (playerId <= 0)
				continue;

			m_iCrew++;
			if (seat.GetType() == ECompartmentType.PILOT || m_iPilot == 0)
				m_iPilot = playerId;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Lets a test fly an aircraft that does not exist.
	void SetGhost(vector place, vector velocity, float height, float landedFor)
	{
		m_bGhost = true;
		m_bFlyable = true;
		m_iCrew = 2;
		m_vPlace = place;
		m_vVelocity = velocity;
		m_fHeight = height;
		m_fLandedFor = landedFor;
	}

	//------------------------------------------------------------------------------------------------
	bool IsGhost()
	{
		return m_bGhost;
	}

	//------------------------------------------------------------------------------------------------
	//! Can still fly, crewed or not.
	bool IsFlyable()
	{
		return m_bFlyable;
	}

	//------------------------------------------------------------------------------------------------
	//! Has a player in it and can still fly.
	bool IsCrewed()
	{
		return m_bFlyable && m_iCrew > 0;
	}

	//------------------------------------------------------------------------------------------------
	vector Where()
	{
		return m_vPlace;
	}

	//------------------------------------------------------------------------------------------------
	vector GetVelocity()
	{
		return m_vVelocity;
	}

	//------------------------------------------------------------------------------------------------
	//! Kilometers per hour.
	float GetSpeed()
	{
		return m_vVelocity.Length() * 3.6;
	}

	//------------------------------------------------------------------------------------------------
	//! Meters above ground, roofs or water.
	float GetHeight()
	{
		return m_fHeight;
	}

	//------------------------------------------------------------------------------------------------
	bool IsLanded(float seconds = 2)
	{
		return m_fLandedFor >= seconds;
	}

	//------------------------------------------------------------------------------------------------
	float DistanceTo(vector place)
	{
		return vector.DistanceXZ(m_vPlace, place);
	}

	//------------------------------------------------------------------------------------------------
	//! Callsign of the crew inside, from the group its pilot belongs to.
	string GetCallsign()
	{
		SCR_GroupsManagerComponent groups = SCR_GroupsManagerComponent.GetInstance();
		if (!groups || m_iPilot == 0)
			return "Saber";

		SCR_AIGroup group = groups.GetPlayerGroup(m_iPilot);
		if (!group || group.GC_GetManualCallsign().IsEmpty())
			return "Saber";

		return group.GC_GetManualCallsign();
	}

	//------------------------------------------------------------------------------------------------
	//! True when the mast sight has a clear line to a place or to something a man's height above it.
	bool CanSee(vector place, float range)
	{
		vector eye = m_vPlace + MAST;
		if (vector.Distance(eye, place) > range)
			return false;

		return WADE_OS_Tools.IsClearLine(eye, place + "0 1.2 0", m_Body) || WADE_OS_Tools.IsClearLine(eye, place + "0 3 0", m_Body);
	}
}

//! All Kiowas of the mission.
class WADE_OS_Flight
{
	static const float BASE_RADIUS = 450;

	protected ref array<ref WADE_OS_Aircraft> m_aAircraft = {};
	protected vector m_vBase;

	//------------------------------------------------------------------------------------------------
	//! Finds the airframes that stand in the world by their names.
	void Find(notnull array<string> names, vector base)
	{
		m_vBase = base;
		m_aAircraft.Clear();
		foreach (string name : names)
		{
			IEntity body = GetGame().GetWorld().FindEntityByName(name);
			if (!body)
			{
				PrintFormat("WADE_OS | Kiowa missing: %1", name, level: LogLevel.ERROR);
				continue;
			}

			WADE_OS_Aircraft aircraft = new WADE_OS_Aircraft();
			aircraft.m_sName = name;
			aircraft.m_Body = body;
			m_aAircraft.Insert(aircraft);
		}
	}

	//------------------------------------------------------------------------------------------------
	void Add(notnull WADE_OS_Aircraft aircraft)
	{
		m_aAircraft.Insert(aircraft);
	}

	//------------------------------------------------------------------------------------------------
	void Update(float seconds)
	{
		foreach (WADE_OS_Aircraft aircraft : m_aAircraft)
		{
			aircraft.Update(seconds);
		}
	}

	//------------------------------------------------------------------------------------------------
	vector GetBase()
	{
		return m_vBase;
	}

	//------------------------------------------------------------------------------------------------
	void ListCrewed(notnull array<WADE_OS_Aircraft> crewed)
	{
		foreach (WADE_OS_Aircraft aircraft : m_aAircraft)
		{
			if (aircraft.IsCrewed())
				crewed.Insert(aircraft);
		}
	}

	//------------------------------------------------------------------------------------------------
	int CountCrewed()
	{
		array<WADE_OS_Aircraft> crewed = {};
		ListCrewed(crewed);
		return crewed.Count();
	}

	//------------------------------------------------------------------------------------------------
	int CountFlyable()
	{
		int count;
		foreach (WADE_OS_Aircraft aircraft : m_aAircraft)
		{
			if (aircraft.IsFlyable())
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	int CountAirborne()
	{
		int count;
		foreach (WADE_OS_Aircraft aircraft : m_aAircraft)
		{
			if (aircraft.IsCrewed() && aircraft.GetHeight() > 4)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	WADE_OS_Aircraft FindAircraft(IEntity body)
	{
		foreach (WADE_OS_Aircraft aircraft : m_aAircraft)
		{
			if (body && aircraft.m_Body == body)
				return aircraft;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Crewed Kiowa nearest to a place.
	WADE_OS_Aircraft GetNearest(vector place)
	{
		WADE_OS_Aircraft nearest;
		float best = float.MAX;
		foreach (WADE_OS_Aircraft aircraft : m_aAircraft)
		{
			if (!aircraft.IsCrewed() || aircraft.DistanceTo(place) > best)
				continue;

			best = aircraft.DistanceTo(place);
			nearest = aircraft;
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	//! Meters from a place to the nearest crew.
	float DistanceTo(vector place)
	{
		WADE_OS_Aircraft nearest = GetNearest(place);
		if (!nearest)
			return float.MAX;

		return nearest.DistanceTo(place);
	}

	//------------------------------------------------------------------------------------------------
	bool IsNear(vector place, float radius)
	{
		return DistanceTo(place) < radius;
	}

	//------------------------------------------------------------------------------------------------
	//! Middle of the crews in the air, or the airfield when nobody flies.
	vector Where()
	{
		vector sum;
		int count;
		foreach (WADE_OS_Aircraft aircraft : m_aAircraft)
		{
			if (!aircraft.IsCrewed())
				continue;

			sum = sum + aircraft.Where();
			count++;
		}

		if (count == 0)
			return m_vBase;

		return sum * (1.0 / count);
	}

	//------------------------------------------------------------------------------------------------
	//! A crewed Kiowa on the ground near a place, or nothing.
	WADE_OS_Aircraft GetLanded(vector place, float radius)
	{
		foreach (WADE_OS_Aircraft aircraft : m_aAircraft)
		{
			if (aircraft.IsCrewed() && aircraft.IsLanded() && aircraft.DistanceTo(place) < radius)
				return aircraft;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! A crewed Kiowa low and slow over a place, on the ground included.
	WADE_OS_Aircraft GetHovering(vector place, float radius, float height)
	{
		foreach (WADE_OS_Aircraft aircraft : m_aAircraft)
		{
			if (!aircraft.IsCrewed() || aircraft.DistanceTo(place) > radius)
				continue;

			if (aircraft.GetHeight() < height && aircraft.GetSpeed() < 15)
				return aircraft;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! A crewed Kiowa with a clear line of sight to a place, or nothing.
	WADE_OS_Aircraft GetWatcher(vector place, float range)
	{
		foreach (WADE_OS_Aircraft aircraft : m_aAircraft)
		{
			if (aircraft.IsCrewed() && aircraft.CanSee(place, range))
				return aircraft;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Every crew is back on the airfield, on the ground.
	bool IsHome()
	{
		array<WADE_OS_Aircraft> crewed = {};
		ListCrewed(crewed);
		foreach (WADE_OS_Aircraft aircraft : crewed)
		{
			if (!aircraft.IsLanded() || aircraft.DistanceTo(m_vBase) > BASE_RADIUS)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! At least one crew is on the airfield, on the ground: rearming, or not off yet.
	bool IsAnyoneHome()
	{
		return GetLanded(m_vBase, BASE_RADIUS) != null;
	}
}
