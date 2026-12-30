//! Insurgency: the numbers a mission maker may want to change.
[BaseContainerProps()]
class WADE_INS_Settings
{
	[Attribute("100", UIWidgets.EditBox, "Side of a red square, in meters. The map shapes in the world have to match.", params: "50 500")]
	float m_fSquare;

	[Attribute("7", UIWidgets.EditBox, "About how many minutes pass before insurgents move back into squares the platoon has left. 0 keeps every square clear.", params: "0 120")]
	float m_fFillAgain;

	[Attribute("400", UIWidgets.EditBox, "Points the platoon needs to win.", params: "50 5000")]
	int m_iPointsToWin;

	[Attribute("3", UIWidgets.EditBox, "Weapons caches to hide.", params: "1 14")]
	int m_iCaches;

	[Attribute("9", UIWidgets.EditBox, "Roadside bombs.", params: "0 40")]
	int m_iBombs;

	[Attribute("2", UIWidgets.EditBox, "Camps the insurgents hold, out of all the camps on the map.", params: "0 12")]
	int m_iStrongholds;

	[Attribute("2", UIWidgets.EditBox, "Towns the insurgents hold in strength. They are on the map from the start.", params: "0 6")]
	int m_iGarrisons;

	[Attribute("3000", UIWidgets.EditBox, "Towns held in strength are at least this far from each other, in meters.", params: "0 20000")]
	float m_fGarrisonSpacing;

	[Attribute("4", UIWidgets.EditBox, "Roadblocks with a machine gun car at the same time.", params: "0 12")]
	int m_iCheckpoints;

	[Attribute("3", UIWidgets.EditBox, "Situations at the same time: a hostage, a commander, an abandoned truck. Each is replaced a while after it is over.", params: "0 3")]
	int m_iSituations;

	[Attribute("20", UIWidgets.EditBox, "How many families the platoon can help with money.", params: "0 200")]
	int m_iMoney;

	[Attribute("600", UIWidgets.EditBox, "Seconds until a lost vehicle is replaced on the airfield.", params: "30 7200")]
	float m_fVehicleReturn;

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

	[Attribute("0", UIWidgets.EditBox, "Points to win on top for every player above the number below, counted from the most players at any time.", params: "0 200")]
	int m_iPointsPerPlayer;

	[Attribute("8", UIWidgets.EditBox, "Players who don't raise the points to win.", params: "0 128")]
	int m_iFreePlayers;

	[Attribute("0", UIWidgets.EditBox, "Seconds until the insurgents plant another bomb for one that is gone. 0 plants none.", params: "0 7200")]
	float m_fBombReturn;

	[Attribute("0", UIWidgets.CheckBox, "A bomb factory somewhere in the houses. New bombs come twice as fast while it stands.")]
	bool m_bFactory;

	[Attribute("0", UIWidgets.CheckBox, "Minefields, car bombs, helicopter crashes and convoys come up as situations too.")]
	bool m_bMoreSituations;

	[Attribute("0", UIWidgets.EditBox, "About how many minutes pass before the insurgents bring a mortar into range of the airfield. 0 for no mortars.", params: "0 120")]
	float m_fMortar;

	[Attribute("0.4", UIWidgets.Slider, "Share of the shells the airfield's defenses hit in the air.", params: "0 1 0.01")]
	float m_fIntercept;

	[Attribute("0", UIWidgets.Slider, "Chance that a machine gun car has a grenade launcher instead.", params: "0 1 0.01")]
	float m_fHeavyGun;

	[Attribute("0", UIWidgets.EditBox, "Civilian cars on the roads at the same time.", params: "0 8")]
	int m_iTraffic;

	[Attribute("0", UIWidgets.Slider, "Chance that a village turns on the platoon when it puts an innocent villager in cuffs.", params: "0 1 0.01")]
	float m_fBetrayal;

	[Attribute("0", UIWidgets.Slider, "Chance that somebody in a hostile town is an insurgent with a hidden pistol.", params: "0 1 0.01")]
	float m_fTurncoat;

	[Attribute("0", UIWidgets.EditBox, "Nobody shoots or throws grenades this close to where the platoon starts, in meters. 0 allows it.", params: "0 1000")]
	float m_fQuietZone;

	[Attribute("0", UIWidgets.Slider, "Chance that a round from a captured weapon is a dud.", params: "0 0.2 0.001")]
	float m_fDud;

	[Attribute("0", UIWidgets.CheckBox, "Only pilots fly helicopters, and only while a squad or team leader is in the field.")]
	bool m_bPilotsOnly;

	[Attribute("0", UIWidgets.CheckBox, "Travel between the airfield and the patrol base.")]
	bool m_bTravel;

	[Attribute("0", UIWidgets.EditBox, "Sandbag walls the platoon can build at a patrol base with the supplies of one truck.", params: "0 20")]
	int m_iSandbags;

	[Attribute("", UIWidgets.EditBox, "Name of the file on the server that keeps the progress for the next session, without an ending. Empty keeps nothing.")]
	string m_sSave;
}
