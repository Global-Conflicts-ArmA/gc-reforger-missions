//! Condition: the platoon has no more than this many respawns left and, if asked for, this share of it is down.
//! The dead alone say little here, because most of them are back at the airfield within a minute.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Chalk Line respawns and losses")]
class WADE_CL_LossesScript : GC_MissionScript
{
	[Attribute("UK", UIWidgets.EditBox, "Faction of the platoon.")]
	protected FactionKey m_sFaction;

	[Attribute("0", UIWidgets.EditBox, "True once there are no more respawns left than this.", params: "0 100")]
	protected int m_iRespawnsLeft;

	[Attribute("0", UIWidgets.EditBox, "Share of the platoon that also has to be down, from 0 to 1. Zero looks at the respawns only.", params: "0 1 0.01")]
	protected float m_fShareDown;

	[Attribute("0", UIWidgets.EditBox, "Seconds this has to last. Longer than a respawn takes, soldiers who are on their way back do not count.", params: "0 600")]
	protected float m_fSeconds;

	//! The respawns are handed out at the start of the match. Before that there are none, but nothing is lost.
	protected bool m_bStocked;
	protected float m_fSince = -1;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!manager || !IsMet(manager))
		{
			m_fSince = -1;
			return false;
		}

		float now = WADE_CL_Tools.Now();
		if (m_fSince < 0)
			m_fSince = now;

		return now - m_fSince >= m_fSeconds;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsMet(notnull GC_LobbyManager manager)
	{
		if (manager.GC_GetFactionRespawnTickets(m_sFaction) > m_iRespawnsLeft)
		{
			m_bStocked = true;
			return false;
		}

		if (!m_bStocked)
			return false;

		return m_fShareDown <= 0 || GetShareDown(manager) >= m_fShareDown;
	}

	//------------------------------------------------------------------------------------------------
	//! Part of the platoon that is down. Seats that nobody took do not count.
	protected float GetShareDown(notnull GC_LobbyManager manager)
	{
		float down;
		int total;
		foreach (GC_Slot slot : manager.GetSlots())
		{
			SCR_AIGroup group = manager.ResolveSlotGroup(slot);
			if (!group || !group.GetFaction() || group.GetFaction().GetFactionKey() != m_sFaction)
				continue;

			if (slot.IsKIA())
				down += 1;
			else if (slot.GetPlayerId() <= 0)
				continue;

			total++;
		}

		if (total == 0)
			return 0;

		return down / total;
	}
}
