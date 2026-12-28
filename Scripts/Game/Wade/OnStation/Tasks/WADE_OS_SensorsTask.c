//! Buried sensors report footsteps in several places. Not everything with feet is an enemy.
class WADE_OS_SensorsTask : WADE_OS_Task
{
	protected ref array<vector> m_aSensors = {};
	protected ref array<int> m_aScenes = {};
	protected int m_iSensor;
	protected ref WADE_OS_Squad m_Walkers;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_SensorsTask()
	{
		SetName("sensors", "Footsteps", WADE_OS_EKind.RECON);
		m_bSecret = true;
		m_fLimit = 1800;
		m_eWant = WADE_OS_EWant.LOOK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		if (!PlanPlace(WADE_OS_ESite.CROSSING))
			return false;

		array<WADE_OS_Site> sites = {};
		GetSites().PickMany(WADE_OS_ESite.CROSSING, m_vFocus, 3000, 700, 2, sites);
		GetSites().PickMany(WADE_OS_ESite.FIELD, m_vFocus, 3000, 700, 4, sites);
		if (sites.Count() < 4)
			return false;

		foreach (int index, WADE_OS_Site site : sites)
		{
			m_aSensors.Insert(WADE_OS_Tools.FindSpot(site.m_vPlace, 10));
			m_aScenes.Insert(index % 3);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		for (int i = m_aScenes.Count() - 1; i > 0; i--)
		{
			m_aScenes.SwapItems(i, Math.RandomInt(0, i + 1));
		}

		Call("Saber flight, Main. The ground sensors are going crazy today. Something walks past them, they ring, and I have nobody else to send. I'll give you one alarm after another. Tell me what's there, and use your head before you use your guns. First alarm is at " + Describe(m_aSensors[0]) + ", over.");
		Brief("Buried sensors around " + GetSites().Around(m_vFocus) + " report footsteps. Main sends you from one alarm to the next.",
			"Fly to each alarm and find out who is there. Stop enemy soldiers. Leave everyone else alone.",
			"Farmers carry tools, soldiers carry rifles. Our own patrols wear American uniforms and are not always where they should be.");
		RingAlarm();
	}

	//------------------------------------------------------------------------------------------------
	protected void RingAlarm()
	{
		m_vFocus = m_aSensors[m_iSensor];
		vector place = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Scatter(m_vFocus, 70), 15);
		int scene = m_aScenes[m_iSensor];
		if (scene == 0)
		{
			m_Walkers = AddEnemies("infiltrators " + m_iSensor, m_Enemy.Squad(Scale(6)), place, Math.RandomFloat(0, 360), WADE_OS_ELayout.FILE, 5);
			m_Walkers.HoldFire(false);
		}
		else if (scene == 1)
		{
			m_Walkers = AddCivilians("farmers " + m_iSensor, 4, place, 8);
		}
		else
		{
			m_Walkers = AddFriends(GetCallsign(), m_US.Guards(5), place, Math.RandomFloat(0, 360), WADE_OS_ELayout.FILE, 5);
		}

		m_Walkers.SetPace(EMovementType.WALK);
		m_Walkers.Roam(place, 45);
		Note("alarm", m_vFocus, "Alarm " + (m_iSensor + 1));
		if (m_iSensor > 0)
			Main(Any({"Next alarm: " + Describe(m_vFocus) + ". Several people on foot.", "Another one, " + Describe(m_vFocus) + ". Footsteps, more than one person."}));

		m_bSecret = true;
		m_eWant = WADE_OS_EWant.LOOK;
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		vector walkers = m_Walkers.Where();
		m_vFocus = walkers;
		if (m_Walkers.IsReady() && m_Walkers.Share() < 0.75 && m_aScenes[m_iSensor] != 0)
		{
			Lose(WADE_OS_RadioComponent.BASE, "Cease fire! Saber, those were not enemies! Weapons safe, and come home. Right now.");
			return;
		}

		if (!IsSeen("alarm" + m_iSensor, walkers, 450, 5))
			return;

		Next(HOLD);
		int scene = m_aScenes[m_iSensor];
		if (scene == 0)
		{
			m_eWant = WADE_OS_EWant.KILL;
			m_bSecret = false;
			m_bFight = true;
			Note("alarm", walkers, "Enemy patrol");
			Main("Rifles and green uniforms, that's an enemy patrol, " + Grid(walkers) + ". You're cleared hot, Saber.");
		}
		else if (scene == 1)
		{
			m_eWant = WADE_OS_EWant.WAIT;
			Main(Any({"Farmers looking for a lost cow? Fine. Leave them alone and wave.", "Civilians, copy. They probably picked mushrooms on top of my sensor."}));
		}
		else
		{
			m_eWant = WADE_OS_EWant.WAIT;
			SayAs(m_Walkers.m_sName, Any({"Uh, Saber, this is " + m_Walkers.m_sName + ". Those are our footsteps. Please don't shoot.", "Saber, " + m_Walkers.m_sName + " here. That's us down here. We're a little off our route."}));
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		m_vFocus = m_Walkers.Where();
		if (m_aScenes[m_iSensor] == 0)
		{
			if (!m_Walkers.IsBroken(0.3))
				return;
		}
		else if (StageTime() < 6)
		{
			return;
		}

		Forget("alarm");
		m_iSensor++;
		if (m_iSensor < m_aSensors.Count())
		{
			RingAlarm();
			return;
		}

		Win(WADE_OS_RadioComponent.BASE, "Every sensor is quiet now, and only the right people had a bad day. Good judgment, Saber.");
	}
}
