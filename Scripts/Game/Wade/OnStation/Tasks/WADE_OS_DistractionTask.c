//! Scouts have to cross open ground in view of an enemy camp. The crews make sure everybody looks the other way.
class WADE_OS_DistractionTask : WADE_OS_Task
{
	protected static const float NEAR = 350;
	protected static const float FAR = 1100;
	protected vector m_vHill;
	protected vector m_vGoal;
	protected float m_fShow; // Direction in which the crews should be seen
	protected float m_fAlert;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_DistractionTask()
	{
		SetName("distraction", "Look Over Here", WADE_OS_EKind.FIRES);
		m_eWant = WADE_OS_EWant.STAY;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Ghost 3";
		if (!PlanPlace(WADE_OS_ESite.CAMP))
			return false;

		float first = Math.RandomFloat(0, 360);
		for (int i = 0; i < 12; i++)
		{
			float heading = first + i * 30;
			m_vFriends = WADE_OS_Tools.Offset(WADE_OS_Tools.Offset(m_vFocus, heading, 230), heading + 90, 260);
			m_vGoal = WADE_OS_Tools.Offset(WADE_OS_Tools.Offset(m_vFocus, heading, 230), heading - 90, 260);
			if (IsGoodGround(m_vFriends) && IsGoodGround(m_vGoal))
			{
				m_fShow = heading + 180;
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsGoodGround(vector place)
	{
		return !WADE_OS_Tools.IsWater(place) && WADE_OS_Tools.SlopeAt(place, 8) < 0.5;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		m_vHill = m_vFocus;
		AddProp(WADE_OS_Prefabs.TENT_BARRACKS_RU, m_vHill, m_fShow);
		AddEnemyTeams("camp", Scale(9), m_vHill, 30, m_fShow + 180);
		WADE_OS_Squad scouts = AddFriends("Ghost 3", {m_US.m_sSharpshooter, m_US.m_sRadioman, m_US.m_sAutorifleman}, m_vFriends, WADE_OS_Tools.HeadingTo(m_vFriends, m_vGoal), WADE_OS_ELayout.FILE, 5);
		scouts.m_fProtected = 200;
		m_vFocus = WADE_OS_Tools.Offset(m_vHill, m_fShow, 700);
		Note("friends", m_vFriends, "Ghost 3");
		Note("goal", m_vGoal, "Where they want to go");
		Note("camp", m_vHill, "Enemy camp");
		Note("show", m_vFocus, "Be seen here");
		Call("Saber, Ghost 3, three of us. We have to cross open ground at " + Describe(m_vFriends) + ", and a whole camp is looking straight at it. If something interesting happened on the other side of that camp, " + WADE_OS_Tools.CompassOf(m_fShow) + " of it, nobody would look our way. Are you feeling interesting, over?");
		Brief("Ghost 3, a team of three scouts, must get from " + At("friends") + " to " + At("goal") + ". " + Link("camp", "an enemy camp") + " overlooks the open ground between them.",
			"Fly around in plain view on the other side of the camp, near " + Link("show", "this point") + ", until the scouts are across. It takes about two minutes.",
			"Stay between " + NEAR + " and " + FAR + " meters from the camp, high enough to be seen. They will shoot at you, that is the whole idea. Keep moving.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartFight()
	{
		if (m_iStage == ACTION)
			super.StartFight();
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody up there gives the camp something to look at, on the right side.
	protected bool IsShowOn()
	{
		array<WADE_OS_Aircraft> crewed = {};
		GetFlight().ListCrewed(crewed);
		foreach (WADE_OS_Aircraft aircraft : crewed)
		{
			float distance = aircraft.DistanceTo(m_vHill);
			if (distance < NEAR * 0.5 || distance > FAR || aircraft.GetHeight() < 12)
				continue;

			if (WADE_OS_Tools.TurnBetween(WADE_OS_Tools.HeadingTo(m_vHill, aircraft.Where()), m_fShow) < 85)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!Lasts("show", IsShowOn(), 6))
			return;

		Say("Oh yes. Every head in that camp has turned around. We're moving. Keep dancing, Saber.");
		m_aFriends[0].MoveTo(m_vGoal, 10);
		Next(ACTION);
		StartFight();
		m_aFriends[0].HoldFire(true);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (AreFriendsBroken())
		{
			Lose(WADE_OS_RadioComponent.BASE, "Ghost 3 is down in the open. They saw them, Saber. Break off.");
			return;
		}

		if (IsShowOn())
			m_fAlert = Math.Max(m_fAlert - 0.5, 0);
		else
			m_fAlert += 1;

		if (m_fAlert > 8 && Every("bored", 25))
			Say("Saber, they're getting bored over there. Two of them are looking our way. Do something!");

		if (m_fAlert > 45)
		{
			Lose("Ghost 3", "They've seen us! We're running back! It's over, Saber, forget the crossing!");
			return;
		}

		if (Every("move", 40))
			m_aFriends[0].MoveTo(m_vGoal, 10);

		if (m_aFriends[0].IsNear(m_vGoal, 30) || StageTime() > 330)
			Win("Ghost 3", "We're across, and nobody noticed. They're still pointing at you. If the Army doesn't work out, Saber, try the circus.");
	}
}
