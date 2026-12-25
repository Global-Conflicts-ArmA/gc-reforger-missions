//! Insurgency on Zargabad: helpers for vehicles.
class WADE_IZ_Vehicles
{
	//------------------------------------------------------------------------------------------------
	//! Every seat of a vehicle, also in the turrets that sit on it.
	static void CollectSeats(IEntity entity, notnull array<BaseCompartmentSlot> seats)
	{
		BaseCompartmentManagerComponent manager = BaseCompartmentManagerComponent.Cast(entity.FindComponent(BaseCompartmentManagerComponent));
		if (manager)
		{
			array<BaseCompartmentSlot> own = {};
			manager.GetCompartments(own);
			foreach (BaseCompartmentSlot seat : own)
			{
				if (seat && !seats.Contains(seat))
					seats.Insert(seat);
			}
		}

		IEntity child = entity.GetChildren();
		while (child)
		{
			CollectSeats(child, seats);
			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	static bool HasOccupant(IEntity vehicle)
	{
		array<BaseCompartmentSlot> seats = {};
		CollectSeats(vehicle, seats);
		foreach (BaseCompartmentSlot seat : seats)
		{
			if (seat.GetOccupant())
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Ids of the players sitting in a vehicle.
	static void CollectPlayers(IEntity vehicle, notnull array<int> players)
	{
		array<BaseCompartmentSlot> seats = {};
		CollectSeats(vehicle, seats);
		foreach (BaseCompartmentSlot seat : seats)
		{
			IEntity occupant = seat.GetOccupant();
			if (!occupant)
				continue;

			int player = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(occupant);
			if (player > 0)
				players.Insert(player);
		}
	}

	//------------------------------------------------------------------------------------------------
	static bool HasPlayer(IEntity vehicle)
	{
		array<int> players = {};
		CollectPlayers(vehicle, players);
		return !players.IsEmpty();
	}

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
	static bool CanMove(IEntity vehicle)
	{
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(vehicle);
		return !damage || damage.GetMovementDamage() < 1;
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

		BaseWeaponComponent weapon = BaseWeaponComponent.Cast(entity.FindComponent(BaseWeaponComponent));
		if (weapon)
			LoadRockets(weapon);

		IEntity child = entity.GetChildren();
		while (child)
		{
			IEntity next = child.GetSibling();
			if (!ChimeraCharacter.Cast(child))
				Refill(child);

			child = next;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void LoadRockets(BaseWeaponComponent weapon)
	{
		array<BaseMuzzleComponent> muzzles = {};
		weapon.GetMuzzlesList(muzzles);
		foreach (BaseMuzzleComponent muzzle : muzzles)
		{
			RocketEjectorMuzzleComponent pod = RocketEjectorMuzzleComponent.Cast(muzzle);
			if (!pod)
				continue;

			Resource rocket = Resource.Load(pod.GetDefaultMagazineOrProjectileName());
			if (!rocket || !rocket.IsValid())
				continue;

			for (int i = 0, count = pod.GetBarrelsCount(); i < count; i++)
			{
				if (pod.CanReloadBarrel(i))
					pod.ReloadBarrel(i, GetGame().SpawnEntityPrefab(rocket));
			}
		}
	}
}

//! Insurgency on Zargabad: one vehicle of the platoon. A lost one comes back to where it started.
class WADE_IZ_PoolVehicle
{
	protected IEntity m_Vehicle;
	protected ResourceName m_sPrefab;
	protected vector m_aHome[4];
	protected float m_fDelay;
	protected float m_fLost = -1; // Seconds since it was lost

	//------------------------------------------------------------------------------------------------
	void WADE_IZ_PoolVehicle(IEntity vehicle, float delay)
	{
		m_Vehicle = vehicle;
		m_sPrefab = vehicle.GetPrefabData().GetPrefabName();
		vehicle.GetWorldTransform(m_aHome);
		m_fDelay = delay;
	}

	//------------------------------------------------------------------------------------------------
	IEntity GetVehicle()
	{
		return m_Vehicle;
	}

	//------------------------------------------------------------------------------------------------
	bool IsLost()
	{
		return m_fLost >= 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Gone, wrecked, or stuck somewhere with nobody in it.
	protected bool IsUseless()
	{
		if (WADE_INS_Tools.IsWrecked(m_Vehicle))
			return true;

		return !WADE_IZ_Vehicles.CanMove(m_Vehicle) && !WADE_IZ_Vehicles.HasOccupant(m_Vehicle);
	}

	//------------------------------------------------------------------------------------------------
	void Update(float seconds)
	{
		if (!IsUseless())
		{
			m_fLost = -1;
			return;
		}

		m_fLost = Math.Max(m_fLost, 0) + seconds;
		if (m_fLost < m_fDelay)
			return;

		WADE_INS_Tools.Remove(m_Vehicle);
		m_Vehicle = WADE_INS_Tools.Spawn(m_sPrefab, m_aHome);
		m_fLost = -1;
	}
}

//! Insurgency on Zargabad: services vehicles that stop on it.
class WADE_IZ_Pad
{
	protected static const float WORK = 10; // Seconds a service takes

	protected vector m_vCenter;
	protected vector m_vHalf;
	protected IEntity m_Customer;
	protected IEntity m_Found;
	protected bool m_bDone;
	protected float m_fWork;

	//------------------------------------------------------------------------------------------------
	void WADE_IZ_Pad(vector center, vector half)
	{
		m_vCenter = center;
		m_vHalf = half;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Check(IEntity entity)
	{
		Vehicle vehicle = Vehicle.Cast(entity);
		if (!vehicle)
			return true;

		vector offset = vehicle.GetOrigin() - m_vCenter;
		if (Math.AbsFloat(offset[0]) > m_vHalf[0] || Math.AbsFloat(offset[2]) > m_vHalf[2] || offset[1] > 2)
			return true;

		if (WADE_INS_Tools.IsWrecked(vehicle) || !WADE_IZ_Vehicles.HasPlayer(vehicle))
			return true;

		m_Found = vehicle;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	void Update(float seconds)
	{
		m_Found = null;
		GetGame().GetWorld().QueryEntitiesBySphere(m_vCenter, m_vHalf.Length() + 4, Check, null, EQueryEntitiesFlags.DYNAMIC);
		if (!m_Found || m_Found != m_Customer)
		{
			m_Customer = m_Found;
			m_bDone = false;
			m_fWork = 0;
		}

		if (!m_Customer || m_bDone || WADE_IZ_Vehicles.GetSpeed(m_Customer) > 0.5)
			return;

		if (m_fWork == 0)
			Tell("Servicing. Please stand by.");

		m_fWork += seconds;
		if (m_fWork < WORK)
			return;

		m_bDone = true;
		WADE_IZ_Vehicles.Service(m_Customer);
		Tell("Repaired, refueled and rearmed.");
	}

	//------------------------------------------------------------------------------------------------
	protected void Tell(string text)
	{
		array<int> players = {};
		WADE_IZ_Vehicles.CollectPlayers(m_Customer, players);
		foreach (int player : players)
		{
			WADE_IZ_DirectorComponent.TellPlayer(player, "Service", text);
		}
	}
}
