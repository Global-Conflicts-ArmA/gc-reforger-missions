//! What can go on besides the caches.
enum WADE_INS_ESituation
{
	HOSTAGE,
	COMMANDER,
	TRUCK,
	MORTAR,
	MINEFIELD,
	CARBOMB,
	CRASH,
	CONVOY
}

//! Insurgency: a person held or hiding in a house somewhere in a hostile town.
class WADE_INS_Situation : WADE_INS_Secret
{
	protected static const float WAKE = 420;
	protected static const float SLEEP = 900;
	protected static const float CLOSE = 20; // Behind walls, so players can be this close

	protected IEntity m_Person;
	protected float m_fHeading;
	protected bool m_bOver;

	//------------------------------------------------------------------------------------------------
	WADE_INS_ESituation GetKind()
	{
		return WADE_INS_ESituation.HOSTAGE;
	}

	//------------------------------------------------------------------------------------------------
	//! What the radio says when this starts in the middle of the mission.
	string GetReport()
	{
		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! Insurgents of its own, if it has any.
	WADE_INS_Squad GetSquad()
	{
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Adds all of them.
	void CollectSquads(notnull array<WADE_INS_Squad> squads)
	{
		if (GetSquad())
			squads.Insert(GetSquad());
	}

	//------------------------------------------------------------------------------------------------
	void SetHeading(float heading)
	{
		m_fHeading = heading;
	}

	//------------------------------------------------------------------------------------------------
	override bool IsOpen()
	{
		return !m_bOver;
	}

	//------------------------------------------------------------------------------------------------
	override float GetWeight()
	{
		return 1.5;
	}

	//------------------------------------------------------------------------------------------------
	protected ResourceName GetPrefab()
	{
		return "";
	}

	//------------------------------------------------------------------------------------------------
	protected void OnAppeared()
	{
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateNear()
	{
	}

	//------------------------------------------------------------------------------------------------
	//! True for the character this is about.
	bool IsAbout(IEntity person)
	{
		return person && person == m_Person;
	}

	//------------------------------------------------------------------------------------------------
	//! The platoon has him, or he is dead.
	void Finish()
	{
		if (m_bOver)
			return;

		m_bOver = true;
		Forget();
	}

	//------------------------------------------------------------------------------------------------
	override void Update()
	{
		if (m_bOver)
			return;

		float distance = m_Director.GetPlayers().GetDistance(m_vPlace);
		if (!m_Person)
		{
			if (distance > WAKE || !m_Director.GetPlayers().IsHidden(m_vPlace, CLOSE))
				return;

			m_Person = WADE_INS_Tools.SpawnAt(GetPrefab(), m_vPlace, m_fHeading);
			if (m_Person)
				OnAppeared();

			return;
		}

		if (distance > SLEEP)
		{
			WADE_INS_Tools.Remove(m_Person);
			m_Person = null;
			return;
		}

		UpdateNear();
	}
}

//! Insurgency: a journalist the insurgents hold. The platoon brings the journalist to the airfield.
class WADE_INS_HostageSituation : WADE_INS_Situation
{
	protected float m_fAge;

	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Hostage";
	}

	//------------------------------------------------------------------------------------------------
	override string GetReport()
	{
		return "Insurgents have taken a journalist hostage.";
	}

	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetPrefab()
	{
		return "{6CA91774F879D8FE}worlds/Wade/Insurgency/Prefabs/INS_Hostage.et";
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAppeared()
	{
		m_fAge = 0;
	}

	//------------------------------------------------------------------------------------------------
	override protected void UpdateNear()
	{
		if (!WADE_INS_Tools.IsAlive(m_Person))
		{
			Finish();
			m_Director.AddScore(-20);
			return;
		}

		m_fAge += 1;
		if (m_fAge == 2)
			WADE_INS_Cuffs.Tie(m_Person);

		// Moved: somebody of the platoon is leading the hostage out.
		if (vector.Distance(m_Person.GetOrigin(), m_vPlace) < 6)
			return;

		m_Director.GetCustody().Add(m_Person);
		Finish();
	}
}

//! Insurgency: an insurgent commander in hiding. Worth more alive than dead.
class WADE_INS_CommanderSituation : WADE_INS_Situation
{
	protected static const float CORNERED = 14;

	protected float m_fAge;

	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Insurgent commander";
	}

	//------------------------------------------------------------------------------------------------
	override WADE_INS_ESituation GetKind()
	{
		return WADE_INS_ESituation.COMMANDER;
	}

	//------------------------------------------------------------------------------------------------
	override string GetReport()
	{
		return "An insurgent commander has come to the area.";
	}

	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetPrefab()
	{
		return "{CB18B258C5C17FFF}worlds/Wade/Insurgency/Prefabs/INS_Commander.et";
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAppeared()
	{
		// Stays in the room until somebody finds him.
		m_fAge = 0;
	}

	//------------------------------------------------------------------------------------------------
	override protected void UpdateNear()
	{
		if (!WADE_INS_Tools.IsAlive(m_Person))
		{
			// Whoever searches the body finds out who this was.
			Finish();
			m_Director.OnCommanderDown(m_vPlace);
			return;
		}

		m_fAge += 1;
		if (m_fAge == 2)
			WADE_INS_Tools.StopThinking(m_Person);

		if (WADE_INS_Cuffs.IsTied(m_Person))
		{
			m_Director.GetCustody().Add(m_Person);
			Finish();
			return;
		}

		if (m_fAge < 4 || m_Director.GetPlayers().GetDistance(m_Person.GetOrigin()) > CORNERED)
			return;

		WADE_INS_Cuffs.Surrender(m_Person);
		m_Director.GetCustody().Add(m_Person);
		Finish();
		m_Director.OnCommanderDown(m_vPlace);
	}
}

//! Insurgency: a supply truck its crew had to leave beside a road. The platoon drives it back to the airfield.
class WADE_INS_TruckSituation : WADE_INS_Situation
{
	protected static const float SOON = 700;
	protected static const float LATE = 1200;
	protected static const float HOME = 60;

	protected ref WADE_INS_Squad m_Squad;
	protected IEntity m_Truck;
	protected int m_iMen = 6;

	//------------------------------------------------------------------------------------------------
	override WADE_INS_ESituation GetKind()
	{
		return WADE_INS_ESituation.TRUCK;
	}

	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Abandoned supply truck";
	}

	//------------------------------------------------------------------------------------------------
	override string GetReport()
	{
		return "The crew of a supply truck had to leave it beside the road. Drive it back to the base before the insurgents take it apart.";
	}

	//------------------------------------------------------------------------------------------------
	override WADE_INS_Squad GetSquad()
	{
		return m_Squad;
	}

	//------------------------------------------------------------------------------------------------
	bool Place()
	{
		m_Truck = WADE_INS_Tools.SpawnOnGround(WADE_INS_Prefabs.SUPPLY_TRUCK, m_vPlace, m_fHeading);
		return m_Truck != null;
	}

	//------------------------------------------------------------------------------------------------
	override void Finish()
	{
		super.Finish();
		m_Director.AddStray(m_Squad);
		m_Squad = null;
	}

	//------------------------------------------------------------------------------------------------
	override void Update()
	{
		if (m_bOver)
			return;

		if (WADE_INS_Tools.IsWrecked(m_Truck))
		{
			Finish();
			m_Director.OnTruckLost();
			return;
		}

		if (vector.DistanceXZ(m_Truck.GetOrigin(), m_Director.GetHoldingPoint()) < HOME)
		{
			Finish();
			m_Director.OnTruckReturned();
			return;
		}

		float distance = m_Director.GetPlayers().GetDistance(m_vPlace);
		if (!m_Squad)
		{
			if (distance < SOON && m_iMen > 0)
				m_Squad = new WADE_INS_Squad(m_Director, m_iMen, m_vPlace, 60, WADE_INS_EOrder.HOLD, m_vPlace);

			return;
		}

		m_Squad.Update();
		if (distance < LATE)
			return;

		m_iMen = m_Squad.CountLeft();
		m_Squad.Remove();
		m_Squad = null;
	}
}
