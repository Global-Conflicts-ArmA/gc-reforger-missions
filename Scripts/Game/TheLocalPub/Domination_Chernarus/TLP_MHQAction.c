//! Native replicated interactions. A stale deploy request cannot pack up someone else's deployment.
class TLP_MHQAction : ScriptedUserAction
{
	[Attribute("0", UIWidgets.EditBox, "Destination at the pole, or zero for truck controls")]
	protected int m_iDestination;

	[Attribute("0", UIWidgets.CheckBox, "Pack up the truck")]
	protected bool m_bPack;

	protected TLP_MHQComponent m_Truck;
	protected TLP_MHQBaseComponent m_Pole;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_Truck = TLP_MHQComponent.Cast(pOwnerEntity.FindComponent(TLP_MHQComponent));
		m_Pole = TLP_MHQBaseComponent.Cast(pOwnerEntity.FindComponent(TLP_MHQBaseComponent));
	}

	//------------------------------------------------------------------------------------------------
	static bool CanUse(IEntity user)
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		SCR_ChimeraCharacter body = SCR_ChimeraCharacter.Cast(user);
		if (!manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME || !body || body.GetFactionKey() != "COAL")
			return false;
		if (body.GetRootParent() != body || body.IsInVehicle() || body.GetCharacterController().GetLifeState() != ECharacterLifeState.ALIVE)
			return false;
		if (!Replication.IsServer())
			return true;
		PlayerManager players = GetGame().GetPlayerManager();
		return GC_LobbyPlayerController.ResolvePlayingCharacter(players, players.GetPlayerIdFromControlledEntity(user)) == body;
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		if (m_Pole)
			outName = "Teleport to MHQ " + m_iDestination.ToString();
		else if (m_Truck)
		{
			outName = "Deploy MHQ ";
			if (m_bPack)
				outName = "Pack up MHQ ";
			outName += m_Truck.m_iNumber.ToString();
		}
		else
			return false;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		if (!CanUse(user))
			return false;
		if (m_Pole)
			return m_Pole.Available(m_iDestination);
		return m_Truck && m_Truck.IsDeployed() == m_bPack;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		return CanBeShownScript(user) && (m_Pole || m_bPack || m_Truck.IsParked());
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!Replication.IsServer() || pOwnerEntity != GetOwner() || !CanBePerformedScript(pUserEntity))
			return;
		if (m_Pole)
			m_Pole.Travel(pUserEntity, m_iDestination);
		else if (m_Truck && vector.DistanceSq(pOwnerEntity.GetOrigin(), pUserEntity.GetOrigin()) <= 49)
			m_Truck.SetDeployed(!m_bPack);
	}

	//------------------------------------------------------------------------------------------------
	override bool HasLocalEffectOnlyScript()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool CheckOnServerFirstScript()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
	}
}
