//! Spot for the guns: watch each round land, and the next one lands closer.
class WADE_OS_ArtilleryTask : WADE_OS_Task
{
	protected static const float VIEW = 2700;
	protected float m_fError = 170;
	protected vector m_vImpact;
	protected float m_fWatched;
	protected int m_iEffect;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_ArtilleryTask()
	{
		SetName("artillery", "Call for Fire", WADE_OS_EKind.FIRES);
		m_eWant = WADE_OS_EWant.LOOK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Thunder";
		return PlanPlace(WADE_OS_ESite.DEPOT);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		for (int i = 0; i < 3; i++)
		{
			vector place = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, m_fHeading + i * 120, 15), 8, 2.5);
			AddTarget("truck", m_Enemy.m_aTrucks.GetRandomElement(), place, m_fHeading + i * 50, WADE_OS_Prefabs.BLAST_AMMO_SMALL);
		}

		AddEnemyTeams("camp", Scale(12), m_vFocus, 35, m_fHeading);
		AddPatrol("patrol", 3, m_vFocus, 60);
		AddAirDefense(WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 60, 45), m_fHeading);
		Note("target", m_vFocus, "Target");
		Call("Saber flight, this is Thunder. Our howitzers can reach an assembly area at " + Describe(m_vFocus) + ", but we can't see it. You be our eyes. Tell us where the rounds land, and we'll do the rest. Stay at least 500 meters away from it, we don't aim that well yet, over.");
		Brief("Trucks and infantry are gathering at " + Link("target", "an assembly area") + ". Thunder, our howitzer battery, can hit it but needs somebody who watches.",
			"Keep the target in view from up to 2.5 kilometers away. Thunder fires one round at a time, and each one you see land brings the next one closer. Then the whole battery fires.",
			"Stay at least 500 meters away from the target. You see best from a hover behind a ridge. Your own weapons can stay cold.");
	}

	//------------------------------------------------------------------------------------------------
	//! The camp only notices helicopters that come close.
	override protected void StartFight()
	{
		if (IsCrewNear(m_vFocus, 900) || m_iEffect > 0)
			super.StartFight();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!Lasts("eyes", GetFlight().GetWatcher(m_vFocus, VIEW) != null, 4))
			return;

		Say("Good, you have eyes on it. First round is on its way. Shot, over.");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	//! One round is in the air, lands, and has to be seen.
	override protected void OnAction()
	{
		if (StageTime() < 11)
			return;

		if (Once("splash" + m_fError))
		{
			m_vImpact = WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), m_fError);
			Blast(WADE_OS_Prefabs.BLAST_LARGE, m_vImpact);
			Smoke(WADE_OS_Prefabs.SMOKE_WHITE, m_vImpact, 40);
			m_fWatched = 0;
			Say("Splash, out.");
			return;
		}

		if (GetFlight().GetWatcher(m_vImpact, VIEW) || GetFlight().GetWatcher(m_vFocus, VIEW))
			m_fWatched += 1;

		if (m_fWatched < 5)
		{
			if (StageTime() > 32)
			{
				Say(Any({"Saber, we need somebody to look at that target. Did you see the last one?", "Nobody saw that round land. We'll fire another one. Get eyes on the target, Saber."}));
				m_fError += 1;
				Next(ACTION);
			}

			return;
		}

		string direction = WADE_OS_Tools.Compass(m_vFocus, m_vImpact);
		float missed = m_fError;
		m_fError = m_fError * 0.42;
		if (m_fError > 22)
		{
			Say("Copy, that was " + WADE_OS_Tools.Range(missed) + " too far " + direction + ". Correcting. Shot, over.");
			Next(ACTION);
			return;
		}

		Say("Copy, that's close enough for us. Stay clear of the target, Saber. Whole battery, fire for effect!");
		Next(PUSH);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPush()
	{
		if (StageTime() < 12)
			return;

		if (StageTime() < 34)
		{
			m_iEffect++;
			Shell(m_vFocus, 34, true);
			return;
		}

		if (CountTargetsLeft() > 0 && m_iEffect < 60)
		{
			// Whatever still stands gets the next salvo right on top.
			foreach (WADE_OS_Target target : m_aTargets)
			{
				if (!target.m_bDestroyed)
					Blast(WADE_OS_Prefabs.BLAST_LARGE, target.m_vPlace);
			}

			if (Once("again"))
				Say("We still see one of them on your picture. Repeat, repeat.");

			m_iEffect += 10;
			return;
		}

		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (StageTime() < 10)
			return;

		Win("Thunder", "End of mission. We felt that from back here. Thunder says thank you for your eyes, Saber.");
	}
}
