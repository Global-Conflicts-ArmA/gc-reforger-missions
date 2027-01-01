//! Hold the Korengal: ends an attack. The living members of the named groups stop fighting and fall back.
//! With Remove checked, those still alive are taken out of the mission instead. Bodies stay.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Korengal Break Contact")]
class GC_KorengalBreakContact : GC_MissionScript
{
	[Attribute("", UIWidgets.Auto, "Names of the attacking groups. Groups that no longer exist are skipped.")]
	ref array<string> m_aGroups;

	[Attribute("", UIWidgets.Auto, "Names of the waypoints to fall back to. Each group takes the nearest one.")]
	ref array<string> m_aWithdrawTo;

	[Attribute("0", UIWidgets.CheckBox, "Remove the living members of these groups.")]
	bool m_bRemove;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return m_aGroups && !m_aGroups.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer())
			return false;

		BaseWorld world = GetGame().GetWorld();
		foreach (string name : m_aGroups)
		{
			SCR_AIGroup group = SCR_AIGroup.Cast(world.FindEntityByName(name));
			if (!group || group.GetAgentsCount() == 0)
				continue;

			if (m_bRemove)
				RemoveMembers(group);
			else
				Withdraw(world, group);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Withdraw(BaseWorld world, SCR_AIGroup group)
	{
		SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(group.FindComponent(SCR_AIGroupUtilityComponent));
		if (utility)
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);

		array<AIWaypoint> orders = {};
		group.GetWaypoints(orders);
		foreach (AIWaypoint order : orders)
			group.RemoveWaypoint(order);

		AIWaypoint nearest;
		float nearestDistance = float.MAX;
		if (!m_aWithdrawTo)
			return;

		foreach (string name : m_aWithdrawTo)
		{
			AIWaypoint waypoint = AIWaypoint.Cast(world.FindEntityByName(name));
			if (!waypoint)
				continue;

			float distance = vector.DistanceSqXZ(waypoint.GetOrigin(), group.GetCenterOfMass());
			if (distance >= nearestDistance)
				continue;

			nearest = waypoint;
			nearestDistance = distance;
		}

		if (nearest)
			group.AddWaypoint(nearest);
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveMembers(SCR_AIGroup group)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (character && !character.GetCharacterController().IsDead())
				SCR_EntityHelper.DeleteEntityAndChildren(character);
		}
	}
}
