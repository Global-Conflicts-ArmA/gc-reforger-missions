//! Insurgency: the numbers a mission maker may want to change.
[BaseContainerProps()]
class WADE_INS_Settings
{
	[Attribute("100", UIWidgets.EditBox, "Side of a red square, in meters. The map shapes in the world have to match.", params: "50 500")]
	float m_fSquare;

	[Attribute("7", UIWidgets.EditBox, "About how many minutes pass before insurgents move back into squares the platoon has left. 0 keeps every square clear.", params: "0 120")]
	float m_fFillAgain;

	[Attribute("5", UIWidgets.EditBox, "Weapons caches to hide.", params: "1 14")]
	int m_iCaches;

	[Attribute("9", UIWidgets.EditBox, "Roadside bombs.", params: "0 40")]
	int m_iBombs;

	[Attribute("2", UIWidgets.EditBox, "Camps the insurgents hold, out of all the camps on the map.", params: "0 12")]
	int m_iStrongholds;

	[Attribute("60", UIWidgets.EditBox, "Most insurgents on their feet at the same time.", params: "10 150")]
	int m_iMostFighters;

	[Attribute("22", UIWidgets.EditBox, "Most civilians at the same time.", params: "0 60")]
	int m_iMostCivilians;

	[Attribute("600", UIWidgets.EditBox, "Caches, hostage and commander keep this distance from each other where the map allows, in meters.", params: "0 5000")]
	float m_fSecretSpacing;

	[Attribute("1500", UIWidgets.EditBox, "Caches, hostage and commander are at least this far from the airfield, in meters.", params: "0 10000")]
	float m_fSecretDistance;

	[Attribute("1000", UIWidgets.EditBox, "A patrol base has to be at least this far from the airfield, in meters.", params: "0 10000")]
	float m_fPatrolBaseDistance;

	[Attribute("0.22", UIWidgets.Slider, "Chance to find intel on a dead insurgent.", params: "0 1 0.01")]
	float m_fSearchChance;

	[Attribute("0.35", UIWidgets.Slider, "Chance that the last man of a beaten squad surrenders to players nearby.", params: "0 1 0.01")]
	float m_fSurrender;

	[Attribute("60", UIWidgets.EditBox, "Players who can come back in all.", params: "0 500")]
	int m_iTickets;

	[Attribute("180", UIWidgets.EditBox, "Seconds between two waves of reinforcements.", params: "30 3600")]
	float m_fWave;
}
