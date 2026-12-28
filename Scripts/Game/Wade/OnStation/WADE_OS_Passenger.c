//! On Station: somebody who flies along on the skid of a Kiowa. Takes a seat there when the airframe has one, and
//! is out of sight for the length of the flight when it has none.
class WADE_OS_Passenger
{
	ref WADE_OS_Squad m_Squad;
	ResourceName m_sPrefab;
	WADE_OS_Aircraft m_Carrier;
	//! Seconds since the Kiowa landed near him.
	float m_fWaited;
	protected bool m_bHidden;

	//------------------------------------------------------------------------------------------------
	bool IsAboard()
	{
		return m_Carrier != null;
	}

	//------------------------------------------------------------------------------------------------
	//! Dead before the flight, on the skid or with the Kiowa that carried him.
	bool IsLost()
	{
		if (m_Carrier && !m_Carrier.IsFlyable())
			return true;

		return !m_bHidden && m_Squad.IsReady() && m_Squad.Alive() == 0;
	}

	//------------------------------------------------------------------------------------------------
	void Board(notnull WADE_OS_Aircraft aircraft)
	{
		m_Carrier = aircraft;
		array<IEntity> soldiers = {};
		m_Squad.ListLiving(soldiers);
		m_Squad.ClearOrders();
		if (soldiers.IsEmpty())
			return;

		if (aircraft.m_Body && WADE_OS_Tools.TakeSeat(soldiers[0], aircraft.m_Body, ECompartmentType.CARGO))
			return;

		m_bHidden = true;
		WADE_OS_Tools.Remove(soldiers[0]);
	}

	//------------------------------------------------------------------------------------------------
	void GetOff(notnull WADE_OS_SpawnQueue queue)
	{
		WADE_OS_Aircraft aircraft = m_Carrier;
		m_Carrier = null;
		m_fWaited = 0;
		if (!m_bHidden)
		{
			m_Squad.GetOut();
			return;
		}

		m_bHidden = false;
		vector side = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(aircraft.Where(), Math.RandomFloat(0, 360), 4), 2);
		m_Squad.m_iStart--;
		queue.AddSquad(m_Squad, {m_sPrefab}, side, 0, WADE_OS_ELayout.LINE, 1);
	}
}
