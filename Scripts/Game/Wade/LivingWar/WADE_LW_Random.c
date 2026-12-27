//! Living war: a small random number generator whose state fits in the war file, so a loaded war carries on with the
//! same luck as the one that was saved.
class WADE_LW_Random
{
	protected int m_iState = 1;

	//------------------------------------------------------------------------------------------------
	int GetState()
	{
		return m_iState;
	}

	//------------------------------------------------------------------------------------------------
	void SetState(int state)
	{
		m_iState = state;
		if (m_iState < 0)
			m_iState = -m_iState;

		if (m_iState < 1 || m_iState >= 2147483647)
			m_iState = 1;
	}

	//------------------------------------------------------------------------------------------------
	//! At least 0 and below 1. Split this way, the product never leaves the range of an int.
	float Next()
	{
		int high = m_iState / 127773;
		int low = m_iState - high * 127773;
		m_iState = 16807 * low - 2836 * high;
		if (m_iState <= 0)
			m_iState += 2147483647;

		// a float has 24 bits, so the lowest ones are dropped to keep the result below 1
		int top = m_iState / 256;
		return top / 8388608.0;
	}

	//------------------------------------------------------------------------------------------------
	float Range(float from, float to)
	{
		return from + (to - from) * Next();
	}

	//------------------------------------------------------------------------------------------------
	//! A whole number from 0 to count - 1.
	int Index(int count)
	{
		if (count < 1)
			return 0;

		int index = Next() * count;
		if (index >= count)
			return count - 1;

		return index;
	}

	//------------------------------------------------------------------------------------------------
	bool Chance(float share)
	{
		return Next() < share;
	}

	//------------------------------------------------------------------------------------------------
	//! Rounds an expected number of events up or down at random, so small rates still add up over time.
	int Events(float expected)
	{
		int whole = expected;
		if (Next() < expected - whole)
			whole += 1;

		return whole;
	}
}
