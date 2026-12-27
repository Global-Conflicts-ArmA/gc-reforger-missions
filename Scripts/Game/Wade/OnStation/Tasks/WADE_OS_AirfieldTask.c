//! The airfield itself is the target. The crews defend their own fuel, ammunition and friends.
class WADE_OS_AirfieldTask : WADE_OS_Task
{
	protected ref array<vector> m_aStarts = {};
	protected int m_iWave;
	protected float m_fShell = 6;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_AirfieldTask()
	{
		SetName("airfield", "Airfield Under Attack", WADE_OS_EKind.DEFEND);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		vector base = GetFlight().GetBase();
		if (vector.DistanceXZ(GetFlight().Where(), base) > 7000)
			return false;

		m_vFocus = base;
		float first = Math.RandomFloat(0, 360);
		for (int i = 0; i < 24 && m_aStarts.Count() < 3; i++)
		{
			float heading = first + i * 52;
			vector start = WADE_OS_Tools.Offset(base, heading, Math.RandomFloat(780, 950));
			if (WADE_OS_Tools.IsWater(start) || WADE_OS_Tools.IsWater(WADE_OS_Tools.Offset(base, heading, 500)) || WADE_OS_Tools.SlopeAt(start, 8) > 0.45)
				continue;

			m_aStarts.Insert(WADE_OS_Tools.FindSpot(start, 15));
		}

		return m_aStarts.Count() >= 2;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_sCaller = "Saber Main";
		m_vFriends = m_vFocus;
		Note("friends", m_vFocus, "Airfield");
		Call("Saber flight, Main, emergency! We are taking mortar fire on the airfield and there are people in the woods outside the wire. Drop whatever you're doing and get back here!");
		Brief("The airfield is under attack. Mortar rounds are landing near " + Link("friends", "the flight line") + " and enemy infantry is moving toward the wire.",
			"Fly back and stop the attackers in the woods outside the airfield before they reach the aircraft.",
			"The gun towers around the field are ours. Fuel and ammunition stay available, but landing under fire is your own risk.");
		SendWave();
	}

	//------------------------------------------------------------------------------------------------
	protected void SendWave()
	{
		vector start = m_aStarts[m_iWave % m_aStarts.Count()];
		m_iWave++;
		vector goal = WADE_OS_Tools.Toward(m_vFocus, start, 120);
		for (int i = 0; i < 2; i++)
		{
			vector from = WADE_OS_Tools.Offset(start, WADE_OS_Tools.HeadingTo(m_vFocus, start) + 90, i * 45);
			SendEnemyTeam("attackers " + m_iWave + " " + i, Scale(6), from, goal);
		}

		Note("wave" + m_iWave, start, "Attackers");
		SayAs("Tower", "Tower here. Group of armed men, " + WADE_OS_Tools.Compass(m_vFocus, start) + " of the field, " + WADE_OS_Tools.Range(vector.DistanceXZ(m_vFocus, start)) + " out and closing.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnUpdate(float seconds)
	{
		if (m_iWave == 0)
			return;

		if (!m_bFight)
			StartFight();

		m_fShell -= 1;
		if (m_fShell <= 0 && m_fClock < 240)
		{
			m_fShell = Math.RandomFloat(14, 30);
			// Loud and close, but never on the pads.
			vector impact = WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), Math.RandomFloat(230, 380));
			Shell(impact, 20);
		}

		foreach (WADE_OS_Squad team : m_aEnemies)
		{
			if (Every("press " + team.m_sName, 60) && team.Alive() > 0)
				team.Attack(WADE_OS_Tools.Toward(m_vFocus, team.Where(), 60), 15);
		}

		if (Lasts("inside", CountEnemiesNear(m_vFocus, 170) > 2, 60))
		{
			Lose("Saber Main", "They're on the flight line... we're pushing them out, but we've lost fuel, ammunition and good people. This should not have happened.");
			return;
		}

		if (!AreEnemiesBeaten(0.2) || StageTime() < 40)
			return;

		if (m_iWave < 3)
		{
			SendWave();
			Next(APPROACH);
			return;
		}

		Win("Saber Main", Any({"Tower reports no more movement outside the wire. The airfield is safe. Good to have you home, Saber.", "That's the last of them. A few holes in the grass, nothing else. Main thanks you, Saber."}));
	}
}
