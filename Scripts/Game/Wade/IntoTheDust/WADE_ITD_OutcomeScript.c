//! Into the Dust: true once the director has seen this outcome.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Into the Dust: outcome")]
class WADE_ITD_OutcomeScript : GC_MissionScript
{
	[Attribute("0", UIWidgets.ComboBox, "Outcome to wait for.", enumType: WADE_ITD_EOutcome)]
	WADE_ITD_EOutcome m_eOutcome;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return m_eOutcome != WADE_ITD_EOutcome.NONE;
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		WADE_ITD_DirectorComponent director = WADE_ITD_DirectorComponent.GetInstance();
		return director && director.GetOutcome() == m_eOutcome;
	}
}
