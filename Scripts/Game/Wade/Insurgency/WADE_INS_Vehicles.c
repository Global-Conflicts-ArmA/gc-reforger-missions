//! Insurgency: helpers for the vehicles of the platoon.
class WADE_INS_Garage
{
	//------------------------------------------------------------------------------------------------
	//! Meters per second.
	static float GetSpeed(IEntity vehicle)
	{
		Physics physics = vehicle.GetPhysics();
		if (!physics)
			return 0;

		return physics.GetVelocity().Length();
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody of the platoon who sits in it, or null.
	static IEntity FindPlayer(IEntity vehicle)
	{
		array<BaseCompartmentSlot> seats = {};
		WADE_INS_Tools.CollectSeats(vehicle, seats);
		foreach (BaseCompartmentSlot seat : seats)
		{
			IEntity occupant = seat.GetOccupant();
			if (occupant && GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(occupant) > 0)
				return occupant;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Repairs, refuels and rearms.
	static void Service(IEntity vehicle)
	{
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(vehicle);
		if (damage)
			damage.FullHeal();

		Refill(vehicle);
	}

	//------------------------------------------------------------------------------------------------
	protected static void Refill(IEntity entity)
	{
		FuelManagerComponent fuel = FuelManagerComponent.Cast(entity.FindComponent(FuelManagerComponent));
		if (fuel)
		{
			array<BaseFuelNode> nodes = {};
			fuel.GetFuelNodesList(nodes);
			foreach (BaseFuelNode node : nodes)
			{
				node.SetFuel(node.GetMaxFuel());
			}
		}

		BaseMagazineComponent magazine = BaseMagazineComponent.Cast(entity.FindComponent(BaseMagazineComponent));
		if (magazine)
			magazine.SetAmmoCount(magazine.GetMaxAmmoCount());

		IEntity child = entity.GetChildren();
		while (child)
		{
			IEntity next = child.GetSibling();
			if (!ChimeraCharacter.Cast(child))
				Refill(child);

			child = next;
		}
	}
}

//! Insurgency: a spot on the airfield that repairs, refuels and rearms a vehicle that stops on it.
class WADE_INS_Pad
{
	protected static const float REACH = 9;
	protected static const float WORK = 10; // Seconds a service takes

	protected WADE_INS_DirectorComponent m_Director;
	protected vector m_vPlace;
	protected IEntity m_Customer;
	protected IEntity m_Found;
	protected float m_fWork;

	//------------------------------------------------------------------------------------------------
	void WADE_INS_Pad(WADE_INS_DirectorComponent director, vector place)
	{
		m_Director = director;
		m_vPlace = place;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Check(IEntity entity)
	{
		Vehicle vehicle = Vehicle.Cast(entity);
		if (!vehicle || WADE_INS_Tools.IsWrecked(vehicle) || vector.Distance(vehicle.GetOrigin(), m_vPlace) > REACH)
			return true;

		m_Found = vehicle;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second.
	void Update()
	{
		m_Found = null;
		GetGame().GetWorld().QueryEntitiesBySphere(m_vPlace, REACH, Check, null, EQueryEntitiesFlags.DYNAMIC);
		if (m_Found != m_Customer)
		{
			m_Customer = m_Found;
			m_fWork = 0;
		}

		if (!m_Customer || m_fWork > WORK || WADE_INS_Garage.GetSpeed(m_Customer) > 0.5)
			return;

		IEntity player = WADE_INS_Garage.FindPlayer(m_Customer);
		if (!player)
			return;

		if (m_fWork == 0)
			m_Director.Whisper(player, "Stay here. Your vehicle is being serviced.");

		m_fWork += 1;
		if (m_fWork <= WORK)
			return;

		WADE_INS_Garage.Service(m_Customer);
		m_Director.Whisper(player, "Your vehicle is repaired, refueled and rearmed.");
	}
}

//! Insurgency: a vehicle with a crew that drives along the roads to a place.
class WADE_INS_Ride
{
	protected static const float MOVED = 5;

	protected IEntity m_Vehicle;
	protected AIGroup m_Group;
	protected AIWaypoint m_Waypoint;
	protected ref array<IEntity> m_aCrew = {};
	protected vector m_vGoal;
	protected vector m_vLast;
	protected float m_fStill;

	//------------------------------------------------------------------------------------------------
	//! \param[in] heading direction of the road
	//! \param[in] men people besides the driver. The first one takes the gun if there is one.
	bool Start(ResourceName vehicle, vector place, float heading, vector goal, ResourceName man, int men, ResourceName group)
	{
		vector spot;
		if (!SCR_WorldTools.FindEmptyTerrainPosition(spot, place, 12, 3, 3))
			return false;

		float turn = Math.AbsFloat(Math.Repeat(WADE_INS_Tools.HeadingTo(place, goal) - heading + 180, 360) - 180);
		if (turn > 90)
			heading += 180;

		m_vGoal = goal;
		m_vLast = spot;
		m_Vehicle = WADE_INS_Tools.SpawnOnGround(vehicle, spot, heading);
		if (!m_Vehicle)
			return false;

		if (!Fill(ECompartmentType.PILOT, 1, man, group))
		{
			Remove();
			return false;
		}

		if (men > 0 && Fill(ECompartmentType.TURRET, 1, man, group))
			men--;

		if (men > 0)
			Fill(ECompartmentType.CARGO, men, man, group);

		m_Waypoint = AIWaypoint.Cast(WADE_INS_Tools.SpawnAt(WADE_INS_Prefabs.MOVE, WADE_INS_Tools.Ground(goal), 0));
		if (!m_Waypoint || !m_Group)
		{
			Remove();
			return false;
		}

		m_Waypoint.SetCompletionRadius(15);
		m_Group.AddWaypoint(m_Waypoint);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if somebody took a seat of this kind
	protected bool Fill(ECompartmentType type, int men, ResourceName man, ResourceName group)
	{
		array<BaseCompartmentSlot> seats = {};
		WADE_INS_Tools.CollectSeats(m_Vehicle, seats);
		int seated;
		foreach (BaseCompartmentSlot seat : seats)
		{
			if (seated >= men)
				break;

			if (seat.GetType() != type || seat.IsOccupied() || !seat.IsCompartmentAccessible())
				continue;

			IEntity person = seat.SpawnCharacterInCompartment(man, m_Group, group);
			if (!person)
				continue;

			KeepAwake(person);
			m_aCrew.Insert(person);
			seated++;
		}

		return seated > 0;
	}

	//------------------------------------------------------------------------------------------------
	//! They have to drive on when no player is anywhere near.
	protected void KeepAwake(IEntity person)
	{
		AIControlComponent control = AIControlComponent.Cast(person.FindComponent(AIControlComponent));
		if (control && control.GetControlAIAgent())
			control.GetControlAIAgent().PreventMaxLOD();
	}

	//------------------------------------------------------------------------------------------------
	IEntity GetVehicle()
	{
		return m_Vehicle;
	}

	//------------------------------------------------------------------------------------------------
	array<IEntity> GetCrew()
	{
		return m_aCrew;
	}

	//------------------------------------------------------------------------------------------------
	vector GetPlace()
	{
		if (m_Vehicle)
			return m_Vehicle.GetOrigin();

		return m_vLast;
	}

	//------------------------------------------------------------------------------------------------
	bool IsWrecked()
	{
		return WADE_INS_Tools.IsWrecked(m_Vehicle);
	}

	//------------------------------------------------------------------------------------------------
	bool HasCrew()
	{
		foreach (IEntity person : m_aCrew)
		{
			if (WADE_INS_Tools.IsFit(person))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool HasArrived(float radius)
	{
		return vector.DistanceXZ(GetPlace(), m_vGoal) < radius;
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds without moving.
	float GetStill()
	{
		return m_fStill;
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second.
	void Update()
	{
		vector place = GetPlace();
		if (vector.DistanceXZ(place, m_vLast) > MOVED)
		{
			m_vLast = place;
			m_fStill = 0;
			return;
		}

		m_fStill += 1;
	}

	//------------------------------------------------------------------------------------------------
	//! Leaves the vehicle and its people in the world, but no longer cares about them.
	void Release()
	{
		if (m_Waypoint && m_Group)
			m_Group.RemoveWaypoint(m_Waypoint);

		if (m_Waypoint)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Waypoint);

		m_Waypoint = null;
	}

	//------------------------------------------------------------------------------------------------
	void Remove()
	{
		Release();
		foreach (IEntity person : m_aCrew)
		{
			WADE_INS_Tools.Remove(person);
		}

		m_aCrew.Clear();
		WADE_INS_Tools.Remove(m_Group);
		WADE_INS_Tools.Remove(m_Vehicle);
		m_Group = null;
		m_Vehicle = null;
	}
}

//! Insurgency: a few civilian cars on the roads around the players.
class WADE_INS_Traffic
{
	protected static const float UNSEEN = 450;
	protected static const float NEARBY = 1600;

	protected WADE_INS_DirectorComponent m_Director;
	protected ref array<ref WADE_INS_Ride> m_aRides = {};
	protected float m_fPause = 60;

	//------------------------------------------------------------------------------------------------
	void WADE_INS_Traffic(WADE_INS_DirectorComponent director)
	{
		m_Director = director;
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second.
	void Update()
	{
		for (int i = m_aRides.Count() - 1; i >= 0; i--)
		{
			WADE_INS_Ride ride = m_aRides[i];
			ride.Update();
			float distance = m_Director.GetPlayers().GetDistance(ride.GetPlace());
			if (ride.IsWrecked() || !ride.HasCrew())
			{
				ride.Release();
				m_aRides.Remove(i);
				continue;
			}

			if (distance < UNSEEN || (distance < NEARBY * 2 && !ride.HasArrived(60) && ride.GetStill() < 90))
				continue;

			ride.Remove();
			m_aRides.Remove(i);
		}

		m_fPause -= 1;
		if (m_fPause > 0 || m_aRides.Count() >= m_Director.GetSettings().m_iTraffic || m_Director.GetPlayers().Count() == 0)
			return;

		m_fPause = Math.RandomFloat(30, 90);
		Send();
	}

	//------------------------------------------------------------------------------------------------
	protected void Send()
	{
		WADE_INS_Player player = m_Director.GetPlayers().GetAll().GetRandomElement();
		vector place;
		vector goal;
		float heading;
		float ignored;
		if (!m_Director.FindRoadside(player.m_vPosition, UNSEEN + 100, NEARBY, place, heading) || !m_Director.FindRoadside(place, 1200, 5000, goal, ignored))
			return;

		if (!m_Director.GetPlayers().IsHidden(place, UNSEEN))
			return;

		WADE_INS_Ride ride = new WADE_INS_Ride();
		if (ride.Start(WADE_INS_Prefabs.CARS.GetRandomElement(), place, heading, goal, m_Director.GetCivilian(), Math.RandomIntInclusive(0, 1), WADE_INS_Prefabs.CIVILIAN_GROUP))
			m_aRides.Insert(ride);
	}
}
