//! Carries the JTAC's radio button to the server. The owning controller supplies the caller.
modded class GC_LobbyPlayerController
{
	//------------------------------------------------------------------------------------------------
	void WADE_HC_CallLittleBirds()
	{
		if (GetGame().GetPlayerController() != this || !WADE_HC_AirliftComponent.GetInstance())
			return;

		if (Replication.IsServer())
			WADE_HC_RpcAskLittleBirds();
		else
			Rpc(WADE_HC_RpcAskLittleBirds);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void WADE_HC_RpcAskLittleBirds()
	{
		WADE_HC_AirliftComponent airlift = WADE_HC_AirliftComponent.GetInstance();
		if (Replication.IsServer() && airlift)
			airlift.OnRadioCall(GetControlledEntity());
	}
}
