//! Insurgency: a car with a machine gun and its gunner. It belongs to a camp, a roadblock or a stronghold and comes and goes with it.
class WADE_INS_GunTruck
{
	protected IEntity m_Truck;
	protected IEntity m_Gunner;
	protected bool m_bManned;
	protected bool m_bLost;
	protected ResourceName m_sPrefab;

	//------------------------------------------------------------------------------------------------
	//! Puts the car near a place, unless the platoon already dealt with it.
	void Park(vector place, float heading)
	{
		if (m_bLost)
			return;

		vector free;
		if (SCR_WorldTools.FindEmptyTerrainPosition(free, place, 20, 3, 3))
			place = free;

		if (m_sPrefab.IsEmpty())
			PickCar();

		m_Truck = WADE_INS_Tools.SpawnOnGround(m_sPrefab, place, heading);
	}

	//------------------------------------------------------------------------------------------------
	//! Now and then it is a grenade launcher instead of a machine gun.
	protected void PickCar()
	{
		m_sPrefab = WADE_INS_Prefabs.TECHNICAL;
		WADE_INS_DirectorComponent director = WADE_INS_DirectorComponent.GetInstance();
		if (director && WADE_INS_Tools.Chance(director.GetSettings().m_fHeavyGun))
			m_sPrefab = WADE_INS_Prefabs.TECHNICAL_HEAVY;
	}

	//------------------------------------------------------------------------------------------------
	//! Seats a gunner once the squad is complete. Call every second.
	void Man(notnull WADE_INS_Squad squad)
	{
		if (!m_Truck || m_bManned || m_bLost || squad.CountWaiting() > 0)
			return;

		m_bManned = true;
		m_Gunner = WADE_INS_Tools.SpawnAt(WADE_INS_Squad.GetRifleman(), m_Truck.GetOrigin() + "2 0 2", 0);
		if (!m_Gunner)
			return;

		if (WADE_INS_Tools.TakeGun(m_Gunner, m_Truck))
			squad.Adopt(m_Gunner);
		else
			WADE_INS_Tools.Remove(m_Gunner);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsIntact()
	{
		return m_Gunner && WADE_INS_Tools.IsFit(m_Gunner) && !WADE_INS_Tools.IsWrecked(m_Truck);
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody fires this gun any more.
	bool IsOut()
	{
		return m_bLost || (m_bManned && !IsIntact());
	}

	//------------------------------------------------------------------------------------------------
	//! Takes the car out of the world. Call before the squad goes.
	//! \return men of the squad who come back with the car and must not be counted twice
	int Leave()
	{
		int gunners;
		if (m_bManned)
		{
			if (IsIntact())
				gunners = 1;
			else
				m_bLost = true;
		}

		WADE_INS_Tools.Remove(m_Truck);
		m_Truck = null;
		m_Gunner = null;
		m_bManned = false;
		return gunners;
	}
}
