//! Insurgency: one vehicle of the platoon and the spot on the airfield it belongs to.
class WADE_INS_Parking
{
	ResourceName m_sPrefab;
	vector m_vPlace;
	float m_fHeading;
	IEntity m_Vehicle;
	float m_fGone;
}

//! Insurgency: replaces the platoon's lost vehicles on the airfield after a while.
class WADE_INS_Motorpool
{
	protected static const float WRECKS = 60; // Wrecks this close to the parking spot are cleared away
	protected static const float ROOM = 4;

	protected WADE_INS_DirectorComponent m_Director;
	protected ref array<ref WADE_INS_Parking> m_aParking = {};

	//------------------------------------------------------------------------------------------------
	//! Finds INS_Vehicle_1, INS_Vehicle_2 and so on.
	void WADE_INS_Motorpool(WADE_INS_DirectorComponent director)
	{
		m_Director = director;
		for (int i = 1; i <= 40; i++)
		{
			IEntity vehicle = GetGame().GetWorld().FindEntityByName("INS_Vehicle_" + i);
			if (!vehicle || !vehicle.GetPrefabData())
				break;

			WADE_INS_Parking parking = new WADE_INS_Parking();
			parking.m_sPrefab = vehicle.GetPrefabData().GetPrefabName();
			parking.m_vPlace = vehicle.GetOrigin();
			parking.m_fHeading = vehicle.GetYawPitchRoll()[0];
			parking.m_Vehicle = vehicle;
			m_aParking.Insert(parking);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The trucks that can set up a patrol base.
	void CollectTrucks(notnull array<IEntity> trucks)
	{
		foreach (WADE_INS_Parking parking : m_aParking)
		{
			if (parking.m_Vehicle && parking.m_sPrefab.Contains("PatrolTruck") && !WADE_INS_Tools.IsWrecked(parking.m_Vehicle))
				trucks.Insert(parking.m_Vehicle);
		}
	}

	//------------------------------------------------------------------------------------------------
	int Count()
	{
		return m_aParking.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second.
	void Update()
	{
		foreach (WADE_INS_Parking parking : m_aParking)
		{
			if (!WADE_INS_Tools.IsWrecked(parking.m_Vehicle))
				continue;

			parking.m_fGone += 1;
			if (parking.m_fGone >= m_Director.GetSettings().m_fVehicleReturn)
				Replace(parking);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Replace(notnull WADE_INS_Parking parking)
	{
		if (parking.m_Vehicle && vector.DistanceXZ(parking.m_Vehicle.GetOrigin(), parking.m_vPlace) < WRECKS)
		{
			// The spot is free a moment after the wreck is gone.
			WADE_INS_Tools.Remove(parking.m_Vehicle);
			parking.m_Vehicle = null;
			parking.m_fGone -= 5;
			return;
		}

		vector spot;
		if (!SCR_WorldTools.FindEmptyTerrainPosition(spot, parking.m_vPlace, 10, ROOM, ROOM))
		{
			parking.m_fGone -= 30;
			return;
		}

		parking.m_Vehicle = WADE_INS_Tools.SpawnAt(parking.m_sPrefab, spot + "0 0.1 0", parking.m_fHeading);
		parking.m_fGone = 0;
	}
}
