//! A parachute drifted the wrong way. The enemy sends a truck for the pallet.
class WADE_OS_LostPalletTask : WADE_OS_Task
{
	protected ref WADE_OS_Road m_Road;
	protected ref WADE_OS_Ride m_Truck;
	protected ref WADE_OS_Target m_Pallet;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_LostPalletTask()
	{
		SetName("pallet", "Lost Pallet", WADE_OS_EKind.STRIKE);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		m_sCaller = WADE_OS_RadioComponent.BASE;
		for (int i = 0; i < 6; i++)
		{
			if (!PlanPlace(WADE_OS_ESite.FIELD))
				return false;

			m_Road = GetSites().FindApproach(m_vFocus, 2800, 330);
			if (m_Road)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		vector place = WADE_OS_Tools.FindSpot(WADE_OS_Tools.Scatter(m_vFocus, 40), 15, 2);
		m_Pallet = AddTarget("pallet", WADE_OS_Prefabs.US_HUMVEE_CARGO, place, Math.RandomFloat(0, 360), WADE_OS_Prefabs.BLAST_AMMO);
		m_Pallet.m_bOurs = true;
		m_Demolish = m_Pallet;
		AddProp(WADE_OS_Prefabs.CRATES_US, WADE_OS_Tools.Offset(place, 40, 4), 20);
		AddProp(WADE_OS_Prefabs.CRATES_US, WADE_OS_Tools.Offset(place, 220, 5), 70);
		Smoke(WADE_OS_Prefabs.SMOKE_GREEN, WADE_OS_Tools.Offset(place, 90, 8), 1200);
		int riders = Scale(7);
		float heading;
		vector start = WADE_OS_Tools.PointAlong(m_Road.m_aPoints, 10, heading);
		array<ResourceName> soldiers = m_Enemy.Squad(riders);
		m_Truck = AddRide(m_Enemy, "recovery truck", m_Enemy.m_aTrucks.GetRandomElement(), start, heading, true, false, soldiers);

		Note("pallet", m_vFocus, "Lost load");
		Note("truck", start, "Enemy truck");
		Call("Saber flight, Main. An airdrop went wrong. A Humvee on a pallet, loaded with missiles, drifted off and landed at " + Describe(m_vFocus) + ". Its beacon is burning green smoke, so everybody knows where it is. The enemy has a truck on the road already. If they get there first, we will meet those missiles again. Destroy it, over.");
		Brief("A Humvee loaded with missiles drifted off course under its parachutes and landed at " + Link("pallet", "this field") + ". Green smoke marks it.",
			"Destroy it before the enemy carries off the load.",
			"An enemy truck is on the way from " + At("truck") + ". Stopping the truck first buys you time.");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnTargetDestroyed(notnull WADE_OS_Target target)
	{
		Win(WADE_OS_RadioComponent.BASE, Any({"Main copies the load destroyed. The Air Force says sorry. We'll let them buy dinner. Good work, Saber.", "That's a very expensive bonfire, Saber. Still cheaper than the alternative. Well done."}));
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnApproach()
	{
		if (!m_Truck.IsReady())
			return;

		// The truck needs about as long as the crews do, plus a little.
		if (m_fClock < GetFlightTime(m_vFocus) * 0.5)
			return;

		m_Truck.Drive(m_Road.m_aPoints, 40);
		Next(ACTION);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAction()
	{
		bool close = m_Truck.HasArrived() || m_Truck.GetWayLeft() < 60;
		if (!close && m_Truck.CanDrive())
			return;

		m_Truck.Halt();
		m_Truck.m_Riders.GetOut();
		m_Truck.m_Riders.Attack(m_Pallet.m_vPlace, 8);
		if (close)
			Main("Saber, their truck has stopped and people are getting out. They're going for the pallet.");

		Next(HOLD);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnHold()
	{
		if (Every("go", 60))
			m_Truck.m_Riders.Attack(m_Pallet.m_vPlace, 8);

		int near = m_Truck.m_Riders.CountNear(m_Pallet.m_vPlace, 16);
		if (near > 0 && Once("near"))
			Main("They're at the pallet, breaking it open. You have maybe two minutes, Saber!");

		if (Lasts("loot", near > 0, 130))
			Lose(WADE_OS_RadioComponent.BASE, "The beacon just went out. They have the missiles. That's going to haunt us. Break off, Saber.");
	}
}
