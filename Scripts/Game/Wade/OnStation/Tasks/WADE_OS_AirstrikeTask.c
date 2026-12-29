//! A jet carries the bomb. The Kiowa has to keep its sight on the target until it lands.
class WADE_OS_AirstrikeTask : WADE_OS_Task
{
	protected static const float VIEW = 3000;
	protected static const float DANGER = 420;
	protected ref WADE_OS_Ride m_Armor;
	protected vector m_vGuess;
	protected float m_fHeld;
	protected int m_iBombs;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_AirstrikeTask()
	{
		SetName("airstrike", "Eyes for a Bomb", WADE_OS_EKind.FIRES);
		SetSearch(300, 100);
		m_eWant = WADE_OS_EWant.LOOK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = "Hammer 1";
		m_Enemy = WADE_OS_Side.Russians();
		if (!PlanPlace(WADE_OS_ESite.CAMP, 1700, 5000))
			return false;

		m_vGuess = WADE_OS_Tools.Offset(m_vFocus, Math.RandomFloat(0, 360), Math.RandomFloat(60, 240));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		vector place = WADE_OS_Tools.FindSpot(m_vFocus, 10, 3);
		m_vFocus = place;
		m_Armor = AddRide(m_Enemy, "tank", WADE_OS_Prefabs.RU_T72, place, m_fHeading, false, true);
		AddProp(WADE_OS_Prefabs.NET_LARGE, place, m_fHeading);
		AddProp(WADE_OS_Prefabs.CRATES_RU, WADE_OS_Tools.Offset(place, m_fHeading + 90, 8), m_fHeading);
		AddEnemyTeams("guards", Scale(8), place, 35, m_fHeading);
		Note("guess", m_vGuess, "Tank, somewhere here");
		Call("Saber flight, this is Hammer 1, one jet with two big bombs, way above the clouds. There's supposed to be a tank under a net at " + Describe(m_vGuess) + ". From up here I see nothing but green. Find it for me and keep your sight on it, and I'll do the rest, over.");
		Brief("A tank hides under a camouflage net somewhere around " + At("guess") + ". Hammer 1, a jet above the clouds, carries bombs that need somebody to point the way.",
			"Find the tank. Then keep it in sight without a break until the bomb hits.",
			"Hold your view for about half a minute from less than three kilometers away. Do not get closer than " + DANGER + " meters, the bomb does not care whose side you are on.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartFight()
	{
		if (IsCrewNear(m_vFocus, 900) || m_iBombs > 0)
			super.StartFight();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsSeen("tank", m_vFocus, 1300, 4))
			return;

		Forget("guess");
		EndSearch();
		Note("tank", m_vFocus, "Tank");
		Say("There, I have your picture. Ugly thing. Hold it right there, Saber, I'm turning in. Thirty seconds.");
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		if (m_Armor.IsReady() && m_Armor.IsWrecked())
		{
			Win(m_sCaller, "You've already killed it? Then what am I doing up here? Fine, I'll take my bombs home. Nice shooting, Saber.");
			return;
		}

		bool held = GetFlight().GetWatcher(m_vFocus, VIEW) != null;
		if (held)
			m_fHeld += 1;
		else
			m_fHeld -= 2;

		if (m_fHeld < -20)
		{
			m_fHeld = 0;
			Say("I've lost the picture, Saber. I'm going around. Tell me when you have it again.");
			Next(HOLD);
			return;
		}

		if (m_fHeld > 14 && Once("away" + m_iBombs))
			Say("Bomb is away! Don't move, don't blink. Fifteen seconds!");

		if (m_fHeld < 29)
			return;

		if (IsCrewNear(m_vFocus, DANGER - 120))
			SayAs(WADE_OS_RadioComponent.BASE, "Saber, get away from there!");

		m_iBombs++;
		Blast(WADE_OS_Prefabs.BLAST_LARGE, m_vFocus);
		Blast(WADE_OS_Prefabs.BLAST_LARGE, WADE_OS_Tools.Offset(m_vFocus, 0, 4));
		Blast(WADE_OS_Prefabs.BLAST_AMMO, m_vFocus);
		Blast(WADE_OS_Prefabs.BLAST_LARGE, WADE_OS_Tools.Offset(m_vFocus, 180, 4));
		Next(PUSH);
	}

	//------------------------------------------------------------------------------------------------
	//! The jet flies another circle.
	override protected void OnHold()
	{
		if (StageTime() > 25 && GetFlight().GetWatcher(m_vFocus, VIEW))
		{
			Say("Picture is back. Turning in again. Thirty seconds, Saber.");
			Next(ACTION);
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPush()
	{
		if (StageTime() < 5)
			return;

		if (m_Armor.IsWrecked() || m_iBombs >= 2)
		{
			Win(m_sCaller, "Whoa. I felt that up here. The turret is lying in a tree. Good eyes, Saber. Hammer 1 is going home for lunch.");
			return;
		}

		m_fHeld = 0;
		Say("Is it still standing? Hold your sight on it, I have one more.");
		Next(ACTION);
	}
}
