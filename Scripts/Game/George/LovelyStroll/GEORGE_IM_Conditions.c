//! True once a share of all Russians that were brought into the world is dead.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Lovely Stroll: enemy losses")]
class GEORGE_IM_EnemyLossesScript : GC_MissionScript
{
	[Attribute("0.8", UIWidgets.EditBox, "Share of the enemy that has to be killed.", params: "0.01 1")]
	protected float m_fShare;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		GEORGE_IM_SetupComponent setup = GEORGE_IM_SetupComponent.GetActive();
		return setup && setup.HasEnemyLost(m_fShare);
	}
}

//! True once nobody of the platoon is left alive.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Lovely Stroll: platoon lost")]
class GEORGE_IM_PlatoonLostScript : GC_MissionScript
{
	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		GEORGE_IM_SetupComponent setup = GEORGE_IM_SetupComponent.GetActive();
		return setup && setup.IsPlatoonLost();
	}
}

//! True once players have entered this many objectives.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Lovely Stroll: objectives entered")]
class GEORGE_IM_EnteredScript : GC_MissionScript
{
	[Attribute("1", UIWidgets.EditBox, "Objectives players must have entered.", params: "1 3")]
	protected int m_iObjectives;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		GEORGE_IM_SetupComponent setup = GEORGE_IM_SetupComponent.GetActive();
		return setup && setup.GetDirector() && setup.GetDirector().CountTouched() >= m_iObjectives;
	}
}

//! True while the Russian commander is in this state.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Lovely Stroll: commander state")]
class GEORGE_IM_CommanderScript : GC_MissionScript
{
	[Attribute("3", UIWidgets.ComboBox, "State of the commander.", enums: ParamEnumArray.FromEnum(GEORGE_IM_ECommander))]
	protected GEORGE_IM_ECommander m_eState;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		GEORGE_IM_SetupComponent setup = GEORGE_IM_SetupComponent.GetActive();
		return setup && setup.GetDirector() && setup.GetDirector().GetCommanderState() == m_eState;
	}
}

//! Action: carries out one of the random events.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Lovely Stroll: event order")]
class GEORGE_IM_EventOrderScript : GC_MissionScript
{
	[Attribute("0", UIWidgets.ComboBox, "What happens.", enums: ParamEnumArray.FromEnum(GEORGE_IM_EEventOrder))]
	protected GEORGE_IM_EEventOrder m_eOrder;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		GEORGE_IM_SetupComponent setup = GEORGE_IM_SetupComponent.GetActive();
		return setup && setup.ExecuteEvent(m_eOrder);
	}
}

//! Action: Russian vehicles with squads attack one objective.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Lovely Stroll: attack an objective")]
class GEORGE_IM_AttackScript : GC_MissionScript
{
	[Attribute("1", UIWidgets.EditBox, "Objective, counted from 1.", params: "1 3")]
	protected int m_iObjective;

	[Attribute("", UIWidgets.ResourceAssignArray, "Vehicles. Each brings a squad if it has room.", "et")]
	protected ref array<ResourceName> m_aVehicles;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		GEORGE_IM_SetupComponent setup = GEORGE_IM_SetupComponent.GetActive();
		return setup && m_aVehicles && setup.AttackObjective(m_iObjective, m_aVehicles);
	}
}

//! Action: tells the Russians that an objective was taken. A counterattack follows.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Lovely Stroll: objective taken")]
class GEORGE_IM_ObjectiveTakenScript : GC_MissionScript
{
	[Attribute("1", UIWidgets.EditBox, "Objective, counted from 1.", params: "1 3")]
	protected int m_iObjective;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		GEORGE_IM_SetupComponent setup = GEORGE_IM_SetupComponent.GetActive();
		if (!setup || !setup.GetDirector())
			return false;

		setup.MarkTaken(m_iObjective - 1);
		return setup.GetDirector().ObjectiveTaken(m_iObjective - 1);
	}
}

//! True once a counterattack has set out.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Lovely Stroll: counterattack sent")]
class GEORGE_IM_CounterattackSentScript : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "Name of the counterattack.")]
	protected string m_sName;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		GEORGE_IM_SetupComponent setup = GEORGE_IM_SetupComponent.GetActive();
		return setup && setup.GetDirector() && setup.GetDirector().HasSent(m_sName);
	}
}

//! True once all objectives were taken and the last attack is beaten or has had its time.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Lovely Stroll: attacks over")]
class GEORGE_IM_AttacksOverScript : GC_MissionScript
{
	[Attribute("240", UIWidgets.EditBox, "Seconds after the last capture before the attack can count as beaten.", params: "0 3600")]
	protected float m_fEarliest;

	[Attribute("480", UIWidgets.EditBox, "Seconds after the last capture when it is over in any case.", params: "0 3600")]
	protected float m_fLatest;

	[Attribute("0.25", UIWidgets.EditBox, "Share of the attackers that may still be alive.", params: "0 1")]
	protected float m_fShare;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		GEORGE_IM_SetupComponent setup = GEORGE_IM_SetupComponent.GetActive();
		return setup && setup.GetDirector() && setup.GetDirector().AreAttacksOver(m_fEarliest, m_fLatest, m_fShare);
	}
}

//! Action: shows the platoon one short line under the capture icons.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Lovely Stroll: short note")]
class GEORGE_IM_NoteScript : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "Text of the note, one short sentence.")]
	protected string m_sText;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		GEORGE_IM_SetupComponent setup = GEORGE_IM_SetupComponent.GetActive();
		return setup && setup.ShowNote(m_sText);
	}
}
