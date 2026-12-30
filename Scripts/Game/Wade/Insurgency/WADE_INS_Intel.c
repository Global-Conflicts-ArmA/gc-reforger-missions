//! Insurgency: turns what people say and what the platoon finds into marks on the map, and keeps the list of it.
class WADE_INS_Intel
{
	protected static const int LINES = 12;

	protected WADE_INS_DirectorComponent m_Director;
	protected ref array<WADE_INS_Secret> m_aSecrets = {};
	protected ref array<string> m_aLines = {};

	//------------------------------------------------------------------------------------------------
	void WADE_INS_Intel(WADE_INS_DirectorComponent director)
	{
		m_Director = director;
	}

	//------------------------------------------------------------------------------------------------
	void Add(WADE_INS_Secret secret)
	{
		m_aSecrets.Insert(secret);
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] source start of the sentence, such as "A villager says"
	//! \param[in] least best circle this source can give, in meters
	//! \return false if there is nothing left to learn
	bool Give(string source, float least, float most)
	{
		WADE_INS_Secret secret = Pick();
		if (!secret)
			return false;

		float radius = secret.Reveal(least, most);
		int rounded = Math.Max(Math.Round(radius / 25) * 25, 25);
		string text = string.Format("%1: %2, somewhere within %3 meters of the mark.", source, secret.GetLabel(), rounded);
		Log(text);
		WADE_INS_Tools.Tell("New intel", text + " Check your map.");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The closest thing still to be found around a place.
	WADE_INS_Secret FindNear(vector place, float radius)
	{
		WADE_INS_Secret found;
		foreach (WADE_INS_Secret secret : m_aSecrets)
		{
			float distance = vector.DistanceXZ(secret.GetPlace(), place);
			if (!secret.IsOpen() || secret.IsPrecise() || distance >= radius)
				continue;

			radius = distance;
			found = secret;
		}

		return found;
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_INS_Secret Pick()
	{
		float total;
		foreach (WADE_INS_Secret counted : m_aSecrets)
		{
			if (counted.IsOpen() && !counted.IsPrecise())
				total += counted.GetWeight();
		}

		float roll = Math.RandomFloat01() * total;
		foreach (WADE_INS_Secret secret : m_aSecrets)
		{
			if (!secret.IsOpen() || secret.IsPrecise())
				continue;

			roll -= secret.GetWeight();
			if (roll <= 0)
				return secret;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Adds a line to the page in the briefing.
	void Log(string text)
	{
		ChimeraWorld world = GetGame().GetWorld();
		TimeAndWeatherManagerEntity time = world.GetTimeAndWeatherManager();
		if (time)
		{
			int hours, minutes, seconds;
			time.GetHoursMinutesSeconds(hours, minutes, seconds);
			text = hours.ToString(2) + minutes.ToString(2) + " - " + text;
		}

		m_aLines.InsertAt(text, 0);
		if (m_aLines.Count() > LINES)
			m_aLines.Resize(LINES);

		m_Director.ShowPage();
	}

	//------------------------------------------------------------------------------------------------
	string GetPage()
	{
		if (m_aLines.IsEmpty())
			return "<p>Nothing yet. Talk to the people in the towns and search the dead.</p>";

		string page;
		foreach (string line : m_aLines)
		{
			page += "<p>" + line + "</p>";
		}

		return page;
	}
}
