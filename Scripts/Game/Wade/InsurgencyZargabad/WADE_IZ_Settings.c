//! Insurgency on Zargabad: the numbers a mission maker may want to change. The defaults are those of the Arma 3 mission.
[BaseContainerProps()]
class WADE_IZ_Settings
{
	[Attribute("12", UIWidgets.EditBox, "Ammo caches to destroy, unless the squad leader picks another number in the briefing. There is only one at a time.", params: "1 50")]
	int m_iCaches;

	[Attribute("15", UIWidgets.Slider, "Chance in percent that a dead insurgent leaves a suitcase with intel.", params: "0 100 1")]
	int m_iIntel;

	[Attribute("20", UIWidgets.Slider, "Chance in percent that a square has a patrol on foot.", params: "0 100 1")]
	int m_iPatrol;

	[Attribute("15", UIWidgets.Slider, "Chance in percent that a square has a light vehicle.", params: "0 100 1")]
	int m_iCar;

	[Attribute("20", UIWidgets.Slider, "Chance in percent that one of the armor squares has an armored vehicle.", params: "0 100 1")]
	int m_iArmor;

	[Attribute("120", UIWidgets.EditBox, "Most insurgents at the same time. The squares closest to the players come first.", params: "10 300")]
	int m_iMostFighters;

	[Attribute("10", UIWidgets.EditBox, "Bomb strikes the squad leader can call.", params: "0 100")]
	int m_iStrikes;

	[Attribute("300", UIWidgets.EditBox, "Seconds between two bomb strikes.", params: "0 3600")]
	float m_fStrikePause;

	[Attribute("300", UIWidgets.EditBox, "Seconds between two cleanups of bodies and wrecks.", params: "30 3600")]
	int m_iCleanup;
}

//! Insurgency on Zargabad: a town where the ammo cache can be.
[BaseContainerProps(), SCR_BaseContainerCustomTitleField("m_sName")]
class WADE_IZ_Town
{
	[Attribute("", UIWidgets.EditBox, "Name, for the log.")]
	string m_sName;

	[Attribute("0 0 0", UIWidgets.EditBox, "Middle of the town.", params: "inf inf 0 purpose=coords space=world")]
	vector m_vCenter;

	[Attribute("300", UIWidgets.EditBox, "Radius in meters.", params: "50 2000")]
	float m_fRadius;
}

//! Insurgency on Zargabad: vehicles of the platoon that come back to where they started.
[BaseContainerProps(), SCR_BaseContainerCustomTitleField("m_fDelay")]
class WADE_IZ_VehicleSet
{
	[Attribute("", UIWidgets.EditBox, "Names of vehicles in the world.")]
	ref array<string> m_aNames;

	[Attribute("300", UIWidgets.EditBox, "Seconds until a lost vehicle is replaced.", params: "0 7200")]
	float m_fDelay;
}

//! Insurgency on Zargabad: a pad that repairs, refuels and rearms vehicles standing on it.
[BaseContainerProps(), SCR_BaseContainerCustomTitleField("m_sName")]
class WADE_IZ_PadConfig
{
	[Attribute("", UIWidgets.EditBox, "Name of an entity in the middle of the pad.")]
	string m_sName;

	[Attribute("5 0 5", UIWidgets.EditBox, "Half of the pad's size.")]
	vector m_vHalf;
}
