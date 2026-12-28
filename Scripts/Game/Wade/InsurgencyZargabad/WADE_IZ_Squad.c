//! Insurgency on Zargabad: men who stand in the houses of a square and stay there.
class WADE_IZ_HouseSquad : WADE_INS_Squad
{
	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetMan(int kind)
	{
		return WADE_IZ_Prefabs.GetGuard(kind);
	}

	//------------------------------------------------------------------------------------------------
	//! In a room if the square has one, and on open ground otherwise.
	protected bool FindPost(out vector spot)
	{
		float heading;
		if (WADE_IZ_DirectorComponent.Get().GetHouses().FindRoom(m_vPlace, m_fRadius, spot, heading))
			return true;

		return Settle(WADE_INS_Tools.Scatter(m_vPlace, m_fRadius), spot);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool FindSpot(out vector spot)
	{
		if (!FindPost(spot))
			return false;

		if (m_Director.GetPlayers().IsHidden(spot))
			return true;

		if (m_fWaited <= PATIENCE)
			return false;

		// Players who are already here find the last men somewhere around the square.
		return m_Director.GetPlayers().GetDistance(spot) > DISTANT || super.FindSpot(spot);
	}

	//------------------------------------------------------------------------------------------------
	//! Their prefabs keep them in place.
	override protected void GiveOrders()
	{
	}
}

//! Insurgency on Zargabad: the crew of a vehicle that drives around in a square.
class WADE_IZ_CrewSquad : WADE_INS_Squad
{
	protected static const float LONG = 60; // Seconds of looking for a hidden spot before the vehicle stays away

	protected ResourceName m_sVehicle;
	protected IEntity m_Vehicle;

	//------------------------------------------------------------------------------------------------
	void SetVehicle(ResourceName vehicle)
	{
		m_sVehicle = vehicle;
	}

	//------------------------------------------------------------------------------------------------
	IEntity GetVehicle()
	{
		return m_Vehicle;
	}

	//------------------------------------------------------------------------------------------------
	//! False once the vehicle is lost, or its crew.
	bool CanReturn()
	{
		if (m_iWaiting > 0)
			return true;

		return CountLeft() > 0 && !WADE_INS_Tools.IsWrecked(m_Vehicle);
	}

	//------------------------------------------------------------------------------------------------
	//! The vehicle appears with its whole crew.
	override bool SpawnNext(float seconds)
	{
		if (m_iWaiting <= 0 || m_bGone)
			return false;

		if (!m_Group && !MakeGroup())
			return false;

		vector spot;
		if (!FindParking(spot))
		{
			m_fWaited += seconds;
			if (m_fWaited > LONG)
				m_iWaiting = 0;

			return false;
		}

		m_iWaiting = 0;
		m_Vehicle = WADE_INS_Tools.SpawnOnGround(m_sVehicle, spot, Math.RandomFloat(0, 360));
		if (!m_Vehicle)
			return false;

		array<BaseCompartmentSlot> seats = {};
		WADE_IZ_Vehicles.CollectSeats(m_Vehicle, seats);
		foreach (BaseCompartmentSlot seat : seats)
		{
			if (seat.GetType() == ECompartmentType.CARGO)
				continue;

			AIGroup group = m_Group;
			IEntity man = seat.SpawnCharacterInCompartment(GetRifleman(), group);
			if (man)
				m_aMen.Insert(man);
		}

		GiveOrders();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindParking(out vector spot)
	{
		if (!SCR_WorldTools.FindEmptyTerrainPosition(spot, WADE_INS_Tools.Scatter(m_vPlace, m_fRadius), 25, 3.5, 3))
			return false;

		return m_Director.GetPlayers().IsHidden(spot);
	}

	//------------------------------------------------------------------------------------------------
	//! Crews don't surrender.
	override protected void ThinkAboutGivingUp()
	{
	}

	//------------------------------------------------------------------------------------------------
	//! A vehicle the platoon took or wrecked stays.
	override void Remove()
	{
		bool lost = !CanReturn();
		super.Remove();
		if (!m_Vehicle)
			return;

		if (WADE_INS_Tools.IsWrecked(m_Vehicle))
			WADE_IZ_DirectorComponent.Get().AddRemains(m_Vehicle);
		else if (!lost && !WADE_IZ_Vehicles.HasPlayer(m_Vehicle))
			WADE_INS_Tools.Remove(m_Vehicle);

		m_Vehicle = null;
	}
}
