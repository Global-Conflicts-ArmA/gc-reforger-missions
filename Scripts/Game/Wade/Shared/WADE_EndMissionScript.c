//! End Mission action with a chosen countdown. The stock GC_EndMissionAction always counts down 120 seconds.
//! Uses the same lobby countdown, so admins can still adjust, cancel or force it.
[BaseContainerProps(), BaseContainerCustomStringTitleField("End mission (custom countdown)")]
class WADE_EndMissionScript : GC_MissionScript
{
	[Attribute("15", UIWidgets.EditBox, "Seconds between the ending and the debrief.", params: "1 3600")]
	protected int m_iSeconds;

	[Attribute("0", UIWidgets.ComboBox, "Recorded result, the same choices as End Mission Action.", enums: {ParamEnum("Mission complete", "0"), ParamEnum("Faction victory", "1"), ParamEnum("Faction defeat", "2"), ParamEnum("Faction draw", "3"), ParamEnum("Mission failed", "4")})]
	protected int m_iResult;

	[Attribute("", UIWidgets.Auto, "Winning faction for Faction victory, or the affected factions for Faction defeat or draw.")]
	protected ref array<string> m_aFactions;

	[Attribute("", UIWidgets.EditBox, "Optional countdown heading. Blank shows the standard result.")]
	protected string m_sCountdownTitle;

	[Attribute("", UIWidgets.EditBox, "Optional ending description, shown in the debrief.")]
	protected string m_sMessage;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return m_iSeconds >= 1 && m_iSeconds <= 3600 && m_iResult >= 0 && m_iResult <= 4;
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		GC_LobbyGameMode mode = GC_LobbyGameMode.GetGameMode();
		if (!mode || !mode.GetBoundaryAdmin())
			return false;

		// GC_MissionResult.Build returns null for an unknown faction key.
		ref SCR_GameModeEndData data = GC_MissionResult.Build(m_iResult, m_aFactions);
		if (!data)
		{
			Print("WADE | End mission rejected: check the result and faction keys", LogLevel.ERROR);
			return false;
		}

		return mode.GetBoundaryAdmin().StartMissionEnding(data, m_sMessage, false, m_iSeconds, m_sCountdownTitle);
	}
}
