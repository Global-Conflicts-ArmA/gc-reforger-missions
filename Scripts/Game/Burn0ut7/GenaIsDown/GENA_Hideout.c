//! One doorway of a house, where the crew piled up sandbags.
[BaseContainerProps()]
class GENA_Doorway
{
	[Attribute("0 0 0", UIWidgets.Coords, "World position of the barricade, on the floor.")]
	vector m_vPlace;

	[Attribute("0", UIWidgets.EditBox, "Heading out through the door, in degrees.")]
	float m_fHeading;
}

//! A house near the middle of town where the crew can wake up.
[BaseContainerProps(), SCR_BaseContainerCustomTitleField("m_sName")]
class GENA_Hideout
{
	[Attribute("", UIWidgets.EditBox, "Name for the server log.")]
	string m_sName;

	[Attribute("0 0 0", UIWidgets.Coords, "World position where the pilot wakes up, on the floor.")]
	vector m_vPilotPlace;

	[Attribute("0 0 0", UIWidgets.Coords, "World position where the operator wakes up, on the floor.")]
	vector m_vOperatorPlace;

	[Attribute("0 0 0", UIWidgets.Coords, "World position of the beacon, on the floor.")]
	vector m_vBeaconPlace;

	[Attribute("", UIWidgets.Object, "Every door that leads outside.")]
	ref array<ref GENA_Doorway> m_aDoorways;
}
