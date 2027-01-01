//! A town the platoon can be sent against.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class GEORGE_IM_Town
{
	[Attribute("", UIWidgets.EditBox, "Name on the map and in the briefing.")]
	string m_sName;

	[Attribute("0 0 0", UIWidgets.Coords, "Center of the objective. The height is taken from the terrain.")]
	vector m_vCenter;

	[Attribute("0", UIWidgets.CheckBox, "No town: a trench system is built here.")]
	bool m_bOpen;

	[Attribute("0", UIWidgets.CheckBox, "Never gives way to a trench system in open country.")]
	bool m_bFixed;
}

//! Three towns that lie within two kilometers of each other's center.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class GEORGE_IM_Area
{
	[Attribute("", UIWidgets.EditBox, "Name of the area, used in the log.")]
	string m_sName;

	[Attribute("", UIWidgets.Object, "Exactly three towns.")]
	ref array<ref GEORGE_IM_Town> m_aTowns;
}

//! One possible set of vehicles behind the platoon's start.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class GEORGE_IM_MotorPool
{
	[Attribute("", UIWidgets.EditBox, "How the briefing describes the vehicles.")]
	string m_sName;

	[Attribute("", UIWidgets.ResourceAssignArray, "Vehicles.", "et")]
	ref array<ResourceName> m_aVehicles;
}

//! The soldiers of one Russian squad.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class GEORGE_IM_Squad
{
	[Attribute("", UIWidgets.EditBox, "Name of the squad, used in the log.")]
	string m_sName;

	[Attribute("", UIWidgets.ResourceAssignArray, "Soldiers, leader first.", "et")]
	ref array<ResourceName> m_aSoldiers;
}

//! The parts of the briefing that do not depend on the area.
[BaseContainerProps()]
class GEORGE_IM_BriefingConfig
{
	[Attribute("", UIWidgets.EditBox, "Who attacks, as the start of a sentence.")]
	string m_sAttacker;

	[Attribute("", UIWidgets.EditBoxMultiline, "Friendly forces.")]
	string m_sFriendly;

	[Attribute("", UIWidgets.EditBoxMultiline, "Enemy forces.")]
	string m_sEnemy;

	[Attribute("", UIWidgets.EditBoxMultiline, "Execution: concept, tasks and coordinating instructions.")]
	string m_sExecution;

	[Attribute("", UIWidgets.EditBoxMultiline, "Service and support: vehicles, medics, ammunition.")]
	string m_sSupport;

	[Attribute("", UIWidgets.EditBoxMultiline, "Command and signal: chain of command and radio nets.")]
	string m_sComsig;

	[Attribute("", UIWidgets.EditBoxMultiline, "Mission notes.")]
	string m_sNotes;

	[Attribute("infantry", UIWidgets.EditBox, "NATO symbol of the attackers, a name from the BLUFOR group flags.")]
	string m_sOwnSymbol;

	[Attribute("", UIWidgets.EditBox, "Name of the attackers on the map. Empty for no symbol.")]
	string m_sOwnLabel;

	[Attribute("motorized-infantry", UIWidgets.EditBox, "NATO symbol of the defenders, a name from the OPFOR group flags.")]
	string m_sEnemySymbol;

	[Attribute("", UIWidgets.EditBox, "Strength of the defenders of one objective on the map. Empty for no symbols.")]
	string m_sEnemyLabel;

	[Attribute("", UIWidgets.EditBox, "Strength of the patrols between the objectives on the map. Empty for no symbol.")]
	string m_sPatrolLabel;
}

//! What the Russian side is made of.
[BaseContainerProps()]
class GEORGE_IM_EnemyConfig
{
	[Attribute("RHS_AFRF", UIWidgets.EditBox, "Faction of the defenders.")]
	FactionKey m_sFaction;

	[Attribute("", UIWidgets.ResourceNamePicker, "Empty AI group.", "et")]
	ResourceName m_sGroup;

	[Attribute("", UIWidgets.Object, "Squad with the platoon leader. Every objective gets one.")]
	ref GEORGE_IM_Squad m_CommandSquad;

	[Attribute("", UIWidgets.Object, "Squads that fill up the platoons, picked at random.")]
	ref array<ref GEORGE_IM_Squad> m_aSquads;

	[Attribute("5", UIWidgets.EditBox, "Squads on each objective, including the command squad.", params: "1 12")]
	int m_iSquads;

	[Attribute("", UIWidgets.ResourceNamePicker, "Armored vehicle.", "et")]
	ResourceName m_sArmor;

	[Attribute("", UIWidgets.ResourceNamePicker, "Driver and gunner of the armored vehicles.", "et")]
	ResourceName m_sCrew;

	[Attribute("3", UIWidgets.EditBox, "Fewest armored vehicles on an objective.", params: "0 10")]
	int m_iMinArmor;

	[Attribute("4", UIWidgets.EditBox, "Most armored vehicles on an objective.", params: "0 10")]
	int m_iMaxArmor;

	[Attribute("", UIWidgets.ResourceAssignArray, "Empty vehicles that may be parked on an objective.", "et")]
	ref array<ResourceName> m_aParked;

	[Attribute("1", UIWidgets.EditBox, "Fewest parked vehicles on an objective.", params: "0 10")]
	int m_iMinParked;

	[Attribute("3", UIWidgets.EditBox, "Most parked vehicles on an objective.", params: "0 10")]
	int m_iMaxParked;

	[Attribute("0.5", UIWidgets.EditBox, "Chance that the roving patrol rides in an armored vehicle instead of walking.", params: "0 1")]
	float m_fMountedPatrolChance;

	[Attribute("0", UIWidgets.EditBox, "Squads that patrol outside the objectives. With zero there is one roving patrol instead.", params: "0 24")]
	int m_iPatrolSquads;

	[Attribute("0", UIWidgets.EditBox, "How many of these squads ride in an armored vehicle.", params: "0 24")]
	int m_iPatrolArmor;

	[Attribute("300", UIWidgets.EditBox, "Shortest distance of the patrols from their objective in meters.", params: "100 3000")]
	float m_fPatrolNearest;

	[Attribute("750", UIWidgets.EditBox, "Longest distance of the patrols from their objective in meters.", params: "100 3000")]
	float m_fPatrolFarthest;

	[Attribute("0.25", UIWidgets.EditBox, "Smallest share of the patrolling squads that goes to a fight.", params: "0 1")]
	float m_fMinResponse;

	[Attribute("0.5", UIWidgets.EditBox, "Largest share of the patrolling squads that is in action at the same time.", params: "0 1")]
	float m_fMaxResponse;

	[Attribute("0", UIWidgets.EditBox, "Garrisons and patrols are only brought in when a player is this near in meters, or a little farther away without a clear view. With zero everybody is there from the start.", params: "0 5000")]
	float m_fWakeDistance;

	[Attribute("0", UIWidgets.EditBox, "Most enemies alive at the same time. Others wait off the map until there is room. Only works together with the distance above. With zero there is no limit.", params: "0 1000")]
	int m_iMaxPresent;

	//------------------------------------------------------------------------------------------------
	bool IsValid()
	{
		return !m_sGroup.IsEmpty() && !m_sArmor.IsEmpty() && !m_sCrew.IsEmpty() && m_CommandSquad && m_aSquads && !m_aSquads.IsEmpty();
	}
}
