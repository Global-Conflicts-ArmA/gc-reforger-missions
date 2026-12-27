//! On Station: time of day and weather of a playthrough.
class WADE_OS_Sky
{
	//------------------------------------------------------------------------------------------------
	//! \param[in] time admin setting, or nothing for a random time in daylight
	//! \param[in] weather admin setting, or nothing for random weather
	static void Apply(GC_LobbyParameterValue time, GC_LobbyParameterValue weather)
	{
		ChimeraWorld world = ChimeraWorld.CastFrom(GetGame().GetWorld());
		if (!world || !world.GetTimeAndWeatherManager())
			return;

		string timeKey = "random";
		if (time)
			timeKey = time.GetSelectionKey();

		if (timeKey == "random")
			timeKey = WADE_OS_Tools.Any({"morning", "noon", "afternoon", "evening"});

		float hour = 9;
		if (timeKey == "morning")
			hour = Math.RandomFloat(7, 9);
		else if (timeKey == "noon")
			hour = Math.RandomFloat(11, 13);
		else if (timeKey == "afternoon")
			hour = Math.RandomFloat(14, 16);
		else if (timeKey == "evening")
			hour = Math.RandomFloat(17, 18);
		else if (timeKey == "night")
			hour = Math.RandomFloat(22, 23.5);

		int hours = Math.Floor(hour);
		int minutes = Math.Floor((hour - hours) * 60);
		TimeAndWeatherManagerEntity manager = world.GetTimeAndWeatherManager();
		manager.SetHoursMinutesSeconds(hours, minutes, 0);

		string weatherKey = "random";
		if (weather)
			weatherKey = weather.GetSelectionKey();

		if (weatherKey == "random")
			weatherKey = WADE_OS_Tools.Any({"Clear", "Clear", "Cloudy", "Cloudy", "Overcast"});

		manager.ForceWeatherTo(true, weatherKey, 0.01);
		PrintFormat("WADE_OS | Sky: %1:%2, %3", hours.ToString(2), minutes.ToString(2), weatherKey);
	}
}
