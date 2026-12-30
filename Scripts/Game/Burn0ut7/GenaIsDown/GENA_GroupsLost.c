//! Condition: enough of the named AI groups' soldiers are dead. A group counts once it has been seen alive.
[BaseContainerProps()]
class GENA_GroupsLost : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "World names of the AI groups.")]
	protected ref array<string> m_aGroups;

	[Attribute("0.7", UIWidgets.Slider, "Share of one group that must be dead.", "0.1 1 0.05")]
	protected float m_fShare;

	[Attribute("1", UIWidgets.SpinBox, "How many of the groups must have lost that share.", "1 20 1")]
	protected int m_iCount;

	protected ref map<string, int> m_mStrength = new map<string, int>();

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return m_aGroups && !m_aGroups.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		int lost;
		foreach (string name : m_aGroups)
		{
			if (IsLost(name))
				lost++;
		}

		return lost >= m_iCount;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLost(string name)
	{
		int alive;
		AIGroup group = AIGroup.Cast(GetGame().GetWorld().FindEntityByName(name));
		if (group)
			alive = group.GetAgentsCount();

		// Soldiers appear one after another, so the largest number seen is the full strength.
		int strength = Math.Max(m_mStrength.Get(name), alive);
		m_mStrength.Set(name, strength);
		return strength > 0 && alive <= strength * (1 - m_fShare);
	}
}
