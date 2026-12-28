//! On Station: the soldiers and vehicles one side of a task is built from.
class WADE_OS_Side
{
	static const string AMERICANS = "RHS_USAF";
	static const string RUSSIANS = "RHS_AFRF";
	static const string SEPARATISTS = "GC_SEPARATIST";
	static const string CIVILIANS = "CIV";

	string m_sFaction;
	//! What friendly voices call them on the radio.
	string m_sName;
	ResourceName m_sLeader;
	ResourceName m_sRifleman;
	ResourceName m_sAutorifleman;
	ResourceName m_sMachineGunner;
	ResourceName m_sLauncher;
	ResourceName m_sMedic;
	ResourceName m_sSharpshooter;
	ResourceName m_sOfficer;
	ResourceName m_sRadioman;
	ResourceName m_sDriver;
	ResourceName m_sGunner;
	ResourceName m_sMortarman;
	ref array<ResourceName> m_aTrucks = {};
	ref array<ResourceName> m_aCars = {};
	ref array<ResourceName> m_aGunCars = {};
	ref array<ResourceName> m_aArmor = {};

	//------------------------------------------------------------------------------------------------
	static WADE_OS_Side Americans()
	{
		WADE_OS_Side side = new WADE_OS_Side();
		side.m_sFaction = AMERICANS;
		side.m_sName = "friendly forces";
		side.m_sLeader = WADE_OS_Prefabs.US_LEADER;
		side.m_sRifleman = WADE_OS_Prefabs.US_RIFLEMAN;
		side.m_sAutorifleman = WADE_OS_Prefabs.US_AUTORIFLEMAN;
		side.m_sMachineGunner = WADE_OS_Prefabs.US_MACHINE_GUNNER;
		side.m_sLauncher = WADE_OS_Prefabs.US_LAUNCHER;
		side.m_sMedic = WADE_OS_Prefabs.US_MEDIC;
		side.m_sSharpshooter = WADE_OS_Prefabs.US_MARKSMAN;
		side.m_sOfficer = WADE_OS_Prefabs.US_OFFICER;
		side.m_sRadioman = WADE_OS_Prefabs.US_RADIOMAN;
		side.m_sDriver = WADE_OS_Prefabs.US_CREWMAN;
		side.m_sGunner = WADE_OS_Prefabs.US_CREWMAN;
		side.m_sMortarman = WADE_OS_Prefabs.US_RIFLEMAN;
		side.m_aTrucks = {WADE_OS_Prefabs.US_TRUCK, WADE_OS_Prefabs.US_TRUCK_OPEN};
		side.m_aCars = {WADE_OS_Prefabs.US_HUMVEE, WADE_OS_Prefabs.US_HUMVEE_COVERED};
		side.m_aGunCars = {WADE_OS_Prefabs.US_HUMVEE_ARMED, WADE_OS_Prefabs.US_GUNTRUCK};
		side.m_aArmor = {WADE_OS_Prefabs.US_STRYKER};
		return side;
	}

	//------------------------------------------------------------------------------------------------
	static WADE_OS_Side Russians()
	{
		WADE_OS_Side side = new WADE_OS_Side();
		side.m_sFaction = RUSSIANS;
		side.m_sName = "Russian infantry";
		side.m_sLeader = WADE_OS_Prefabs.RU_LEADER;
		side.m_sRifleman = WADE_OS_Prefabs.RU_RIFLEMAN;
		side.m_sAutorifleman = WADE_OS_Prefabs.RU_AUTORIFLEMAN;
		side.m_sMachineGunner = WADE_OS_Prefabs.RU_MACHINE_GUNNER;
		side.m_sLauncher = WADE_OS_Prefabs.RU_LAUNCHER;
		side.m_sMedic = WADE_OS_Prefabs.RU_MEDIC;
		side.m_sSharpshooter = WADE_OS_Prefabs.RU_SHARPSHOOTER;
		side.m_sOfficer = WADE_OS_Prefabs.RU_COMMANDER;
		side.m_sRadioman = WADE_OS_Prefabs.RU_RADIOMAN;
		side.m_sDriver = WADE_OS_Prefabs.RU_DRIVER;
		side.m_sGunner = WADE_OS_Prefabs.RU_GUNNER;
		side.m_sMortarman = WADE_OS_Prefabs.RU_MORTARMAN;
		side.m_aTrucks = {WADE_OS_Prefabs.RU_TRUCK, WADE_OS_Prefabs.RU_TRUCK_OPEN};
		side.m_aCars = {WADE_OS_Prefabs.RU_JEEP, WADE_OS_Prefabs.RU_JEEP_OPEN, WADE_OS_Prefabs.RU_VAN_TRANSPORT};
		side.m_aGunCars = {WADE_OS_Prefabs.RU_JEEP_PKM, WADE_OS_Prefabs.RU_TIGR_PKM};
		side.m_aArmor = {WADE_OS_Prefabs.RU_BRDM, WADE_OS_Prefabs.RU_BTR70, WADE_OS_Prefabs.RU_BMP1P};
		return side;
	}

	//------------------------------------------------------------------------------------------------
	static WADE_OS_Side Separatists()
	{
		WADE_OS_Side side = new WADE_OS_Side();
		side.m_sFaction = SEPARATISTS;
		side.m_sName = "Separatist fighters";
		side.m_sLeader = WADE_OS_Prefabs.SEP_LEADER;
		side.m_sRifleman = WADE_OS_Prefabs.SEP_RIFLEMAN;
		side.m_sAutorifleman = WADE_OS_Prefabs.SEP_AUTORIFLEMAN;
		side.m_sMachineGunner = WADE_OS_Prefabs.SEP_MACHINE_GUNNER;
		side.m_sLauncher = WADE_OS_Prefabs.SEP_LAUNCHER;
		side.m_sMedic = WADE_OS_Prefabs.SEP_MEDIC;
		side.m_sSharpshooter = WADE_OS_Prefabs.SEP_SHARPSHOOTER;
		side.m_sOfficer = WADE_OS_Prefabs.SEP_OFFICER;
		side.m_sRadioman = WADE_OS_Prefabs.SEP_SERGEANT;
		side.m_sDriver = WADE_OS_Prefabs.SEP_CREWMAN;
		side.m_sGunner = WADE_OS_Prefabs.SEP_CREWMAN;
		side.m_sMortarman = WADE_OS_Prefabs.SEP_RIFLEMAN;
		side.m_aTrucks = {WADE_OS_Prefabs.RU_TRUCK_OPEN, WADE_OS_Prefabs.RU_TRUCK};
		side.m_aCars = {WADE_OS_Prefabs.SEP_JEEP, WADE_OS_Prefabs.RU_VAN};
		side.m_aGunCars = {WADE_OS_Prefabs.SEP_JEEP_PKM, WADE_OS_Prefabs.RU_JEEP_PKM};
		side.m_aArmor = {WADE_OS_Prefabs.RU_BRDM, WADE_OS_Prefabs.RU_BMP1};
		return side;
	}

	//------------------------------------------------------------------------------------------------
	static WADE_OS_Side Civilians()
	{
		WADE_OS_Side side = new WADE_OS_Side();
		side.m_sFaction = CIVILIANS;
		side.m_sName = "civilians";
		side.m_sLeader = WADE_OS_Prefabs.CIV_ANY;
		side.m_sRifleman = WADE_OS_Prefabs.CIV_ANY;
		side.m_sDriver = WADE_OS_Prefabs.CIV_ANY;
		side.m_aTrucks = {WADE_OS_Prefabs.CIV_TRUCK, WADE_OS_Prefabs.CIV_BUS};
		side.m_aCars = {WADE_OS_Prefabs.CIV_CAR, WADE_OS_Prefabs.CIV_VAN, WADE_OS_Prefabs.CIV_JEEP, WADE_OS_Prefabs.CIV_CARGO_VAN};
		return side;
	}

	//------------------------------------------------------------------------------------------------
	//! A rifle team or squad of any size: leader first, then its weapons, then riflemen.
	array<ResourceName> Squad(int count)
	{
		array<ResourceName> order = {m_sLeader, m_sMachineGunner, m_sRifleman, m_sAutorifleman, m_sLauncher, m_sRifleman, m_sMedic, m_sRifleman, m_sAutorifleman, m_sRifleman};
		array<ResourceName> team = {};
		for (int i = 0; i < count; i++)
		{
			team.Insert(order[i % order.Count()]);
		}

		return team;
	}

	//------------------------------------------------------------------------------------------------
	//! Light team without a launcher or a machine gun: guards, workers with rifles, runners.
	array<ResourceName> Guards(int count)
	{
		array<ResourceName> team = {};
		for (int i = 0; i < count; i++)
		{
			if (i % 4 == 3)
				team.Insert(m_sAutorifleman);
			else
				team.Insert(m_sRifleman);
		}

		return team;
	}

	//------------------------------------------------------------------------------------------------
	//! The same soldier several times.
	static array<ResourceName> Many(ResourceName soldier, int count)
	{
		array<ResourceName> team = {};
		for (int i = 0; i < count; i++)
		{
			team.Insert(soldier);
		}

		return team;
	}
}
