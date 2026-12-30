//! Hold the Korengal: true while this share of the faction's connected players is dead.
//! Counts at the moment of the check, so players who came back with a respawn wave count as alive again.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Korengal Casualties")]
class GC_KorengalCasualties : GC_MissionScript
{
	[Attribute("", UIWidgets.Auto, "Faction whose players are counted.")]
	FactionKey m_sFaction;

	[Attribute("0.8", UIWidgets.EditBox, "Share of the connected players that must be dead, from 0 to 1.")]
	float m_fRatio;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return !m_sFaction.IsEmpty() && m_fRatio > 0 && m_fRatio <= 1;
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!manager || !Replication.IsServer())
			return false;

		// Floats on purpose: a whole number times a fraction would be cut to a whole number.
		float total, dead;
		PlayerManager players = GetGame().GetPlayerManager();
		foreach (GC_Slot slot : manager.GetSlots())
		{
			if (!slot || slot.GetPlayerId() <= 0 || !players.IsPlayerConnected(slot.GetPlayerId()))
				continue;

			SCR_AIGroup group = manager.ResolveSlotGroup(slot);
			if (!group || !group.GetFaction() || group.GetFaction().GetFactionKey() != m_sFaction)
				continue;

			total++;
			SCR_ChimeraCharacter character = GC_LobbyPlayerController.ResolvePlayingCharacter(players, slot.GetPlayerId());
			if (!character || character.GetCharacterController().IsDead())
				dead++;
		}

		return total > 0 && dead / total >= m_fRatio - 0.001;
	}
}
