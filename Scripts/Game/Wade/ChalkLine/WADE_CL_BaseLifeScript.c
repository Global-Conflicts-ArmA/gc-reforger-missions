//! Chalk Line: sets the parked vehicles down on their wheels before anyone sees them. The American ones have empty
//! tanks, because the way to Orlovets is by air.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Chalk Line parked vehicles")]
class WADE_CL_BaseLifeScript : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "Named vehicles to put on the ground with the hand brake on.")]
	protected ref array<string> m_aParked;

	[Attribute("", UIWidgets.EditBox, "Named vehicles that are parked the same way, but with empty tanks.")]
	protected ref array<string> m_aEmpty;

	protected static GC_LobbyManager s_Manager;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return m_aParked && m_aEmpty;
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || !IsValid())
			return false;

		if (s_Manager == manager)
			return true;

		s_Manager = manager;
		int count;
		foreach (string name : m_aParked)
		{
			if (Park(GetGame().GetWorld().FindEntityByName(name), false))
				count++;
		}

		foreach (string name : m_aEmpty)
		{
			if (Park(GetGame().GetWorld().FindEntityByName(name), true))
				count++;
		}

		PrintFormat("WADE_CL | %1 of %2 vehicles parked", count, m_aParked.Count() + m_aEmpty.Count());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Park(IEntity vehicle, bool empty)
	{
		if (!vehicle)
			return false;

		WADE_CL_Tools.SetHandBrake(vehicle, true);
		if (empty)
			EmptyTanks(vehicle);

		vector transform[4];
		vehicle.GetWorldTransform(transform);
		float ground = GetGame().GetWorld().GetSurfaceY(transform[3][0], transform[3][2]);
		if (transform[3][1] > ground + 0.1)
		{
			transform[3][1] = ground + 0.1;
			vehicle.SetWorldTransform(transform);
		}

		Physics physics = vehicle.GetPhysics();
		if (physics)
			physics.SetActive(ActiveState.ACTIVE);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void EmptyTanks(notnull IEntity vehicle)
	{
		FuelManagerComponent fuel = FuelManagerComponent.Cast(vehicle.FindComponent(FuelManagerComponent));
		if (!fuel)
			return;

		array<BaseFuelNode> tanks = {};
		fuel.GetFuelNodesList(tanks);
		foreach (BaseFuelNode tank : tanks)
		{
			tank.SetFuel(0);
		}
	}
}

//! Chalk Line: keeps civilian cars away once the town has been taken. Cars that nobody is close to disappear, the
//! others drive on.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Chalk Line traffic stop")]
class WADE_CL_TrafficStopScript : WADE_RR_CivilianTrafficScript
{
	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!s_Config || !s_aActive)
			return true;

		s_Config.m_iMaxActive = 0;
		for (int i = s_aActive.Count() - 1; i >= 0; i--)
		{
			WADE_RR_TrafficEntry entry = s_aActive[i];
			if (!entry.m_Vehicle || PlayerWithin(entry.m_Vehicle.GetOrigin(), s_Config.m_fPlayerClearance))
				continue;

			Despawn(entry);
			s_aActive.Remove(i);
		}

		return true;
	}
}
