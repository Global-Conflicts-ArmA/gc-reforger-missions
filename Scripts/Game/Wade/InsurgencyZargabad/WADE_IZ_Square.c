//! Insurgency on Zargabad: a square of 100 by 100 meters. Players and insurgents count as inside within 50 meters of the middle.
//! Men stand in its houses, and some squares also have a patrol or a vehicle. The director wakes the squares closest to the players.
class WADE_IZ_Square : WADE_INS_Square
{
	protected static const float LOW = 30; // Players higher than this don't take a square

	protected float m_fWake = 750;
	protected int m_iPatrol;
	protected bool m_bCar;
	protected bool m_bArmor;
	protected bool m_bAwake;
	protected float m_fDistance = float.MAX;
	protected ref WADE_INS_Squad m_Patrol;
	protected ref WADE_IZ_CrewSquad m_Car;
	protected ref WADE_IZ_CrewSquad m_Armor;

	//------------------------------------------------------------------------------------------------
	//! \param[in] wake insurgents appear when a player is this close to the middle
	void Set(float wake, bool armor)
	{
		WADE_IZ_Settings settings = WADE_IZ_DirectorComponent.Get().GetExtraSettings();
		m_fWake = wake;
		if (WADE_INS_Tools.Chance(settings.m_iPatrol * 0.01))
			m_iPatrol = Math.RandomIntInclusive(8, 11);

		m_bCar = WADE_INS_Tools.Chance(settings.m_iCar * 0.01);
		m_bArmor = armor && WADE_INS_Tools.Chance(settings.m_iArmor * 0.01);
	}

	//------------------------------------------------------------------------------------------------
	//! The same number of men as in Darksidesix's mission at the start, more or fewer as the morale of the insurgents changes.
	override protected int DecideMen()
	{
		int men = Math.RandomIntInclusive(4, 7) + m_iGuards;
		return Math.ClampInt(Math.Round(men * m_Director.GetMorale().GetStrength()), 1, 16);
	}

	//------------------------------------------------------------------------------------------------
	//! Those who come back come on foot.
	override void FillAgain()
	{
		m_iPatrol = 0;
		m_bCar = false;
		m_bArmor = false;
		super.FillAgain();
	}

	//------------------------------------------------------------------------------------------------
	bool IsAwake()
	{
		return m_bAwake;
	}

	//------------------------------------------------------------------------------------------------
	float GetDistance()
	{
		return m_fDistance;
	}

	//------------------------------------------------------------------------------------------------
	bool IsNear()
	{
		return m_fDistance < m_fWake;
	}

	//------------------------------------------------------------------------------------------------
	//! Every squad of the square that is in the world.
	void GetSquads(notnull array<WADE_INS_Squad> squads)
	{
		if (m_Squad)
			squads.Insert(m_Squad);

		GetExtras(squads);
	}

	//------------------------------------------------------------------------------------------------
	//! The patrol and the crews.
	void GetExtras(notnull array<WADE_INS_Squad> squads)
	{
		if (m_Patrol)
			squads.Insert(m_Patrol);

		if (m_Car)
			squads.Insert(m_Car);

		if (m_Armor)
			squads.Insert(m_Armor);
	}

	//------------------------------------------------------------------------------------------------
	//! Distance from the nearest player to the square, or to one of its men if one is closer.
	void Measure()
	{
		m_fDistance = m_Director.GetPlayers().GetDistance(m_vCenter);
		array<WADE_INS_Squad> squads = {};
		GetSquads(squads);
		foreach (WADE_INS_Squad squad : squads)
		{
			m_fDistance = Math.Min(m_fDistance, m_Director.GetPlayers().GetDistance(squad.GetPosition()));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! How many insurgents the square has, or will have once it wakes.
	int CountFighters()
	{
		if (!m_bAwake)
		{
			if (m_iMen < 0)
				m_iMen = DecideMen();

			int planned = m_iMen + m_iPatrol;
			if (m_bCar)
				planned += 2;

			if (m_bArmor)
				planned += 3;

			return planned;
		}

		array<WADE_INS_Squad> squads = {};
		GetSquads(squads);
		int count;
		foreach (WADE_INS_Squad squad : squads)
		{
			count += squad.CountLeft();
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	void WakeUp()
	{
		m_bAwake = true;
		m_fQuiet = 0;
		if (m_iMen < 0)
			m_iMen = DecideMen();

		m_Squad = new WADE_IZ_HouseSquad(m_Director, m_iMen, m_vCenter, m_fHalf, WADE_INS_EOrder.HOLD, m_vCenter);
		if (m_iPatrol > 0)
			m_Patrol = new WADE_INS_Squad(m_Director, m_iPatrol, m_vCenter, m_fHalf, WADE_INS_EOrder.WALK, m_vCenter);

		if (m_bCar)
			m_Car = MakeCrew(WADE_IZ_Prefabs.GetCar());

		if (m_bArmor)
			m_Armor = MakeCrew(WADE_IZ_Prefabs.ARMOR);
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_IZ_CrewSquad MakeCrew(ResourceName vehicle)
	{
		WADE_IZ_CrewSquad crew = new WADE_IZ_CrewSquad(m_Director, 1, m_vCenter, m_fHalf, WADE_INS_EOrder.WALK, m_vCenter);
		crew.SetVehicle(vehicle);
		return crew;
	}

	//------------------------------------------------------------------------------------------------
	//! The survivors are back when players are.
	void FallAsleep()
	{
		m_bAwake = false;
		if (m_Squad)
		{
			m_iMen = m_Squad.CountLeft();
			m_Squad.Remove();
		}

		m_iPatrol = 0;
		if (m_Patrol)
		{
			m_iPatrol = m_Patrol.CountLeft();
			m_Patrol.Remove();
		}

		m_bCar = m_Car && m_Car.CanReturn();
		if (m_Car)
			m_Car.Remove();

		m_bArmor = m_Armor && m_Armor.CanReturn();
		if (m_Armor)
			m_Armor.Remove();

		m_Squad = null;
		m_Patrol = null;
		m_Car = null;
		m_Armor = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second. Turns green once players hold it and no insurgent is inside, whichever square he belongs to.
	override void Update()
	{
		if (m_bClear || !m_bAwake)
			return;

		array<WADE_INS_Squad> squads = {};
		GetSquads(squads);
		int waiting;
		int fit;
		foreach (WADE_INS_Squad squad : squads)
		{
			squad.Update();
			waiting += squad.CountWaiting();
			fit += squad.CountFit();
		}

		if (waiting > 0 || !IsPlayerInside() || m_Director.IsEnemyNear(m_vCenter, m_fHalf))
		{
			m_fQuiet = 0;
			return;
		}

		// Men of this square who are still on their feet elsewhere may be on their way back.
		if (fit > 0)
			m_fQuiet += 0.15;
		else
			m_fQuiet += 1;

		if (m_fQuiet >= CLEAR_AFTER)
			SetClear();
	}

	//------------------------------------------------------------------------------------------------
	//! The corners don't count, and neither do players in the air.
	override protected bool IsPlayerInside()
	{
		foreach (WADE_INS_Player player : m_Director.GetPlayers().GetAll())
		{
			if (vector.DistanceXZ(player.m_vPosition, m_vCenter) > m_fHalf)
				continue;

			vector ground = WADE_INS_Tools.Ground(player.m_vPosition);
			if (player.m_vPosition[1] - ground[1] < LOW)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void SetClear()
	{
		m_bAwake = false;
		m_Director.AddStray(m_Patrol);
		m_Director.AddStray(m_Car);
		m_Director.AddStray(m_Armor);
		m_Patrol = null;
		m_Car = null;
		m_Armor = null;
		super.SetClear();
	}
}
