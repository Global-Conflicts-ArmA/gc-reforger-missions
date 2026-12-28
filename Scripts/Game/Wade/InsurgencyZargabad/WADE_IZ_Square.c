//! Insurgency on Zargabad: a square of 100 by 100 meters. Players and insurgents count as inside within 50 meters of the middle. Its insurgents exist only while players are near.
class WADE_IZ_Square
{
	protected static const float HALF = 50;
	protected static const float LOW = 30; // Players higher than this don't take a square

	protected WADE_IZ_DirectorComponent m_Director;
	protected GC_MapShapeComponent m_Shape;
	protected vector m_vCenter;
	protected float m_fWake;
	protected int m_iHouse;
	protected int m_iPatrol;
	protected bool m_bCar;
	protected bool m_bArmor;
	protected bool m_bAwake;
	protected bool m_bTaken; // Since the players came
	protected bool m_bRed = true;
	protected float m_fDistance = float.MAX;
	protected ref array<ref WADE_IZ_Squad> m_aSquads = {};

	//------------------------------------------------------------------------------------------------
	//! \param[in] wake insurgents appear when a player is this close to the middle
	void WADE_IZ_Square(WADE_IZ_DirectorComponent director, IEntity marker, float wake, bool armor)
	{
		m_Director = director;
		m_vCenter = WADE_INS_Tools.Ground(marker.GetOrigin()); // Markers lie at sea level
		m_fWake = wake;
		m_Shape = GC_MapShapeComponent.Cast(marker.FindComponent(GC_MapShapeComponent));

		WADE_IZ_Settings settings = director.GetSettings();
		m_iHouse = Math.RandomIntInclusive(4, 7);
		if (WADE_INS_Tools.Chance(settings.m_iPatrol * 0.01))
			m_iPatrol = Math.RandomIntInclusive(8, 11);

		m_bCar = WADE_INS_Tools.Chance(settings.m_iCar * 0.01);
		m_bArmor = armor && WADE_INS_Tools.Chance(settings.m_iArmor * 0.01);
		Paint();
	}

	//------------------------------------------------------------------------------------------------
	//! One flat color, no outline.
	protected void Paint()
	{
		if (!m_Shape)
			return;

		if (m_bRed)
			m_Shape.SetStyle(0, 1, false, true, WADE_INS_Map.HOSTILE);
		else
			m_Shape.SetStyle(0, 1, false, true, WADE_INS_Map.LIBERATED);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetRed(bool red)
	{
		if (red == m_bRed)
			return;

		m_bRed = red;
		Paint();
	}

	//------------------------------------------------------------------------------------------------
	bool IsRed()
	{
		return m_bRed;
	}

	//------------------------------------------------------------------------------------------------
	bool IsAwake()
	{
		return m_bAwake;
	}

	//------------------------------------------------------------------------------------------------
	vector GetCenter()
	{
		return m_vCenter;
	}

	//------------------------------------------------------------------------------------------------
	vector GetRandomPlace()
	{
		return WADE_INS_Tools.Ground(m_vCenter + Vector(Math.RandomFloat(-HALF, HALF), 0, Math.RandomFloat(-HALF, HALF)));
	}

	//------------------------------------------------------------------------------------------------
	//! The corners don't count, as in the Arma 3 mission.
	bool Contains(vector place)
	{
		return vector.DistanceXZ(place, m_vCenter) < HALF;
	}

	//------------------------------------------------------------------------------------------------
	float GetDistance()
	{
		return m_fDistance;
	}

	//------------------------------------------------------------------------------------------------
	//! Distance from the nearest player to the square, or to one of its men if one is closer.
	void Measure()
	{
		m_fDistance = m_Director.GetDistance(m_vCenter);
		foreach (WADE_IZ_Squad squad : m_aSquads)
		{
			foreach (IEntity man : squad.GetMen())
			{
				if (man)
					m_fDistance = Math.Min(m_fDistance, m_Director.GetDistance(man.GetOrigin()));
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	bool IsNear()
	{
		return m_fDistance < m_fWake;
	}

	//------------------------------------------------------------------------------------------------
	//! How many insurgents the square has, or will have once it wakes.
	int CountFighters()
	{
		if (!m_bAwake)
		{
			int planned = m_iHouse + m_iPatrol;
			if (m_bCar)
				planned += 2;

			if (m_bArmor)
				planned += 3;

			return planned;
		}

		int count;
		foreach (WADE_IZ_Squad squad : m_aSquads)
		{
			count += squad.CountLeft();
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	array<ref WADE_IZ_Squad> GetSquads()
	{
		return m_aSquads;
	}

	//------------------------------------------------------------------------------------------------
	void Wake()
	{
		m_bAwake = true;
		m_bTaken = false;
		AddSquad(WADE_IZ_EJob.HOUSE, m_iHouse);
		AddSquad(WADE_IZ_EJob.PATROL, m_iPatrol);
		if (m_bCar)
			AddSquad(WADE_IZ_EJob.CAR, 1);

		if (m_bArmor)
			AddSquad(WADE_IZ_EJob.ARMOR, 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddSquad(WADE_IZ_EJob job, int men)
	{
		if (men > 0)
			m_aSquads.Insert(new WADE_IZ_Squad(m_Director, this, job, men));
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody comes back to a square the platoon has taken. The others keep their survivors.
	void Sleep()
	{
		m_bAwake = false;
		m_iHouse = 0;
		m_iPatrol = 0;
		m_bCar = false;
		m_bArmor = false;
		foreach (WADE_IZ_Squad squad : m_aSquads)
		{
			int left = squad.Remove();
			if (m_bTaken || left == 0)
				continue;

			switch (squad.GetJob())
			{
				case WADE_IZ_EJob.HOUSE: m_iHouse = left; break;
				case WADE_IZ_EJob.PATROL: m_iPatrol = left; break;
				case WADE_IZ_EJob.CAR: m_bCar = true; break;
				case WADE_IZ_EJob.ARMOR: m_bArmor = true; break;
			}
		}

		m_aSquads.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! The next squad that still has somebody to put into the world.
	WADE_IZ_Squad FindWaiting()
	{
		foreach (WADE_IZ_Squad squad : m_aSquads)
		{
			if (squad.IsWaiting())
				return squad;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second while awake. Red as long as insurgents are inside, green once players took it.
	void Update()
	{
		foreach (WADE_IZ_Squad squad : m_aSquads)
		{
			squad.Update();
		}

		if (!m_bTaken)
		{
			if (FindWaiting() || !m_Director.IsPlayerInside(this, LOW) || m_Director.IsFighterInside(this))
				return;

			m_bTaken = true;
		}

		SetRed(m_Director.IsFighterInside(this));
	}
}
