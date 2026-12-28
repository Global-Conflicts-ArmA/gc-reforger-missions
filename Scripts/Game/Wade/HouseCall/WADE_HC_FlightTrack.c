//! One burst of the attack helicopter: when it fires on a flight, and where the rounds land.
[BaseContainerProps()]
class WADE_HC_FireWindow
{
	[Attribute("0", UIWidgets.EditBox, "Seconds into the flight at which the burst starts.")]
	float m_fFrom;

	[Attribute("0", UIWidgets.EditBox, "Seconds into the flight at which the burst ends.")]
	float m_fTo;

	[Attribute("0", UIWidgets.CheckBox, "Rockets instead of the miniguns.")]
	bool m_bRockets;

	[Attribute("0 0 0", UIWidgets.EditBox, "World position where the first rounds land.")]
	vector m_vFirst;

	[Attribute("0 0 0", UIWidgets.EditBox, "World position where the last rounds land.")]
	vector m_vLast;

	//------------------------------------------------------------------------------------------------
	vector GetAim(float seconds)
	{
		if (m_fTo <= m_fFrom)
			return m_vFirst;

		return vector.Lerp(m_vFirst, m_vLast, Math.Clamp((seconds - m_fFrom) / (m_fTo - m_fFrom), 0, 1));
	}
}

//! One prepared helicopter flight: where the aircraft is and how it leans, at fixed time steps.
//! Generated flights and converted pilot recordings use this same format, so either can fly any leg.
[BaseContainerProps(configRoot: true)]
class WADE_HC_FlightTrack
{
	[Attribute("", UIWidgets.EditBox, "Where this flight came from: generated, or the pilot recording it was made of.")]
	string m_sSource;

	[Attribute("10", UIWidgets.EditBox, "Poses per second.", params: "1 60")]
	protected float m_fRate;

	[Attribute("", UIWidgets.EditBox, "World position of the aircraft's origin at each time step: x y z.")]
	protected ref array<string> m_aPlaces;

	[Attribute("", UIWidgets.EditBox, "Heading, nose-up angle and right bank in degrees at each time step. Headings run on past 360 instead of jumping back.")]
	protected ref array<string> m_aAngles;

	[Attribute("", UIWidgets.Object, "Bursts the attack helicopter fires on this flight, in the order they come.")]
	protected ref array<ref WADE_HC_FireWindow> m_aFireWindows;

	protected ref array<vector> m_aPositions = {};
	protected ref array<vector> m_aAttitudes = {};

	//------------------------------------------------------------------------------------------------
	static WADE_HC_FlightTrack Load(ResourceName resourceName)
	{
		if (resourceName.IsEmpty())
			return null;

		Resource resource = BaseContainerTools.LoadContainer(resourceName);
		if (!resource || !resource.IsValid())
			return null;

		WADE_HC_FlightTrack track = WADE_HC_FlightTrack.Cast(BaseContainerTools.CreateInstanceFromContainer(resource.GetResource().ToBaseContainer()));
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
	//! The burst under way, or the next one if it starts within the lead time.
	WADE_HC_FireWindow GetFireWindow(float seconds, float lead)
	{
		if (!m_aFireWindows)
			return null;

		foreach (WADE_HC_FireWindow window : m_aFireWindows)
		{
			if (seconds < window.m_fTo && seconds >= window.m_fFrom - lead)
				return window;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds into the flight at which the first burst starts, zero on a flight without any.
	float GetFirstShot()
	{
		if (!m_aFireWindows || m_aFireWindows.IsEmpty())
			return 0;

		return m_aFireWindows[0].m_fFrom;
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
