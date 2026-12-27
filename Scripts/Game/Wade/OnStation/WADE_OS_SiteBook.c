//! Kinds of ground the tasks are built on.
enum WADE_OS_ESite
{
	FIELD,
	CAMP,
	DEPOT,
	COMPOUND,
	VILLAGE,
	OUTPOST,
	RELAY,
	COAST,
	CROSSING
}

[BaseContainerProps(), SCR_BaseContainerCustomTitleEnum(WADE_OS_ESite, "m_eKind")]
class WADE_OS_SiteList
{
	[Attribute("0", UIWidgets.ComboBox, "What these places are good for.", enums: ParamEnumArray.FromEnum(WADE_OS_ESite))]
	WADE_OS_ESite m_eKind;

	[Attribute("", UIWidgets.EditBox, "One place per entry: x z heading radius. The heading points to the open side, along the road, or out to sea.")]
	ref array<string> m_aPlaces;
}

[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class WADE_OS_RoadEntry
{
	[Attribute("", UIWidgets.EditBox, "Name for whoever reads the file.")]
	string m_sName;

	[Attribute("", UIWidgets.EditBox, "Points along the middle of the road: x z; x z; ...")]
	string m_sPoints;
}

//! On Station: every checked place on the map the tasks may use. Prepared from the terrain itself.
[BaseContainerProps(configRoot: true)]
class WADE_OS_SiteBook
{
	[Attribute("", UIWidgets.Object, "Places by kind.")]
	ref array<ref WADE_OS_SiteList> m_aSites;

	[Attribute("", UIWidgets.Object, "Roads that vehicles drive.")]
	ref array<ref WADE_OS_RoadEntry> m_aRoads;

	[Attribute("", UIWidgets.Object, "Footpaths and valleys that people walk.")]
	ref array<ref WADE_OS_RoadEntry> m_aTrails;

	[Attribute("", UIWidgets.EditBox, "Places people know by name: x z name.")]
	ref array<string> m_aNames;
}
