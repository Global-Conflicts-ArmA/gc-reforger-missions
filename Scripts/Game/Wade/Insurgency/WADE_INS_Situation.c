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
	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Hostage";
	}

	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetPrefab()
	{
		return "{6CA91774F879D8FE}worlds/Wade/Insurgency/Prefabs/INS_Hostage.et";
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAppeared()
	{
		GetGame().GetCallqueue().CallLater(WADE_INS_Cuffs.Tie, 1500, false, m_Person);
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
	}
}
