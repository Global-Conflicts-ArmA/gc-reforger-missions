//! Insurgency: prisoners, freed hostages and dead insurgents, and what happens when the platoon brings them to the airfield.
class WADE_INS_Custody
{
	protected static const float REACH = 25;
	protected static const float FROM_AFAR = 300;
	protected static const int MOST_DEAD = 60;
	protected static const int PAID_DEAD = 10; // More bodies than this bring no more points

	protected WADE_INS_DirectorComponent m_Director;
	protected ref array<IEntity> m_aPeople = {};
	protected ref array<IEntity> m_aDead = {};
	protected int m_iBrought;

	//------------------------------------------------------------------------------------------------
	void WADE_INS_Custody(WADE_INS_DirectorComponent director)
	{
		m_Director = director;
	}

	//------------------------------------------------------------------------------------------------
	void Add(IEntity person)
	{
		if (person && !m_aPeople.Contains(person))
			m_aPeople.Insert(person);
	}

	//------------------------------------------------------------------------------------------------
	void AddDead(IEntity person)
	{
		if (vector.DistanceXZ(person.GetOrigin(), m_Director.GetBase()) < FROM_AFAR)
			return;

		m_aDead.Insert(person);
		if (m_aDead.Count() > MOST_DEAD)
			m_aDead.RemoveOrdered(0);
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second.
	void Update()
	{
		vector point = m_Director.GetHoldingPoint();
		for (int i = m_aPeople.Count() - 1; i >= 0; i--)
		{
			IEntity person = m_aPeople[i];
			WADE_INS_PersonComponent about = WADE_INS_PersonComponent.Find(person);
			if (!about || !WADE_INS_Tools.IsAlive(person))
			{
				if (about && (about.GetPerson() == WADE_INS_EPerson.HOSTAGE || about.GetPerson() == WADE_INS_EPerson.PILOT))
					m_Director.AddScore(-20);

				m_aPeople.Remove(i);
				continue;
			}

			if (vector.Distance(person.GetOrigin(), point) > REACH)
				continue;

			m_aPeople.Remove(i);
			about.SetDone();
			Receive(about.GetPerson());
		}

		for (int j = m_aDead.Count() - 1; j >= 0; j--)
		{
			IEntity body = m_aDead[j];
			if (body && vector.Distance(body.GetOrigin(), point) > REACH)
				continue;

			m_aDead.Remove(j);
			if (!body)
				continue;

			m_iBrought++;
			if (m_iBrought <= PAID_DEAD)
				m_Director.AddScore(5);

			if (WADE_INS_Tools.Chance(0.25))
				m_Director.GetIntel().Give("Papers sewn into the clothes of a dead insurgent", 250, 750);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Receive(WADE_INS_EPerson person)
	{
		if (person == WADE_INS_EPerson.HOSTAGE)
		{
			m_Director.AddScore(70);
			m_Director.GetMorale().ChangeSupport(3);
			m_Director.GetIntel().Log("The hostage is safe at the base.");
			WADE_INS_Tools.Tell("Hostage safe", "The hostage is safe at the base. Good work.");
			m_Director.GetIntel().Give("The freed hostage remembers what the guards talked about", 100, 300);
			return;
		}

		if (person == WADE_INS_EPerson.PILOT)
		{
			m_Director.AddScore(60);
			m_Director.GetMorale().ChangeSupport(4);
			m_Director.GetIntel().Log("The pilot is safe at the base.");
			WADE_INS_Tools.Tell("Pilot safe", "The pilot is safe at the base. Good work.");
			return;
		}

		if (person == WADE_INS_EPerson.LEADER)
		{
			m_Director.AddScore(50);
			m_Director.GetIntel().Log("The insurgent commander is in custody.");
			m_Director.GetIntel().Give("The captured commander gives up a location", 40, 120);
			m_Director.GetIntel().Give("The captured commander gives up another location", 40, 150);
			return;
		}

		m_Director.AddScore(30);
		m_Director.GetIntel().Give("A prisoner talks", 40, 200);
	}
}
