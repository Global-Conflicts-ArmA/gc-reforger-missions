//! Red Fox: one kind of vehicle parked at one or more spots.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Parked vehicles")]
class WADE_RF_ParkedVehicles
{
	[Attribute("", UIWidgets.ResourceNamePicker, "Vehicle prefab.", "et")]
	ResourceName m_sPrefab;

	[Attribute("", UIWidgets.EditBox, "Spots as 'X Z Heading; X Z Heading; ...'. Height is taken from the terrain; heading in degrees, 0 is north.")]
	string m_sSpots;
}

//! Red Fox: parks empty vehicles and helicopters at the enemy sites and puts the platoon's own
//! vehicles firmly on the ground. Everything is spawned on the terrain at run time, so nothing
//! hangs in the air where the ground differs from the authored height.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Red Fox parked vehicles")]
class WADE_RF_SiteLifeScript : GC_MissionScript
{
	[Attribute("", UIWidgets.Object, "Empty vehicles to park.")]
	ref array<ref WADE_RF_ParkedVehicles> m_aParked;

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
			foreach (WADE_RF_ParkedVehicles entry : m_aParked)
			{
				if (!entry)
					continue;
				array<string> spots = {};
				entry.m_sSpots.Split(";", spots, true);
				foreach (string spot : spots)
				{
					if (Park(entry.m_sPrefab, spot))
						parked++;
				}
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
	protected bool Park(ResourceName prefab, string spot)
	{
		array<string> parts = {};
		spot.Trim().Split(" ", parts, true);
		if (parts.Count() < 2)
			return false;
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
		{
			PrintFormat("WADE_RF | Site life: prefab missing %1", prefab, level: LogLevel.ERROR);
			return false;
		}

		float heading;
		if (parts.Count() > 2)
			heading = parts[2].ToFloat();
		vector position = Vector(parts[0].ToFloat(), 0, parts[1].ToFloat());
		position[1] = GetGame().GetWorld().GetSurfaceY(position[0], position[2]) + 0.4;

		EntitySpawnParams parameters = new EntitySpawnParams();
		parameters.TransformMode = ETransformMode.WORLD;
		Math3D.AnglesToMatrix(Vector(heading, 0, 0), parameters.Transform);
		parameters.Transform[3] = position;
		IEntity vehicle = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), parameters);
		if (!vehicle)
			return false;

		CarControllerComponent controller = CarControllerComponent.Cast(vehicle.FindComponent(CarControllerComponent));
		if (controller)
			controller.SetPersistentHandBrake(true);
		return true;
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
