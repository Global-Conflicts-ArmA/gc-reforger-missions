//! Insurgency: a machine gun car and a few men who watch a road. Another one appears somewhere else after it is gone.
class WADE_INS_Checkpoint : WADE_INS_Secret
{
	protected static const float WAKE = 900;
	protected static const float SLEEP = 1300;
	protected static const float REACH = 120;
	protected static const float CLEAR_AFTER = 10;

	protected ref WADE_INS_Squad m_Squad;
	protected ref WADE_INS_GunTruck m_Truck = new WADE_INS_GunTruck();
	protected float m_fHeading;
	protected int m_iMen;
	protected float m_fQuiet;
	protected bool m_bCleared;

	//------------------------------------------------------------------------------------------------
	void Set(float heading, int men)
	{
		m_fHeading = heading;
		m_iMen = men;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Squad GetSquad()
	{
		return m_Squad;
	}

	//------------------------------------------------------------------------------------------------
	override bool IsOpen()
	{
		return !m_bCleared;
	}

	//------------------------------------------------------------------------------------------------
	override float GetWeight()
	{
		return 0.6;
	}

	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Insurgent roadblock";
	}

	//------------------------------------------------------------------------------------------------
	override protected int GetColor()
	{
		return WADE_INS_Map.STRONGHOLD;
	}

	//------------------------------------------------------------------------------------------------
	override void Update()
	{
		if (m_bCleared)
			return;

		float distance = m_Director.GetPlayers().GetDistance(m_vPlace);
		if (!m_Squad)
		{
			if (distance < WAKE)
			{
				m_Squad = new WADE_INS_Squad(m_Director, m_iMen, m_vPlace, 25, WADE_INS_EOrder.HOLD, m_vPlace);
				m_Truck.Park(m_vPlace, m_fHeading);
			}

			return;
		}

		m_Squad.Update();
		m_Truck.Man(m_Squad);
		if (distance > SLEEP)
		{
			m_iMen = m_Squad.CountLeft() - m_Truck.Leave();
			m_Squad.Remove();
			m_Squad = null;
			return;
		}

		if (m_Squad.CountWaiting() > 0 || !m_Truck.IsOut() || m_Squad.CountFitNear(m_vPlace, REACH) > 0)
		{
			m_fQuiet = 0;
			return;
		}

		m_fQuiet += 1;
		if (m_fQuiet < CLEAR_AFTER)
			return;

		m_bCleared = true;
		Forget();
		m_Director.AddStray(m_Squad);
		m_Squad = null;
		m_Director.OnCheckpointCleared(this);
	}
}
