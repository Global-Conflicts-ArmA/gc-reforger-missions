//! Insurgency on Zargabad: what the mission spawns.
class WADE_IZ_Prefabs
{
	static const ResourceName CACHE = "{DC9DAD93A598B849}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Cache.et";
	static const ResourceName SUITCASE = "{7DEEF64AF0ED6D6F}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Suitcase.et";
	static const ResourceName BOMBER = "{EDD3E14E481BDA62}Prefabs/Vehicles/Airplanes/FA18A/FA18A_GBU_CAS.et";
	static const ResourceName ARMOR = "{C012BB3488BEA0C2}Prefabs/Vehicles/Wheeled/BTR70/BTR70.et";

	protected static const ref array<ResourceName> CARS = {
		"{0B4DEA8078B78A9B}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_PKM.et",
		"{3F069520019E9C84}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_AGS.et",
		"{16A674FE31B0921C}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_uncovered.et"
	};

	//! Darksidesix's kinds of fighters, in the order of WADE_INS_Squad. These stay where they are put.
	protected static const ref array<ResourceName> GUARDS = {
		"{96F4838152A32B83}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_SL.et",
		"{D3403328B8318E3D}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_Rifleman.et",
		"{097B60497025E109}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_MG.et",
		"{D3403328B8318E3D}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_Rifleman.et",
		"{67F2243636D2560F}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_AT.et",
		"{D3403328B8318E3D}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_Rifleman.et",
		"{47513B385F25A95A}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_GL.et",
		"{D3403328B8318E3D}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_Rifleman.et",
		"{83CA9F3407236800}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_Medic.et",
		"{D3403328B8318E3D}worlds/Wade/InsurgencyZargabad/Prefabs/IZ_Guard_Rifleman.et"
	};

	//------------------------------------------------------------------------------------------------
	static ResourceName GetGuard(int kind)
	{
		return GUARDS[kind];
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName GetCar()
	{
		return CARS.GetRandomElement();
	}
}
