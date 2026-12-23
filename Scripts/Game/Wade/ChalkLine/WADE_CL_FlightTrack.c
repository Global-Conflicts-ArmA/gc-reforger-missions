//! One prepared helicopter flight: where the aircraft is and how it leans, at fixed time steps.
[BaseContainerProps(configRoot: true)]
class WADE_CL_FlightTrack
{
	[Attribute("", UIWidgets.EditBox, "What this flight does, for whoever reads the file.")]
	string m_sSource;

	[Attribute("5", UIWidgets.EditBox, "Poses per second.", params: "1 60")]
	protected float m_fRate;

	[Attribute("", UIWidgets.EditBox, "World position of the aircraft's origin at each time step: x y z.")]
	protected ref array<string> m_aPlaces;

	[Attribute("", UIWidgets.EditBox, "Heading, nose-up angle and right bank in degrees at each time step. Headings run on past 360 instead of jumping back.")]
	protected ref array<string> m_aAngles;

	protected ref array<vector> m_aPositions = {};
	protected ref array<vector> m_aAttitudes = {};

	//------------------------------------------------------------------------------------------------
	static WADE_CL_FlightTrack Load(ResourceName resourceName)
	{
		if (resourceName.IsEmpty())
			return null;

		Resource resource = BaseContainerTools.LoadContainer(resourceName);
		if (!resource || !resource.IsValid())
			return null;

		WADE_CL_FlightTrack track = WADE_CL_FlightTrack.Cast(BaseContainerTools.CreateInstanceFromContainer(resource.GetResource().ToBaseContainer()));
		if (!track || !track.ReadRows())
			return null;

		return track;
	}

	//------------------------------------------------------------------------------------------------
	//! Turns the authored rows into numbers once. False when the flight cannot be used.
	protected bool ReadRows()
	{
		if (m_fRate <= 0 || !m_aPlaces || !m_aAngles || m_aPlaces.Count() < 4 || m_aPlaces.Count() != m_aAngles.Count())
			return false;

		foreach (int i, string place : m_aPlaces)
		{
			m_aPositions.Insert(place.ToVector());
			m_aAttitudes.Insert(m_aAngles[i].ToVector());
		}

		m_aPlaces = null;
		m_aAngles = null;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	float GetDuration()
	{
		return (m_aPositions.Count() - 1) / m_fRate;
	}

	//------------------------------------------------------------------------------------------------
	vector GetStart()
	{
		return m_aPositions[0];
	}

	//------------------------------------------------------------------------------------------------
	vector GetEnd()
	{
		return m_aPositions[m_aPositions.Count() - 1];
	}

	//------------------------------------------------------------------------------------------------
	//! Place at a time, straight between the stored steps. Good enough to compare two flights.
	vector GetPlace(float seconds)
	{
		int last = m_aPositions.Count() - 1;
		float step = Math.Clamp(seconds * m_fRate, 0, last);
		int index = Math.Min(Math.Floor(step), last - 1);
		return vector.Lerp(m_aPositions[index], m_aPositions[index + 1], step - index);
	}

	//------------------------------------------------------------------------------------------------
	//! Smooth pose between the stored steps. Times outside the flight return its first or last pose.
	void Sample(float seconds, out vector position, out vector attitude)
	{
		int last = m_aPositions.Count() - 1;
		float step = Math.Clamp(seconds * m_fRate, 0, last);
		int index = Math.Min(Math.Floor(step), last - 1);
		float part = step - index;
		position = Interpolate(m_aPositions, index, part);
		attitude = Interpolate(m_aAttitudes, index, part);
	}

	//------------------------------------------------------------------------------------------------
	//! Catmull-Rom curve, so speed and rotation stay continuous from one step to the next.
	protected vector Interpolate(array<vector> values, int index, float part)
	{
		vector before = values[Math.Max(index - 1, 0)];
		vector from = values[index];
		vector to = values[index + 1];
		vector after = values[Math.Min(index + 2, values.Count() - 1)];
		vector linear = to - before;
		vector square = before * 2 - from * 5 + to * 4 - after;
		vector cube = from * 3 - to * 3 + after - before;
		return from + (linear * part + square * (part * part) + cube * (part * part * part)) * 0.5;
	}
}
