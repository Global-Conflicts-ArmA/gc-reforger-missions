//! Into the Dust: sets the clock to the time of day the admin chose.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Into the Dust: time of day")]
class WADE_ITD_TimeOfDayScript : GC_MissionScript
{
	[Attribute("11", UIWidgets.EditBox, "Hour for the day.", "0 23")]
	protected int m_iDayHour;

	[Attribute("17", UIWidgets.EditBox, "Hour for the evening.", "0 23")]
	protected int m_iEveningHour;

	[Attribute("45", UIWidgets.EditBox, "Minutes for both.", "0 59")]
	protected int m_iMinutes;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return m_iDayHour >= 0 && m_iDayHour < 24 && m_iEveningHour >= 0 && m_iEveningHour < 24 && m_iMinutes >= 0 && m_iMinutes < 60;
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		ChimeraWorld world = ChimeraWorld.CastFrom(GetGame().GetWorld());
		if (!world || !world.GetTimeAndWeatherManager())
			return false;

		int hour = m_iDayHour;
		GC_LobbyParameterValue value = manager.GC_ReadAdminParameter("daytime");
		if (value && value.GetNormalizedValue() == "evening")
			hour = m_iEveningHour;

		return world.GetTimeAndWeatherManager().SetHoursMinutesSeconds(hour, m_iMinutes, 0);
	}
}
