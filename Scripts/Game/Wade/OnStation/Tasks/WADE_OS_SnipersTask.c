//! Two men with a scoped rifle keep a post under fire. They have several hides and use more than one.
class WADE_OS_SnipersTask : WADE_OS_Task
{
	protected ref array<vector> m_aHides = {};
	protected int m_iHide;
	protected int m_iMoves;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_SnipersTask()
	{
		SetName("snipers", "Sniper Pair", WADE_OS_EKind.CONTACT);
		SetSearch(300, 80);
		m_eWant = WADE_OS_EWant.LOOK;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		WADE_OS_Site site = PickSite(WADE_OS_ESite.CROSSING);
		if (!site)
			return false;

		m_vFriends = site.m_vPlace;
		m_fHeading = site.m_fHeading;
		float first = Math.RandomFloat(0, 360);
		for (int i = 0; i < 6; i++)
		{
			vector hide;
			if (WADE_OS_Tools.FindOverlook(m_vFriends, 280, 520, first + i * 60, 28, hide))
				m_aHides.Insert(hide);
		}

		if (m_aHides.Count() < 3)
			return false;

		m_iHide = m_aHides.GetRandomIndex();
		m_vFocus = m_aHides[m_iHide];
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		AddRide(m_US, "post truck", WADE_OS_Prefabs.US_HUMVEE, WADE_OS_Tools.Offset(m_vFriends, m_fHeading + 90, 6), m_fHeading, false);
		AddProp(WADE_OS_Prefabs.CAMP_US_SANDBAGS, WADE_OS_Tools.Offset(m_vFriends, m_fHeading - 90, 9), m_fHeading);
		AddFriends(m_sCaller, m_US.Squad(6), WADE_OS_Tools.Offset(m_vFriends, m_fHeading + 90, 9), m_fHeading, WADE_OS_ELayout.LOOSE, 4).Guard(m_vFriends, 14);
		WADE_OS_Squad pair = AddEnemies("snipers", {m_Enemy.m_sSharpshooter, m_Enemy.m_sRifleman}, m_vFocus, WADE_OS_Tools.HeadingTo(m_vFocus, m_vFriends), WADE_OS_ELayout.LINE, 2);
		pair.SetReach(5);
		pair.Guard(m_vFocus, 5);

		Note("friends", m_vFriends, m_sCaller);
		Call("Saber, " + m_sCaller + " at the road post, " + Describe(m_vFriends) + ". Somebody is shooting at us with a scoped rifle. One man hit, everyone else is behind the truck. We can't tell where he sits. Can you find him, over?");
		Brief("A sniper has " + m_sCaller + "'s post at " + Link("friends", "the road") + " under fire. Nobody has seen him. He is probably not alone.",
			"Search the ground around the post, find the sniper and his spotter, and take out both.",
			"Snipers like ground that overlooks the post, from 300 to 500 meters away. The mast sight finds people that eyes miss. After a shot, " + m_sCaller + " calls out the direction.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!IsCrewNear(m_vFriends, 1600))
			return;

		Say("Good to hear you, Saber. We keep our heads down and call the direction whenever he shoots.");
		m_mTimers.Set("shot", WADE_OS_Tools.Now() - 25);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		WADE_OS_Squad pair = m_aEnemies[0];
		m_vFocus = pair.Where();
		if (pair.IsReady() && pair.Alive() == 0)
		{
			Win(m_sCaller, Any({"No shots for a while now. That was him, Saber. We're bringing our wounded man out. Thank you.", "You got them! We can see the rifle lying there. " + m_sCaller + " owes you one."}));
			return;
		}

		if (AreFriendsBroken())
		{
			Lose(m_sCaller, "Saber, he got three more of us. We're leaving this post while we can. Break off.");
			return;
		}

		if (StageTime() > 40)
			m_eWant = WADE_OS_EWant.KILL;

		if (Every("shot", 45))
		{
			vector shooter = pair.Where();
			string where = WADE_OS_Tools.Compass(m_vFriends, shooter);
			where = where + ", " + WADE_OS_Tools.ExactRange(vector.DistanceXZ(m_vFriends, shooter) + Math.RandomFloat(-60, 60));
			Say(Any({"Shot! That came from the " + where + "!", "Another round, cracked right over the hood. He's " + where + " from us, I'm sure of it.", "He fired again. Sound came from the " + where + " or so."}));
		}

		// Nobody stays in one hide forever.
		if (m_iMoves < 2 && StageTime() > 200)
		{
			m_iMoves++;
			m_iHide = (m_iHide + 1) % m_aHides.Count();
			pair.MoveTo(m_aHides[m_iHide], 5);
			Say("It's gone quiet. Maybe he is moving. Look for somebody on foot, Saber.");
			Next(ACTION);
		}
	}
}
