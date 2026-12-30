//! A smooth flight through a list of places, flown at constant speed. After the hit the aircraft
//! spins while it goes on toward the last place.
class GENA_FlightPath
{
	protected static const int STEPS = 24;
	//! Seconds over which the turn rate is read, so the bank does not jump at a waypoint.
	protected static const float TURN_WINDOW = 1.5;
	protected static const float MAX_BANK = 28;
	protected static const float CRUISE_PITCH = -4;
	protected static const float STRAFE_PITCH = -13;
	protected static const float BRAKE_PITCH = 7;
	//! Seconds before the end of the strafing run at which the nose goes down.
	protected static const float STRAFE_TIME = 14;
	//! Meters per second lost each second by an aircraft that lands at the end.
	protected static const float BRAKING = 4;
	//! Seconds from the hover over the last place down to the ground.
	protected static const float LANDING_TIME = 9;

	protected ref array<vector> m_aPlaces = {};
	protected ref array<float> m_aLengths = {};
	protected float m_fSpeed;
	protected float m_fHit;
	protected float m_fRunEnd;
	protected bool m_bLands;
	//! Meters from the hover down to the ground.
	protected float m_fDrop;

	//------------------------------------------------------------------------------------------------
	//! \param[in] hit Seconds into the flight at which the aircraft is hit. Zero for one that is spared.
	//! \param[in] runEnd Seconds into the flight at which the strafing run ends.
	//! \param[in] lands Slows down to a hover at the last place and lands below it.
	void GENA_FlightPath(array<vector> places, float speed, float hit, float runEnd, bool lands)
	{
		m_fRunEnd = runEnd;
		m_bLands = lands;
		m_fSpeed = speed;
		m_fHit = hit;
		float length;
		int last = places.Count() - 1;
		for (int i = 0; i < last; i++)
		{
			for (int step = 0; step < STEPS; step++)
			{
				float part = step;
				Add(GetCurvePlace(places, i, part / STEPS), length);
			}
		}

		Add(places[last], length);
		if (lands)
			m_fDrop = GetDrop(places[last]);
	}

	//------------------------------------------------------------------------------------------------
	//! Meters down to the pad, or to the ground where there is none.
	protected float GetDrop(vector from)
	{
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = from - vector.Up * 100;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		return GetGame().GetWorld().TraceMove(trace, null) * 100;
	}

	//------------------------------------------------------------------------------------------------
	protected void Add(vector place, inout float length)
	{
		if (!m_aPlaces.IsEmpty())
			length += vector.Distance(m_aPlaces[m_aPlaces.Count() - 1], place);

		m_aPlaces.Insert(place);
		m_aLengths.Insert(length);
	}

	//------------------------------------------------------------------------------------------------
	protected vector GetCurvePlace(array<vector> places, int index, float part)
	{
		vector before = places[Math.Max(index - 1, 0)];
		vector from = places[index];
		vector to = places[index + 1];
		vector after = places[Math.Min(index + 2, places.Count() - 1)];
		vector linear = to - before;
		vector square = before * 2 - from * 5 + to * 4 - after;
		vector cube = from * 3 - to * 3 + after - before;
		return from + (linear * part + square * (part * part) + cube * (part * part * part)) * 0.5;
	}

	//------------------------------------------------------------------------------------------------
	//! Until the aircraft is at its last place and, if it lands, on the ground.
	float GetDuration()
	{
		if (m_bLands)
			return GetFlightTime() + LANDING_TIME;

		return GetFlightTime();
	}

	//------------------------------------------------------------------------------------------------
	protected float GetFlightTime()
	{
		float duration = m_aLengths[m_aLengths.Count() - 1] / m_fSpeed;
		if (m_bLands)
			duration += m_fSpeed / BRAKING * 0.5;

		return duration;
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds since the aircraft began to slow down for its hover, or zero.
	protected float GetBrakeTime(float seconds)
	{
		if (!m_bLands)
			return 0;

		return Math.Clamp(seconds - GetFlightTime() + m_fSpeed / BRAKING, 0, m_fSpeed / BRAKING);
	}

	//------------------------------------------------------------------------------------------------
	protected float GetSpeed(float seconds)
	{
		return m_fSpeed - GetBrakeTime(seconds) * BRAKING;
	}

	//------------------------------------------------------------------------------------------------
	//! Meters flown after this time.
	protected float GetLength(float seconds)
	{
		seconds = Math.Clamp(seconds, 0, GetFlightTime());
		float braked = GetBrakeTime(seconds);
		return seconds * m_fSpeed - braked * braked * BRAKING * 0.5;
	}

	//------------------------------------------------------------------------------------------------
	vector GetPlace(float seconds)
	{
		vector place = GetCurvePoint(seconds);
		if (!m_bLands)
			return place;

		float down = Math.Clamp((seconds - GetFlightTime()) / LANDING_TIME, 0, 1);
		place[1] = place[1] - m_fDrop * down * down * (3 - 2 * down);
		return place;
	}

	//------------------------------------------------------------------------------------------------
	protected vector GetCurvePoint(float seconds)
	{
		float length = Math.Clamp(GetLength(seconds), 0, m_aLengths[m_aLengths.Count() - 1]);
		int low = 0;
		int high = m_aLengths.Count() - 1;
		while (high - low > 1)
		{
			int middle = (low + high) / 2;
			if (m_aLengths[middle] > length)
				high = middle;
			else
				low = middle;
		}

		float span = m_aLengths[high] - m_aLengths[low];
		if (span <= 0)
			return m_aPlaces[low];

		return vector.Lerp(m_aPlaces[low], m_aPlaces[high], (length - m_aLengths[low]) / span);
	}

	//------------------------------------------------------------------------------------------------
	//! The moment of the flight that passes closest to a place, searched near a first guess.
	float FindClock(vector place, float guess)
	{
		// Close to its hover it moves too slowly to tell the time from its place.
		if (GetSpeed(guess) < 5)
			return guess;

		for (int i = 0; i < 4; i++)
		{
			vector way = GetPlace(guess + 0.1) - GetPlace(guess - 0.1);
			if (way.LengthSq() < 0.01)
				return guess;

			guess += vector.Dot(place - GetPlace(guess), way.Normalized()) / Math.Max(GetSpeed(guess), 1);
		}

		return Math.Clamp(guess, 0, GetDuration());
	}

	//------------------------------------------------------------------------------------------------
	protected float GetHeading(float seconds)
	{
		vector way = GetPlace(seconds + 0.5) - GetPlace(seconds - 0.5);
		return Math.Atan2(way[0], way[2]) * Math.RAD2DEG;
	}

	//------------------------------------------------------------------------------------------------
	void GetTransform(float seconds, out vector transform[4])
	{
		// The ends have no way ahead or behind them to read a heading from.
		float inner = Math.Clamp(seconds, 0.5 + TURN_WINDOW, GetFlightTime() - 0.5 - TURN_WINDOW);
		float heading = GetHeading(inner);
		float turn = Math.MapAngle(GetHeading(inner + TURN_WINDOW) - GetHeading(inner - TURN_WINDOW)) / (2 * TURN_WINDOW);
		float bank = Math.Clamp(Math.Atan2(turn * Math.DEG2RAD * GetSpeed(seconds), 9.81) * Math.RAD2DEG, -MAX_BANK, MAX_BANK);
		float run = Math.Min(Math.Clamp((seconds - m_fRunEnd + STRAFE_TIME) / 2, 0, 1), Math.Clamp((m_fRunEnd - seconds) / 1.5, 0, 1));
		float nose = CRUISE_PITCH + (STRAFE_PITCH - CRUISE_PITCH) * run * run * (3 - 2 * run);
		if (m_bLands)
		{
			// Nose up while it slows down, level in the hover.
			float brake = GetBrakeTime(seconds);
			nose += (BRAKE_PITCH - CRUISE_PITCH) * Math.Clamp(brake / 3, 0, 1);
			nose -= BRAKE_PITCH * Math.Clamp(1 - (GetFlightTime() - seconds) / 3, 0, 1);
		}

		float since = seconds - m_fHit;
		if (m_fHit > 0 && since > 0)
		{
			float grown = Math.Min(since / 3, 1);
			heading += 45 * since * since * 0.5;
			bank += 22 * grown * Math.Sin(since * 2.6);
			nose += -14 * grown + 9 * grown * Math.Sin(since * 1.9);
		}

		BuildTransform(GetPlace(seconds), heading, nose, bank, transform);
	}

	//------------------------------------------------------------------------------------------------
	//! Angles in degrees: heading clockwise from north, nose up, bank to the right.
	static void BuildTransform(vector place, float heading, float nose, float bank, out vector transform[4])
	{
		heading *= Math.DEG2RAD;
		nose *= Math.DEG2RAD;
		bank *= Math.DEG2RAD;
		vector forward = Vector(Math.Cos(nose) * Math.Sin(heading), Math.Sin(nose), Math.Cos(nose) * Math.Cos(heading));
		vector side = Vector(Math.Cos(heading), 0, -Math.Sin(heading));
		vector up = forward * side;
		transform[0] = side * Math.Cos(bank) - up * Math.Sin(bank);
		transform[1] = up * Math.Cos(bank) + side * Math.Sin(bank);
		transform[2] = forward;
		transform[3] = place;
	}
}
