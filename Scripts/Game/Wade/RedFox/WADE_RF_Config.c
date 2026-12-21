//! Red Fox: one objective the platoon must search for the Soviet officer.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Red Fox objective")]
class WADE_RF_Objective
{
	[Attribute("", UIWidgets.EditBox, "Short key used in state names, such as A (states entered_A, searched_A, officer_A and cleared_A).")]
	string m_sKey;

	[Attribute("", UIWidgets.EditBox, "Named entity at the objective center, usually its map marker.")]
	string m_sCenter;

	[Attribute("170", UIWidgets.EditBox, "Objective radius on the ground, in metres.", params: "20 1000")]
	float m_fRadius;

	[Attribute("", UIWidgets.EditBox, "Places the officer can appear, as \"X Z\" world coordinates.")]
	ref array<string> m_aOfficerSpots;

	vector m_vCenter;
	bool m_bEntered;
	bool m_bPresent;
	bool m_bCleared;
	float m_fClearSince = -1;
}

//! A vehicle with the characters that ride in it.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Red Fox vehicle")]
class WADE_RF_VehicleTemplate
{
	[Attribute("", UIWidgets.ResourceNamePicker, "Vehicle prefab.", "et")]
	ResourceName m_sVehicle;

	[Attribute("", UIWidgets.ResourceNamePicker, "Driver.", "et")]
	ResourceName m_sDriver;

	[Attribute("", UIWidgets.ResourceNamePicker, "Gunner for the vehicle's gun. Leave empty for unarmed vehicles.", "et")]
	ResourceName m_sGunner;

	[Attribute("", UIWidgets.ResourceNamePicker, "Squad riding in the back, in seat order. They get out and fight on foot.", "et")]
	ref array<ResourceName> m_aPassengers;
}

//! A QRF wave: launches once the platoon has entered enough objectives.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Red Fox QRF wave")]
class WADE_RF_QrfWave
{
	[Attribute("", UIWidgets.EditBox, "Name used in log lines.")]
	string m_sName;

	[Attribute("1", UIWidgets.EditBox, "The wave launches once this many different objectives have been entered.", params: "1 16")]
	int m_iEntries;

	[Attribute("240", UIWidgets.EditBox, "Shortest delay after the trigger, in seconds.", params: "0 3600")]
	float m_fDelayMin;

	[Attribute("360", UIWidgets.EditBox, "Longest delay after the trigger, in seconds.", params: "0 3600")]
	float m_fDelayMax;

	[Attribute("", UIWidgets.Object, "Vehicles in the wave, lead vehicle first. Each takes the next point of the approach.")]
	ref array<ref WADE_RF_VehicleTemplate> m_aVehicles;

	bool m_bLaunched;
	float m_fLaunchAt = -1;
}

//! A road the QRF can come in on.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Red Fox QRF approach")]
class WADE_RF_Approach
{
	[Attribute("", UIWidgets.EditBox, "Name used in log lines.")]
	string m_sName;

	[Attribute("", UIWidgets.EditBox, "Spawn points along the road as \"X Z\", the one nearest the AO first.")]
	ref array<string> m_aPoints;
}

//! A vehicle patrol that drives a loop of road points for the whole mission.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Red Fox vehicle patrol")]
class WADE_RF_Patrol
{
	[Attribute("", UIWidgets.EditBox, "Name used in log lines.")]
	string m_sName;

	[Attribute("", UIWidgets.Object, "The patrol vehicle and its crew.")]
	ref WADE_RF_VehicleTemplate m_Vehicle;

	[Attribute("", UIWidgets.EditBox, "Route points as \"X Z\". The patrol spawns on the first and loops through all of them.")]
	ref array<string> m_aRoute;
}

//! Runtime state of one spawned AI vehicle and the groups that came with it.
class WADE_RF_Unit
{
	string m_sLabel;
	IEntity m_Vehicle;
	SCR_AIGroup m_Crew;
	SCR_AIGroup m_Gunner;
	SCR_AIGroup m_Squad;
	bool m_bDismounted;
	bool m_bDriverMerged;
	float m_fHaltedAt = -1;
	float m_fDismountedAt = -1;
	int m_iDriveTarget = -1;
	vector m_vLastPos;
	float m_fLastMoved;
	int m_iStuckTries;
	float m_fGoAt;
	int m_iPathIndex;
	int m_iCrewSeen;
	int m_iGunnerSeen;
	int m_iSquadSeen;
	IEntity m_CrewOrder;
	IEntity m_SquadOrder;
	float m_fSquadOrderTime;
	ref array<IEntity> m_aRoute;
}

//! A fixed task at one site. Finishing enough of them and getting back to the patrol base ends the mission.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Red Fox task")]
class WADE_RF_Task
{
	[Attribute("", UIWidgets.EditBox, "Objective key; finishing the task sets the state done_<key>.")]
	string m_sKey;

	[Attribute("0", UIWidgets.ComboBox, "What finishes the task.", enums: {ParamEnum("Destroy the named entity", "0"), ParamEnum("Kill the officer", "1"), ParamEnum("Pick up the intel", "2")})]
	int m_iType;

	[Attribute("", UIWidgets.EditBox, "Named entity to destroy (Destroy only).")]
	string m_sEntity;

	IEntity m_Target;
	bool m_bDone;
}
