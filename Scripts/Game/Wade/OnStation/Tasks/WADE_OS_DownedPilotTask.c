//! A pilot hides in the woods while the enemy searches for him. There is room for him on the skid.
class WADE_OS_DownedPilotTask : WADE_OS_Task
{
	protected vector m_vAid;
	protected ref WADE_OS_Passenger m_Pilot;
	protected int m_iTeams;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_DownedPilotTask()
	{
		SetName("downedpilot", "Downed Pilot", WADE_OS_EKind.LANDING);
		m_fLimit = 1800;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Viper 2";
		return PlanPlace(WADE_OS_ESite.FIELD) && PlanSecond(WADE_OS_ESite.FIELD, 1300, 4000, m_vAid);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		vector hide = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), 34), 12);
		m_vFriends = hide;
		m_Pilot = AddPassenger("Viper 2", WADE_OS_Prefabs.US_PILOT, hide, 0);
		m_Pilot.m_Squad.m_fProtected = 420;
		vector wreck = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), 260), 25, 3);
		Smoke(WADE_OS_Prefabs.FIRE_LARGE, wreck, 1500);
		SendSearchers();
		AddAidStation(m_vAid, Math.RandomFloat(0, 360));

		Note("pilot", hide, "Viper 2");
		Note("aid", m_vAid, "Aid station");
		Call("Any station, any station, this is Viper 2. I ejected, I'm on the ground near " + Describe(m_vFocus) + ", hiding in the bushes. I can hear them talking. They're looking for me. I'm whispering, so please be close.");
		Brief("A jet pilot, callsign Viper 2, ejected and hides near " + Link("pilot", "this field") + ". Enemy soldiers are searching the woods around him.",
			"Keep the searchers away from him, land in the field and pick him up. Then take him to " + Link("aid", "the aid station") + ".",
			"He runs to you when you have landed within 50 meters. One crew can cover while the other one lands. He rides on the skid, so fly like you have an egg on board.");
	}

	//------------------------------------------------------------------------------------------------
	protected void SendSearchers()
	{
		m_iTeams++;
		vector from = WADE_OS_Tools.Offset(m_vFriends, Math.RandomFloat(0, 360), Math.RandomFloat(270, 360));
		SendEnemyTeam("searchers " + m_iTeams, Scale(5), from, m_vFriends).SetPace(EMovementType.WALK);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsPilotLost()
	{
		if (!m_Pilot.IsLost())
			return false;

		Lose(WADE_OS_RadioComponent.BASE, "His radio is still on, but he isn't. We've lost Viper 2. Come home, Saber.");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (IsPilotLost() || !IsCrewNear(m_vFocus, 2000))
			return;

		SendSearchers();
		Say("Rotors! I hear rotors! They hear them too, they're running now. Watch the tree line!");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (IsPilotLost())
			return;

		PressAttack(m_vFriends, 45);
		m_eWant = WADE_OS_EWant.KILL;
		if (CountEnemiesNear(m_vFriends, 200) < 2)
			m_eWant = WADE_OS_EWant.LAND;

		if (IsCrewNear(m_vFriends, 500) && Once("smoke"))
		{
			Smoke(WADE_OS_Prefabs.SMOKE_PURPLE, WADE_OS_Tools.Toward(m_vFriends, m_vFocus, 6), 240);
			Say("Purple smoke, that's me! I'll run as soon as you're on the ground!");
		}

		if (m_iTeams < 4 && StageTime() > 60 * (m_iTeams - 1))
			SendSearchers();

		if (!IsPickedUp(m_Pilot))
			return;

		Say("I'm on! I'm holding on to everything I can find! Go, go, go!");
		Forget("pilot");
		m_vFocus = m_vAid;
		m_eWant = WADE_OS_EWant.LAND;
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (IsPilotLost() || !IsSetDown(m_Pilot, m_vAid, 70))
			return;

		Win(m_sCaller, "Solid ground. I've never been so happy to see a tent. You people are crazy, and I love you. Viper 2 out.");
	}
}
