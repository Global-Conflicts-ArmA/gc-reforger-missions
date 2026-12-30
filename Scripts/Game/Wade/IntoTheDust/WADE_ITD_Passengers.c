//! Into the Dust: players who start the match inside a helicopter.
class WADE_ITD_Passengers
{
	protected IEntity m_Vehicle;
	protected string m_sPrefabs;
	protected ref map<int, BaseCompartmentSlot> m_mSeats = new map<int, BaseCompartmentSlot>();
	protected ref array<IEntity> m_aPeople = {};
	protected ref array<IEntity> m_aAsked = {};

	//------------------------------------------------------------------------------------------------
	//! \param prefabs Part of the prefab name that all of them share.
	void WADE_ITD_Passengers(IEntity vehicle, string prefabs)
	{
		m_Vehicle = vehicle;
		m_sPrefabs = prefabs;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsOne(IEntity character, string prefabs)
	{
		if (!character || !character.GetPrefabData())
			return false;

		return character.GetPrefabData().GetPrefabName().Contains(prefabs);
	}

	//------------------------------------------------------------------------------------------------
	//! Finds everyone who isn't aboard and gives each a seat of his own. Call it again until nobody is left out.
	int Board()
	{
		int outside = 0;
		PlayerManager manager = GetGame().GetPlayerManager();
		array<int> players = {};
		manager.GetPlayers(players);
		foreach (int player : players)
		{
			IEntity character = manager.GetPlayerControlledEntity(player);
			if (!IsOne(character, m_sPrefabs) || !WADE_ITD_Tools.IsAlive(character))
				continue;

			if (!m_aPeople.Contains(character))
				m_aPeople.Insert(character);

			WADE_ITD_Tools.MakeInvincible(character);
			SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(character.FindComponent(SCR_CompartmentAccessComponent));
			if (!access || access.IsInCompartment())
				continue;

			outside++;
			BaseCompartmentSlot seat = m_mSeats.Get(player);
			if (!seat)
			{
				seat = FindSeat(character);
				if (!seat)
					continue;

				m_mSeats.Set(player, seat);
			}

			access.MoveInVehicle(m_Vehicle, seat.GetType(), false, seat);
		}

		return outside;
	}

	//------------------------------------------------------------------------------------------------
	//! The second pilot sits up front. Everyone else gets a bench seat, or an empty door gun once those are taken.
	protected BaseCompartmentSlot FindSeat(IEntity character)
	{
		array<BaseCompartmentSlot> seats = {};
		WADE_ITD_Tools.CollectSeats(m_Vehicle, seats);
		bool pilot = IsOne(character, "Pilot");
		array<ECompartmentType> wanted = {ECompartmentType.CARGO, ECompartmentType.TURRET};
		if (pilot)
			wanted = {ECompartmentType.PILOT, ECompartmentType.CARGO};

		foreach (ECompartmentType type : wanted)
		{
			foreach (BaseCompartmentSlot seat : seats)
			{
				if (seat.GetType() == type && !seat.IsOccupied() && !IsTaken(seat))
					return seat;
			}
		}

		PrintFormat("WADE_ITD | No seat left in %1", m_Vehicle.GetName(), level: LogLevel.WARNING);
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsTaken(BaseCompartmentSlot seat)
	{
		foreach (int player, BaseCompartmentSlot taken : m_mSeats)
		{
			if (taken == seat)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_CompartmentAccessComponent GetAccess(IEntity character)
	{
		if (!character)
			return null;

		SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(character.FindComponent(SCR_CompartmentAccessComponent));
		if (!access || access.GetVehicle() != m_Vehicle)
			return null;

		return access;
	}

	//------------------------------------------------------------------------------------------------
	//! Moves the next one out, everyone once. Call Forget to ask those again who are still aboard.
	//! \return False when everyone has been asked
	bool PutOutNext()
	{
		foreach (IEntity character : m_aPeople)
		{
			SCR_CompartmentAccessComponent access = GetAccess(character);
			if (!access || m_aAsked.Contains(character))
				continue;

			m_aAsked.Insert(character);
			access.AskOwnerToGetOutFromVehicle(EGetOutType.TELEPORT, -1, ECloseDoorAfterActions.INVALID, false);
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	void Forget()
	{
		m_aAsked.Clear();
	}

	//------------------------------------------------------------------------------------------------
	bool IsAnyoneAboard()
	{
		foreach (IEntity character : m_aPeople)
		{
			if (GetAccess(character))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	void MakeVulnerable()
	{
		foreach (IEntity character : m_aPeople)
		{
			WADE_ITD_Tools.MakeInvincible(character, false);
		}
	}
}
