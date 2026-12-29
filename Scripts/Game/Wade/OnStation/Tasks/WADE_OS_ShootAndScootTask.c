//! One rocket launcher fires, drives off and hides, and fires again from somewhere else.
class WADE_OS_ShootAndScootTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Ride m_Launcher;
	protected int m_iSalvos;
	protected float m_fLeg = 1300;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_ShootAndScootTask()
	{
		SetName("scoot", "Shoot and Scoot", WADE_OS_EKind.HUNT);
		SetSearch(400, 150);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		m_Road = PlanRoad(4200, 1500);
		return m_Road != null;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		float heading;
		vector place = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 20, heading);
		m_Launcher = AddRide(m_Enemy, "launcher", WADE_OS_Prefabs.RU_GRAD, place, heading);
		Call("Saber flight, Main. A rocket launcher just fired at one of our posts, and we lost it again. Same truck as yesterday: it fires, drives off, hides, and fires again. We saw the smoke of the launch at " + Describe(place) + ". Chase it down, over.");
		Note("launch", place, "Launch 1");
		Brief("A single truck with a rocket launcher keeps shelling our posts. It never fires twice from the same place. The last launch came from " + At("launch") + ".",
			"Find the launcher and destroy it.",
			"It drives on roads. Right after a launch it is close to the smoke, and it cannot drive faster than a truck. Main expects it to run out of rockets after the third salvo.");
		Fire();
	}

	//------------------------------------------------------------------------------------------------
	protected void Fire()
	{
		m_iSalvos++;
		vector place = m_Launcher.Where();
		Note("launch", place, "Launch " + m_iSalvos);
		Smoke(WADE_OS_Prefabs.SMOKE_WHITE, place, 100);
		Blast(WADE_OS_Prefabs.BLAST_SMALL, WADE_OS_Tools.Offset(place, Math.RandomFloat(0, 360), 18));
		m_Launcher.Go();
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		m_vFocus = m_Launcher.Where();
		if (!m_Launcher.IsReady())
			return;

		if (Once("drive"))
			m_Launcher.Drive(m_Road.m_aPoints, 38);

		if (IsDone())
			return;

		if (m_Launcher.GetWayDone() < m_iSalvos * m_fLeg && !m_Launcher.HasArrived())
			return;

		m_Launcher.Halt();
		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	//! Reloads in its hide.
	override protected void OnHold()
	{
		m_vFocus = m_Launcher.Where();
		if (IsDone() || StageTime() < 75)
			return;

		if (m_iSalvos >= 3)
		{
			Lose(WADE_OS_RadioComponent.BASE, "Another salvo, and that was their last. The launcher is off to reload somewhere we can't follow. Return to your patrol, Saber.");
			return;
		}

		Fire();
		Main(Any({"New launch! Smoke at " + Describe(m_vFocus) + ". It's leaving right now, go!", "There it is again, " + Describe(m_vFocus) + "! You have a minute before it's gone, Saber!"}));
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsDone()
	{
		if (!m_Launcher.IsReady() || !m_Launcher.IsStopped())
			return false;

		Win(WADE_OS_RadioComponent.BASE, Any({"Finally! We've been after that truck for a week. Drinks are on Main, Saber.", "Launcher destroyed. Every post on the island will sleep better. Great work, Saber."}));
		return true;
	}
}
