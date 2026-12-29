//! A job in the garrison and the soldiers who can turn up in it.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class WADE_CL_Role
{
	[Attribute("", UIWidgets.EditBox, "Short name used by the lists below, without spaces.")]
	string m_sName;

	[Attribute("", UIWidgets.ResourceNamePicker, "Characters for this job, picked at random.", "et")]
	ref array<ResourceName> m_aCharacters;
}

//! A kind of position: which gun stands in it and who mans it. All places are measured from the named entity it
//! belongs to, so a position can be moved in the editor and its men move with it.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class WADE_CL_PostType
{
	[Attribute("", UIWidgets.EditBox, "Name used by the enemy sets.")]
	string m_sName;

	[Attribute("", UIWidgets.ResourceNamePicker, "Gun that is brought in when the position is manned.", "et")]
	ResourceName m_sGun;

	[Attribute("0 0 0", UIWidgets.EditBox, "Place of the gun: right, up and forward in meters.")]
	vector m_vGunPlace;

	[Attribute("", UIWidgets.EditBox, "Role of the soldier on the gun.")]
	string m_sGunner;

	[Attribute("", UIWidgets.EditBox, "The other soldiers: role, right, up, forward in meters, heading in degrees.")]
	ref array<string> m_aSoldiers;

	[Attribute("0", UIWidgets.EditBox, "Meters around the position that the soldiers guard. With zero nobody leaves the spot he starts on.", params: "0 500")]
	float m_fGuardRadius;
}

[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class WADE_CL_PatrolRoute
{
	[Attribute("", UIWidgets.EditBox, "Name used by the enemy sets.")]
	string m_sName;

	[Attribute("", UIWidgets.EditBox, "The loop the patrol walks: x z; x z; ...")]
	string m_sPlaces;
}

//! The positions of one kind that are manned in an enemy set.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sType")]
class WADE_CL_Garrison
{
	[Attribute("", UIWidgets.EditBox, "Kind of position.")]
	string m_sType;

	[Attribute("", UIWidgets.EditBox, "Names of the entities in the world.")]
	ref array<string> m_aPlaces;
}

//! A crewed vehicle that belongs to an enemy set: parked, or driving its road back and forth.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class WADE_CL_SetVehicle
{
	[Attribute("", UIWidgets.EditBox, "Name for the log.")]
	string m_sName;

	[Attribute("", UIWidgets.ResourceNamePicker, "Vehicle.", "et")]
	ResourceName m_sVehicle;

	[Attribute("", UIWidgets.EditBox, "Role of the driver.")]
	string m_sDriver;

	[Attribute("", UIWidgets.EditBox, "Role of the gunner. Empty leaves the gun alone.")]
	string m_sGunner;

	[Attribute("", UIWidgets.EditBox, "Roles of the passengers.")]
	ref array<string> m_aPassengers;

	[Attribute("", UIWidgets.EditBox, "Where it stands, or the road it drives back and forth: x z; x z; ... It faces the second place.")]
	string m_sPlaces;

	[Attribute("0", UIWidgets.CheckBox, "Drives the road instead of standing at its first place.")]
	bool m_bDrives;
}

[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class WADE_CL_EnemySet
{
	[Attribute("", UIWidgets.EditBox, "Name for the log.")]
	string m_sName;

	[Attribute("", UIWidgets.EditBox, "Key of the landing zone this set is made for. Empty fits any.")]
	string m_sLandingZone;

	[Attribute("", UIWidgets.Object, "Positions that are manned.")]
	ref array<ref WADE_CL_Garrison> m_aGarrison;

	[Attribute("", UIWidgets.EditBox, "Patrol routes to choose from.")]
	ref array<string> m_aPatrols;

	[Attribute("4", UIWidgets.EditBox, "Patrols that go out.", params: "0 20")]
	int m_iPatrols;

	[Attribute("", UIWidgets.EditBox, "Name of the mortar pit in the world.")]
	string m_sMortarPit;

	[Attribute("", UIWidgets.Object, "Crewed vehicles.")]
	ref array<ref WADE_CL_SetVehicle> m_aVehicles;
}
