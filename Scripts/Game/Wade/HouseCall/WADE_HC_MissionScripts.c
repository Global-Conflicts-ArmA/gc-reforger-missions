//! House Call: true once the extraction has lifted off with the doctor and everyone who is left of the platoon. If
//! someone stayed behind, it is true when the doctor is back at the FOB.
[BaseContainerProps(), BaseContainerCustomStringTitleField("House Call doctor is out")]
class WADE_HC_DoctorOutScript : GC_MissionScript
{
	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		WADE_HC_AirliftComponent airlift = WADE_HC_AirliftComponent.GetInstance();
		return airlift && (airlift.IsEveryoneOut() || airlift.IsGuestHome());
	}
}

//! House Call: true once the doctor is dead, which only a game master can bring about.
[BaseContainerProps(), BaseContainerCustomStringTitleField("House Call doctor is dead")]
class WADE_HC_DoctorLostScript : GC_MissionScript
{
	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		WADE_HC_AirliftComponent airlift = WADE_HC_AirliftComponent.GetInstance();
		return airlift && airlift.IsGuestLost();
	}
}
