//! Hold the Korengal: true while at least this many connected players hold a slot of the faction, dead or alive.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Korengal Player Count")]
class GC_KorengalPlayerCount : GC_MissionScript
{
	[Attribute("", UIWidgets.Auto, "Faction whose players are counted.")]
	FactionKey m_sFaction;

	[Attribute("10", UIWidgets.EditBox, "Players needed.")]
	int m_iMinimum;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return !m_sFaction.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!manager || !Replication.IsServer())
			return false;

		int count;
		PlayerManager players = GetGame().GetPlayerManager();
		foreach (GC_Slot slot : manager.GetSlots())
		{
			if (!slot || slot.GetPlayerId() <= 0 || !players.IsPlayerConnected(slot.GetPlayerId()))
				continue;

			SCR_AIGroup group = manager.ResolveSlotGroup(slot);
			if (group && group.GetFaction() && group.GetFaction().GetFactionKey() == m_sFaction)
				count++;
		}

		return count >= m_iMinimum;
	}
}
