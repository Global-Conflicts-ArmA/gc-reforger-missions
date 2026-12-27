//! Rocket launchers are being loaded within reach of the airfield. There is not much time.
class WADE_OS_RocketBatteryTask : WADE_OS_Task
{
	protected float m_fDeadline;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_RocketBatteryTask()
	{
		SetName("rockets", "Rocket Battery", WADE_OS_EKind.STRIKE);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		m_Enemy = WADE_OS_Side.Russians();
		return PlanPlace(WADE_OS_ESite.FIELD, 1500, 5000);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		int launchers = 3;
		if (GetFlight().CountCrewed() < 2)
			launchers = 2;

		float toBase = WADE_OS_Tools.HeadingTo(m_vFocus, GetFlight().GetBase());
		for (int i = 0; i < launchers; i++)
		{
			vector place = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, toBase + 90, (i - 1) * 28), 8, 2.5);
			AddTarget("launcher", WADE_OS_Prefabs.RU_GRAD, place, toBase, WADE_OS_Prefabs.BLAST_AMMO);
		}

		vector rear = WADE_OS_Tools.Offset(m_vFocus, toBase + 180, 35);
		AddProp(WADE_OS_Prefabs.CRATES_RU, rear, toBase);
		AddProp(WADE_OS_Prefabs.WRECK_CAR, WADE_OS_Tools.Offset(m_vFocus, toBase + 90, 70), Math.RandomFloat(0, 360));
		AddEnemies("loaders", m_Enemy.Guards(Scale(6)), m_vFocus, toBase, WADE_OS_ELayout.LOOSE, 14).Roam(m_vFocus, 25);
		AddEnemyTeams("guards", Scale(6), m_vFocus, 60, Math.RandomFloat(0, 360));
		AddAirDefense(WADE_OS_Tools.Offset(m_vFocus, toBase + 180, 60), toBase);

		m_fDeadline = GetFlightTime(m_vFocus) * 1.4 + 360;
		Note("battery", m_vFocus, "Rocket launchers");
		Call("Saber flight, Main, priority task. " + launchers + " rocket launchers just pulled into a field at " + Describe(m_vFocus) + " and they're being loaded. They're in range of this airfield. We think you have about " + Math.Round(m_fDeadline / 60) + " minutes before they fire. Go!");
		Brief("Truck-mounted rocket launchers, " + launchers + " of them, are being loaded in " + Link("battery", "a field") + ". They are pointed at our airfield.",
			"Destroy all of them before they fire. Main expects that in about " + Math.Round(m_fDeadline / 60) + " minutes.",
			"Each launcher carries forty rockets. One hit is usually enough, and you do not want to be near it.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnTargetDestroyed(notnull WADE_OS_Target target)
	{
		ReportTargets(WADE_OS_RadioComponent.BASE);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (CountTargetsLeft() == 0)
		{
			Win(WADE_OS_RadioComponent.BASE, Any({"All launchers burning. Everybody on this airfield just started breathing again. Thank you, Saber.", "Main copies the whole battery destroyed. You bought every one of us another day."}));
			return;
		}

		CountDown(m_fDeadline, WADE_OS_RadioComponent.BASE, "Saber, their radio traffic is picking up. We think you have %1 left.");
		if (m_fClock < m_fDeadline)
			return;

		foreach (WADE_OS_Target target : m_aTargets)
		{
			if (!target.m_bDestroyed)
				Smoke(WADE_OS_Prefabs.SMOKE_WHITE, target.m_vPlace, 60);
		}

		Lose(WADE_OS_RadioComponent.BASE, "Incoming! Incoming! ... Saber, we're still here. Two hangars and a lot of windows are not. They got their salvo off. Break off.");
	}
}
