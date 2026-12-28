//! Insurgency: a camp in the hills with a machine gun truck. Several camps stand on the map, insurgents hold only some of them.
class WADE_INS_Stronghold : WADE_INS_Secret
{
	protected static const float WAKE = 1000; // Nobody notices men appear from this far
	protected static const float SLEEP = 1500;
	protected static const float REACH = 160;
	protected static const float CLEAR_AFTER = 12;

	protected ref WADE_INS_Squad m_Squad;
	protected ref WADE_INS_GunTruck m_Truck = new WADE_INS_GunTruck();
	protected int m_iMen;
	protected bool m_bCleared;
	protected float m_fQuiet;
	protected float m_fRelief = -1; // Seconds until help arrives

	//------------------------------------------------------------------------------------------------
	void SetMen(int men)
	{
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
		return 1.5;
	}

	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Insurgent camp";
	}

	//------------------------------------------------------------------------------------------------
	override protected int GetColor()
	{
		return WADE_INS_Map.STRONGHOLD;
	}

	//------------------------------------------------------------------------------------------------
	override protected string GetIcon()
	{
		return "strong-point";
	}

	//------------------------------------------------------------------------------------------------
	protected void Wake()
	{
		m_Squad = new WADE_INS_Squad(m_Director, m_iMen, m_vPlace, 45, WADE_INS_EOrder.HOLD, m_vPlace);
		m_Truck.Park(WADE_INS_Tools.Offset(m_vPlace, Math.RandomFloat(0, 360), 22), Math.RandomFloat(0, 360));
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
				Wake();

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

		UpdateRelief(distance);
		if (distance > REACH || m_Squad.CountWaiting() > 0 || m_Squad.CountFitNear(m_vPlace, REACH) > 1)
		{
			m_fQuiet = 0;
			return;
		}

		// Men who are still on their feet elsewhere may be on their way back.
		if (m_Squad.CountFit() > 1)
			m_fQuiet += 0.15;
		else
			m_fQuiet += 1;

		if (m_fQuiet < CLEAR_AFTER)
			return;

		m_bCleared = true;
		Forget();
		m_Director.GetMap().Mark(m_sName + "_Cleared", "strong-point", WADE_INS_Map.CLEAR, m_vPlace, "Camp cleared");
		m_Director.AddStray(m_Squad);
		m_Director.OnStrongholdCleared(this);
	}

	//------------------------------------------------------------------------------------------------
	//! Friends nearby hear the fight and come over, once.
	protected void UpdateRelief(float distance)
	{
		if (m_fRelief == 0)
			return;

		if (m_fRelief < 0)
		{
			if (distance < 350 && m_Squad.CountWaiting() == 0 && m_Squad.CountLeft() < m_iMen)
				m_fRelief = Math.RandomFloat(60, 200);

			return;
		}

		m_fRelief = Math.Max(m_fRelief - 1, 0);
		if (m_fRelief == 0)
			m_Director.Attack(m_vPlace, Math.RandomIntInclusive(5, 8));
	}
}
