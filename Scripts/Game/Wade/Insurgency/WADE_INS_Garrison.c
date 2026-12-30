//! Insurgency: a town the insurgents hold in strength. Everybody knows where it is. Help keeps coming until the platoon has broken it,
//! and more of it while the insurgents still have weapons caches.
class WADE_INS_Garrison
{
	static const float REACH = 250;
	protected static const float WAKE = 800;
	protected static const float SLEEP = 1300;
	protected static const float CLEAR_AFTER = 20;
	protected static const int BROKEN = 7; // Fewer than this can't hold the town
	protected static const int SQUAD = 6;

	protected WADE_INS_DirectorComponent m_Director;
	protected WADE_INS_Town m_Town;
	protected string m_sName;
	protected vector m_vPlace;
	protected ref array<ref WADE_INS_Squad> m_aSquads = {};
	protected ref array<ref WADE_INS_GunTruck> m_aTrucks = {};
	protected int m_iMen;
	protected int m_iStart;
	protected float m_fQuiet;
	protected float m_fUntilHelp;
	protected bool m_bCleared;

	//------------------------------------------------------------------------------------------------
	void WADE_INS_Garrison(WADE_INS_DirectorComponent director, WADE_INS_Town town, vector place, string name)
	{
		m_Director = director;
		m_Town = town;
		m_vPlace = place;
		m_sName = name;
		m_iMen = -1; // Not decided yet
		for (int i = 0; i < 2; i++)
		{
			m_aTrucks.Insert(new WADE_INS_GunTruck());
		}

		m_Director.GetMap().Circle(m_sName, place, REACH, WADE_INS_Map.STRONGHOLD);
		m_Director.GetMap().Mark(m_sName, "strong-point", WADE_INS_Map.STRONGHOLD, place, "Insurgent stronghold");
	}

	//------------------------------------------------------------------------------------------------
	vector GetPlace()
	{
		return m_vPlace;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Town GetTown()
	{
		return m_Town;
	}

	//------------------------------------------------------------------------------------------------
	bool IsOpen()
	{
		return !m_bCleared;
	}

	//------------------------------------------------------------------------------------------------
	void GetSquads(notnull array<WADE_INS_Squad> squads)
	{
		foreach (WADE_INS_Squad squad : m_aSquads)
		{
			squads.Insert(squad);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected float GetCrowd()
	{
		return Math.Clamp(m_Director.GetPlayers().Count() / 18.0, 0.5, 1.2) * m_Director.GetMorale().GetStrength();
	}

	//------------------------------------------------------------------------------------------------
	protected void Wake()
	{
		if (m_iMen < 0)
			m_iMen = Math.Round(30 * GetCrowd());

		m_iStart = m_iMen;
		m_fUntilHelp = Math.RandomFloat(60, 120);
		int left = m_iMen;
		while (left > 0)
		{
			WADE_INS_EOrder order = WADE_INS_EOrder.HOLD;
			if (m_aSquads.Count() % 2 == 1)
				order = WADE_INS_EOrder.WALK;

			int men = Math.Min(left, SQUAD);
			vector place = WADE_INS_Tools.Scatter(m_vPlace, 120);
			m_aSquads.Insert(new WADE_INS_Squad(m_Director, men, place, 60, order, place));
			left -= men;
		}

		foreach (WADE_INS_GunTruck truck : m_aTrucks)
		{
			truck.Park(WADE_INS_Tools.Scatter(m_vPlace, 110), Math.RandomFloat(0, 360));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void FallAsleep()
	{
		m_iMen = CountLeft();
		foreach (WADE_INS_GunTruck truck : m_aTrucks)
		{
			m_iMen -= truck.Leave();
		}

		foreach (WADE_INS_Squad squad : m_aSquads)
		{
			squad.Remove();
		}

		m_aSquads.Clear();

		// Those who are left get company while nobody is watching.
		m_iMen = Math.Max(m_iMen, BROKEN + 3);
		m_fQuiet = 0;
	}

	//------------------------------------------------------------------------------------------------
	protected int CountLeft()
	{
		int count;
		foreach (WADE_INS_Squad squad : m_aSquads)
		{
			count += squad.CountLeft();
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsComplete()
	{
		foreach (WADE_INS_Squad squad : m_aSquads)
		{
			if (squad.CountWaiting() > 0)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second.
	void Update()
	{
		if (m_bCleared)
			return;

		float distance = m_Director.GetPlayers().GetDistance(m_vPlace);
		if (m_aSquads.IsEmpty())
		{
			if (distance < WAKE)
				Wake();

			return;
		}

		foreach (WADE_INS_Squad squad : m_aSquads)
		{
			squad.Update();
		}

		for (int i = 0, count = Math.Min(m_aTrucks.Count(), m_aSquads.Count()); i < count; i++)
		{
			WADE_INS_GunTruck car = m_aTrucks[i];
			WADE_INS_Squad crew = m_aSquads[i];
			car.Man(crew);
		}

		if (distance > SLEEP)
		{
			FallAsleep();
			return;
		}

		if (!IsComplete())
			return;

		CallHelp();
		if (distance > REACH || m_Director.CountEnemiesNear(m_vPlace, REACH) >= BROKEN)
		{
			m_fQuiet = 0;
			return;
		}

		m_fQuiet += 1;
		if (m_fQuiet >= CLEAR_AFTER)
			SetClear();
	}

	//------------------------------------------------------------------------------------------------
	//! Friends from outside make up for losses.
	protected void CallHelp()
	{
		if (CountLeft() > m_iStart - 4)
			return;

		m_fUntilHelp -= 1;
		if (m_fUntilHelp > 0)
			return;

		m_fUntilHelp = Math.RandomFloat(110, 200) * m_Director.GetMorale().GetPause();
		float goal = (14 + 4 * m_Director.CountCachesLeft()) * GetCrowd();
		if (m_Director.CountEnemiesNear(m_vPlace, 700) < goal)
			m_Director.Attack(m_vPlace, Math.RandomIntInclusive(4, 7), 650);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetClear()
	{
		m_bCleared = true;
		m_Director.GetMap().RemoveCircle(m_sName);
		m_Director.GetMap().Unmark(m_sName);
		m_Director.GetMap().Mark(m_sName + "_Cleared", "strong-point", WADE_INS_Map.CLEAR, m_vPlace, "Stronghold broken");
		foreach (WADE_INS_Squad squad : m_aSquads)
		{
			m_Director.AddStray(squad);
		}

		m_aSquads.Clear();
		m_Director.OnGarrisonBroken(this);
	}
}
