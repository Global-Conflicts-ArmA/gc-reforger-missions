class TLP_DominationSeat
{
	SCR_ChimeraCharacter m_Unit;
	BaseCompartmentSlot m_Slot;
	bool m_bGunner;
	bool m_bReleased;
	int m_iRetry;

	//------------------------------------------------------------------------------------------------
	void Update(bool release)
	{
		if (m_bReleased || !m_Unit || !m_Slot || EntityUtils.IsPlayer(m_Unit))
			return;
		if (m_Unit.GetCharacterController().GetLifeState() != ECharacterLifeState.ALIVE)
			return;
		if (m_iRetry > 0)
		{
			m_iRetry--;
			return;
		}
		CompartmentAccessComponent access = m_Unit.GetCompartmentAccessComponent();
		if (!access || access.IsGettingOut() || access.IsGettingIn())
			return;
		if (release)
		{
			if (!m_Unit.IsInVehicle())
			{
				m_bReleased = true;
				return;
			}
			if (m_Slot.GetOccupant() == m_Unit)
			{
				access.GetOutVehicle(EGetOutType.ANIMATED, -1, ECloseDoorAfterActions.INVALID, false);
				m_iRetry = 6;
			}
			return;
		}

		// Recover from a stock AI exit order without displacing another occupant.
		if (!m_Unit.IsInVehicle() && !m_Slot.IsOccupied() && m_Slot.IsCompartmentAccessible())
		{
			access.GetInVehicle(m_Slot.GetOwner(), m_Slot, true, -1, ECloseDoorAfterActions.INVALID, false);
			m_iRetry = 2;
		}
	}
}

class TLP_DominationCrew
{
	IEntity m_Vehicle;
	ref array<ref TLP_DominationSeat> m_aSeats = {};
	protected ref array<HitZone> m_aMobility = {};
	protected ref array<HitZone> m_aWheels = {};
	protected ref array<SCR_HitZone> m_aTurrets = {};
	bool m_bImmobile;
	protected bool m_bReady;
	protected CarControllerComponent m_ParkedController;
	protected vector m_vParkedSite;
	protected int m_iParkChecks;

	//------------------------------------------------------------------------------------------------
	void ParkTank(vector site)
	{
		m_vParkedSite = site;
		m_ParkedController = CarControllerComponent.Cast(m_Vehicle.FindComponent(CarControllerComponent));
		if (m_ParkedController)
			m_ParkedController.SetPersistentHandBrake(true);
		else
			Print("Domination | T-72 parking controller unavailable", LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckParking()
	{
		if (!m_ParkedController)
			return;
		IEntity driver;
		foreach (TLP_DominationSeat seat : m_aSeats)
		{
			if (seat.m_Slot && seat.m_Slot.GetType() == ECompartmentType.PILOT)
			{
				driver = seat.m_Slot.GetOccupant();
				break;
			}
		}
		if (m_bImmobile || (driver && EntityUtils.IsPlayer(driver)))
		{
			m_ParkedController.SetPersistentHandBrake(false);
			m_ParkedController = null;
			return;
		}
		bool engaged = m_ParkedController.GetPersistentHandBrake();
		if (!engaged)
			m_ParkedController.SetPersistentHandBrake(true);
		m_iParkChecks++;
		if (m_iParkChecks == 1 || m_iParkChecks == 10 || m_iParkChecks == 60)
			PrintFormat("Domination | T-72 parked check=%1 drift=%2 brake=%3 position=%4", m_iParkChecks, vector.DistanceXZ(m_vParkedSite, m_Vehicle.GetOrigin()), engaged, m_Vehicle.GetOrigin());
	}

	//------------------------------------------------------------------------------------------------
	void Watch(IEntity unit, BaseCompartmentSlot slot, bool gunner)
	{
		TLP_DominationSeat seat = new TLP_DominationSeat();
		seat.m_Unit = SCR_ChimeraCharacter.Cast(unit);
		seat.m_Slot = slot;
		seat.m_bGunner = gunner;
		m_aSeats.Insert(seat);
	}

	//------------------------------------------------------------------------------------------------
	protected void Inspect(SCR_DamageManagerComponent damage)
	{
		array<HitZone> zones = {};
		damage.GetAllHitZonesInHierarchy(zones);
		set<int> indices = new set<int>();
		foreach (HitZone zone : zones)
		{
			SCR_HitZone hit = SCR_HitZone.Cast(zone);
			if (!hit)
				continue;
			string name = hit.GetName();
			name.ToLower();
			int group = hit.GetHitZoneGroup();
			if (name.Contains("track") || group == EVehicleHitZoneGroup.ENGINE || group == EVehicleHitZoneGroup.FUEL_TANKS)
				m_aMobility.Insert(hit);
			else if (group == EVehicleHitZoneGroup.WHEELS)
			{
				// Spares have no simulation axle. Only count each running wheel once.
				SCR_WheelHitZone wheel = SCR_WheelHitZone.Cast(hit);
				if (!wheel || wheel.GetWheelIndex() < 0 || indices.Contains(wheel.GetWheelIndex()))
					continue;
				indices.Insert(wheel.GetWheelIndex());
				m_aWheels.Insert(hit);
			}
			else if (group == EVehicleHitZoneGroup.TURRET || name.Contains("turret"))
				m_aTurrets.Insert(hit);
		}
		m_bReady = true;
		PrintFormat("Domination | Crew %1 running wheels=%2 mobility=%3 turret=%4", m_Vehicle.GetPrefabData().GetPrefabName(), m_aWheels.Count(), m_aMobility.Count(), m_aTurrets.Count());
	}

	//------------------------------------------------------------------------------------------------
	protected bool Disabled()
	{
		foreach (HitZone part : m_aMobility)
		{
			if (part && part.GetDamageState() == EDamageState.DESTROYED)
				return true;
		}
		int lost;
		foreach (HitZone wheel : m_aWheels)
		{
			if (wheel && wheel.GetDamageState() == EDamageState.DESTROYED)
				lost++;
		}
		return lost > 0 && lost * 2 >= m_aWheels.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected bool GunDisabled(BaseCompartmentSlot slot)
	{
		if (!slot)
			return true;
		IEntity owner = slot.GetOwner();
		TurretControllerComponent turret = TurretControllerComponent.Cast(slot.GetController());
		if (!turret)
			turret = slot.GetAttachedTurret();
		if (turret)
			owner = turret.GetOwner();
		if (owner && owner != m_Vehicle)
		{
			SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(owner);
			if (damage && damage.IsDestroyed())
				return true;
		}
		foreach (SCR_HitZone part : m_aTurrets)
		{
			if (part && (part.GetOwner() == owner || part.GetOwner() == m_Vehicle || m_aTurrets.Count() == 1) && part.GetDamageState() == EDamageState.DESTROYED)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	void Update()
	{
		if (!m_Vehicle)
			return;
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(m_Vehicle);
		if (!damage)
			return;
		if (!m_bReady)
			Inspect(damage);
		m_bImmobile = damage.IsDestroyed() || Disabled();
		CheckParking();
		foreach (TLP_DominationSeat seat : m_aSeats)
		{
			if (seat.m_bGunner)
				seat.Update(damage.IsDestroyed() || GunDisabled(seat.m_Slot));
			else
				seat.Update(m_bImmobile);
		}
	}
}
