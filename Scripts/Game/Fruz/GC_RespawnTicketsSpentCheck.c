//! Lets a defeat wait until a faction has no reinforcements left to send.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Respawn Tickets Spent")]
class GC_RespawnTicketsSpentCheck : GC_MissionScript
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
