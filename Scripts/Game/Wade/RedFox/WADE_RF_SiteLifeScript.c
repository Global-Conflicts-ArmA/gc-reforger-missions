//! Red Fox: puts the vehicles and helicopters placed in the world firmly on the ground when the
//! match starts, so nothing hangs in the air if it was authored a little too high.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Red Fox parked vehicles")]
class WADE_RF_SiteLifeScript : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "Named enemy vehicles placed in the world: dropped onto the ground with the handbrake on.")]
	ref array<string> m_aParked;

	[Attribute("", UIWidgets.EditBox, "Named vehicles placed in the world that should be dropped onto the ground and woken up.")]
	ref array<string> m_aSettle;

	protected static GC_LobbyManager s_Manager;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return (m_aParked && !m_aParked.IsEmpty()) || (m_aSettle && !m_aSettle.IsEmpty());
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || !IsValid())
			return false;
		if (s_Manager == manager)
			return true;
		s_Manager = manager;

		int parked;
		if (m_aParked)
		{
			foreach (string parkedName : m_aParked)
			{
				if (Park(GetGame().GetWorld().FindEntityByName(parkedName)))
					parked++;
			}
		}

		int settled;
		if (m_aSettle)
		{
			foreach (string name : m_aSettle)
			{
				if (Settle(GetGame().GetWorld().FindEntityByName(name)))
					settled++;
			}
		}
		PrintFormat("WADE_RF | Site life: %1 vehicles parked, %2 settled", parked, settled);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Park(IEntity vehicle)
	{
		if (!vehicle)
			return false;

		CarControllerComponent controller = CarControllerComponent.Cast(vehicle.FindComponent(CarControllerComponent));
		if (controller)
			controller.SetPersistentHandBrake(true);
		return Settle(vehicle);
	}

	//------------------------------------------------------------------------------------------------
	//! Moves a vehicle down onto the terrain if it was authored above it and wakes its physics so it
	//! settles on its wheels.
	protected bool Settle(IEntity vehicle)
	{
		if (!vehicle)
			return false;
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
}
