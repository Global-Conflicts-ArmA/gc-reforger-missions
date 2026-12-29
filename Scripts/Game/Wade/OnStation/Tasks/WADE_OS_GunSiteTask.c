//! Two anti-aircraft guns cover a valley the transports need. The crews have to get close without being seen.
class WADE_OS_GunSiteTask : WADE_OS_Task
{
	protected ref array<WADE_OS_Ride> m_aGuns = {};
	protected int m_iSilent;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_GunSiteTask()
	{
		SetName("gunsite", "Anti-Aircraft Site", WADE_OS_EKind.STRIKE);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		return m_Director.GetAirDefense() > 0 && PlanPlace(WADE_OS_ESite.OUTPOST);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		for (int i = 0; i < 2; i++)
		{
			vector place = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, m_fHeading + i * 180, 22), 10, 2.5);
			m_aGuns.Insert(AddGun(m_Enemy, "anti-aircraft gun " + (i + 1), WADE_OS_Prefabs.GUN_ZU23, place, Math.RandomFloat(0, 360)));
			AddProp(WADE_OS_Prefabs.CRATES_RU, WADE_OS_Tools.Offset(place, m_fHeading + 90, 5), m_fHeading);
		}

		AddProp(WADE_OS_Prefabs.NET_SMALL, WADE_OS_Tools.Offset(m_vFocus, m_fHeading + 90, 9), m_fHeading);
		AddTarget("ammunition truck", WADE_OS_Prefabs.RU_TRUCK_AMMO, WADE_OS_Tools.FindSpot(WADE_OS_Tools.Offset(m_vFocus, m_fHeading - 90, 18), 8, 2.5), m_fHeading, WADE_OS_Prefabs.BLAST_AMMO);
		AddEnemyTeams("guards", Scale(6), m_vFocus, 35, m_fHeading);
		Note("site", m_vFocus, "Anti-aircraft guns");
		Call("Saber flight, Main. Two twin anti-aircraft guns have set up at " + Describe(m_vFocus) + ". Lift can't use that valley until they're gone. They will shoot at you, so stay low and don't go closer than 900 meters without a plan, over.");
		Brief("Two twenty-three millimeter guns stand at " + Link("site", "this site") + " with an ammunition truck. They hit everything within 900 meters.",
			"Destroy or silence both guns.",
			"Use the hills. Come up behind a ridge, look with the mast sight, shoot, and drop down again. If both crews fly, one draws attention from far away while the other shoots.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		int silent;
		foreach (WADE_OS_Ride gun : m_aGuns)
		{
			if (gun.IsReady() && gun.IsStopped())
				silent++;
		}

		if (silent > m_iSilent && silent < m_aGuns.Count())
			Main("Main copies one gun out of action. The other one knows you're there now. Careful, Saber.");

		m_iSilent = silent;
		if (silent == m_aGuns.Count())
			Win(WADE_OS_RadioComponent.BASE, Any({"Both guns silent. Lift says thank you, they're using the valley again tonight.", "Copy, no more tracers from that hill. Clean work, Saber."}));
	}
}
