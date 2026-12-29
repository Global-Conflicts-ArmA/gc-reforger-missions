//! Bring a scout to a hill above an enemy camp, without anyone in the camp noticing.
class WADE_OS_ScoutInsertTask : WADE_OS_Task
{
	protected static const float EARS = 750; // Meters around the camp where a high helicopter is noticed
	protected vector m_vCamp;
	protected vector m_vGoal;
	protected ref WADE_OS_Passenger m_Scout;
	protected float m_fNoticed;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_ScoutInsertTask()
	{
		SetName("scoutinsert", "Drop-Off", WADE_OS_EKind.LANDING);
		m_fLimit = 2100;
		m_eWant = WADE_OS_EWant.LAND;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Ghost 3";
		if (!PlanPlace(WADE_OS_ESite.FIELD, 1500, 5000))
			return false;

		m_vGoal = m_vFocus;
		if (!PlanSecond(WADE_OS_ESite.CAMP, 800, 1500, m_vCamp))
			return false;

		vector start;
		if (!PlanSecond(WADE_OS_ESite.FIELD, 1800, 5500, start) || vector.DistanceXZ(start, m_vCamp) < 1500)
			return false;

		m_vFocus = start;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float heading = Math.RandomFloat(0, 360);
		AddRide(m_US, "scout truck", WADE_OS_Prefabs.US_HUMVEE_CARGO, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, heading, 27), 8, 2.5), heading + 90, false);
		m_Scout = AddPassenger("Ghost 3", m_US.m_sSharpshooter, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, heading, 21), 4), heading + 180);
		AddProp(WADE_OS_Prefabs.TENT_BARRACKS_RU, m_vCamp, heading);
		AddEnemyTeams("camp", Scale(8), m_vCamp, 30, heading);
		AddAirDefense(WADE_OS_Tools.Offset(m_vCamp, heading, 35), heading);

		Note("scout", m_vFocus, "Ghost 3");
		Note("goal", m_vGoal, "Drop-off");
		Note("camp", m_vCamp, "Enemy camp");
		Call("Saber, Ghost 3. One man, one rifle, too much luggage. I need a ride from " + Describe(m_vFocus) + " to a clearing at " + Describe(m_vGoal) + ". There's a camp close by that I'll be looking at for the next three days. If they hear you, those will be three very short days, over.");
		Brief("Ghost 3, a lone scout, waits at " + Link("scout", "this field") + ". He has to get to " + Link("goal", "a clearing") + " near " + Link("camp", "an enemy camp") + ".",
			"Pick him up, bring him to the clearing and leave again without waking the camp.",
			"Within " + EARS + " meters of the camp, stay below 50 meters and behind the hills. Do not shoot at the camp. Every second in plain view makes the guards more curious.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartFight()
	{
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsFailed()
	{
		if (m_Scout.IsLost())
		{
			Lose(WADE_OS_RadioComponent.BASE, "Ghost 3 is gone. We don't have many like him. Come home, Saber.");
			return true;
		}

		array<WADE_OS_Aircraft> crewed = {};
		GetFlight().ListCrewed(crewed);
		foreach (WADE_OS_Aircraft aircraft : crewed)
		{
			float distance = aircraft.DistanceTo(m_vCamp);
			if (distance < EARS && aircraft.GetHeight() > 50)
				m_fNoticed += 1;
			else if (distance < 350)
				m_fNoticed += 2;
		}

		if (m_fNoticed > 6 && Once("curious"))
			Main("Careful, Saber. The people in the camp are standing around and pointing at the sky. Get lower.");

		if (m_fNoticed < 20 && ShareAlive(m_aEnemies) > 0.9)
			return false;

		Lose(WADE_OS_RadioComponent.BASE, "The whole camp is awake, and they're sending patrols out. Nobody can hide next to that for three days. Mission canceled, Saber.");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (IsFailed() || !IsPickedUp(m_Scout))
			return;

		Say("I'm on. Low and slow, please. My mother thinks I work in an office.");
		Forget("scout");
		m_vFocus = m_vGoal;
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (IsFailed() || !IsSetDown(m_Scout, m_vGoal, 70))
			return;

		m_Scout.m_Squad.MoveTo(WADE_OS_Tools.Toward(m_vGoal, m_vCamp, 60), 8);
		Say("This is my stop. Leave the way you came, and stay low.");
		m_vFocus = WADE_OS_Tools.Offset(m_vGoal, WADE_OS_Tools.HeadingTo(m_vCamp, m_vGoal), 1100);
		m_eWant = WADE_OS_EWant.WAIT;
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (IsFailed())
			return;

		if (GetFlight().DistanceTo(m_vCamp) > 1500 || StageTime() > 180)
			Win("Ghost 3", "They're playing cards down there and nobody has looked up once. You were never here, Saber. Thank you.");
	}
}
