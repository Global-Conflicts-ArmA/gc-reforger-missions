[ComponentEditorProps(category: "GC Missions/Wade", description: "House Call: sends the landing zone a player picked for the pickup to the server.")]
class WADE_HC_PickupRequestComponentClass : ScriptComponentClass
{
}

//! Part of the player controller of this mission only.
class WADE_HC_PickupRequestComponent : ScriptComponent
{
	//------------------------------------------------------------------------------------------------
	static WADE_HC_PickupRequestComponent GetLocal()
	{
		PlayerController controller = GetGame().GetPlayerController();
		if (!controller)
			return null;

		return WADE_HC_PickupRequestComponent.Cast(controller.FindComponent(WADE_HC_PickupRequestComponent));
	}

	//------------------------------------------------------------------------------------------------
	void Request(int landingZone)
	{
		if (Replication.IsServer())
			RpcAsk_Pickup(landingZone);
		else
			Rpc(RpcAsk_Pickup, landingZone);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_Pickup(int landingZone)
	{
		PlayerController controller = PlayerController.Cast(GetOwner());
		WADE_HC_AirliftComponent airlift = WADE_HC_AirliftComponent.GetInstance();
		if (Replication.IsServer() && controller && airlift)
			airlift.RequestPickup(controller.GetControlledEntity(), landingZone);
	}
}
