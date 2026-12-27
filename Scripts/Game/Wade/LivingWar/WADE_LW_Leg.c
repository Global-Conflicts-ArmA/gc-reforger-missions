//! Living war: a stretch of road, or a walk across country, between two places.
//! Careful in all of the war's code: an array value read before a function call in the same expression can be lost in the
//! call, when that function reads arrays too. Call first and keep the answer in a variable.
class WADE_LW_Leg
{
	int m_iFrom;
	int m_iTo;
	bool m_bOffRoad;
	float m_fLength;
	//! Bends as x, z, x, z and so on, with the distance walked to reach each of them.
	ref array<float> m_aX = {};
	ref array<float> m_aZ = {};
	ref array<float> m_aAt = {};

	//------------------------------------------------------------------------------------------------
	void AddPoint(float x, float z)
	{
		int count = m_aX.Count();
		if (count > 0)
			m_fLength += WADE_LW_War.Distance(m_aX[count - 1], m_aZ[count - 1], x, z);

		m_aX.Insert(x);
		m_aZ.Insert(z);
		m_aAt.Insert(m_fLength);
	}

	//------------------------------------------------------------------------------------------------
	int GetOtherEnd(int place)
	{
		if (place == m_iFrom)
			return m_iTo;

		return m_iFrom;
	}

	//------------------------------------------------------------------------------------------------
	//! Index of the bend at or before a distance along the leg.
	protected int FindSegment(float along)
	{
		int last = m_aAt.Count() - 2;
		for (int i = 0; i < last; i++)
		{
			if (along < m_aAt[i + 1])
				return i;
		}

		return last;
	}

	//------------------------------------------------------------------------------------------------
	protected float GetShare(int segment, float along)
	{
		float span = m_aAt[segment + 1] - m_aAt[segment];
		if (span < 0.01)
			return 0;

		return Math.Clamp((along - m_aAt[segment]) / span, 0, 1);
	}

	//------------------------------------------------------------------------------------------------
	float GetX(float along)
	{
		int segment = FindSegment(along);
		float share = GetShare(segment, along);
		return m_aX[segment] + (m_aX[segment + 1] - m_aX[segment]) * share;
	}

	//------------------------------------------------------------------------------------------------
	float GetZ(float along)
	{
		int segment = FindSegment(along);
		float share = GetShare(segment, along);
		return m_aZ[segment] + (m_aZ[segment + 1] - m_aZ[segment]) * share;
	}

	//------------------------------------------------------------------------------------------------
	//! How far along the leg the spot nearest to a position is, looking only at the stretch around where the group last was.
	float GetNearest(float x, float z, float around, float reach)
	{
		float from = Math.Max(around - reach, 0);
		float to = Math.Min(around + reach, m_fLength);
		float best = around;
		float bestDistance = 999999;
		int last = m_aAt.Count() - 1;
		for (int i = 0; i < last; i++)
		{
			float start = m_aAt[i];
			float end = m_aAt[i + 1];
			if (end < from || start > to || end - start < 0.01)
				continue;

			float startX = m_aX[i];
			float startZ = m_aZ[i];
			float dx = (m_aX[i + 1] - startX) / (end - start);
			float dz = (m_aZ[i + 1] - startZ) / (end - start);
			float along = Math.Clamp((x - startX) * dx + (z - startZ) * dz, 0, end - start);
			along = Math.Clamp(start + along, from, to);
			float distance = WADE_LW_War.Distance(startX + dx * (along - start), startZ + dz * (along - start), x, z);
			if (distance < bestDistance)
			{
				best = along;
				bestDistance = distance;
			}
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds for a group on foot to walk the whole leg.
	float GetTime()
	{
		return m_fLength / GetSpeed();
	}

	//------------------------------------------------------------------------------------------------
	float GetSpeed()
	{
		if (m_bOffRoad)
			return WADE_LW_Settings.SPEED_OFF_ROAD;

		return WADE_LW_Settings.SPEED_ROAD;
	}
}
