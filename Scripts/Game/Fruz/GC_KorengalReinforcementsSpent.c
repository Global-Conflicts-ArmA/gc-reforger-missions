//! Hold the Korengal: true once a faction has no shared respawn tickets left.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Korengal Reinforcements Spent")]
class GC_KorengalReinforcementsSpent : GC_MissionScript
{
	[Attribute("", UIWidgets.Auto, "Faction whose shared respawn tickets must all be used.")]
	FactionKey m_sFaction;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return !m_sFaction.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		return manager && Replication.IsServer() && manager.GC_GetFactionRespawnTickets(m_sFaction) <= 0;
	}
}
