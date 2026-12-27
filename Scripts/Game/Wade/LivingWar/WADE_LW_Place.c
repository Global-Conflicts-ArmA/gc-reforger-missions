enum WADE_LW_ESide
{
	NONE = -1,
	ARMY = 0,
	INSURGENT = 1
}

enum WADE_LW_EPlace
{
	BASE,
	TOWN,
	PASS,
	OILFIELD,
	JUNCTION,
	CACHE
}

//! Living war: one point on the war map. Towns, passes and the oilfield can change hands. Junctions only join roads.
//! Caches are the insurgents' strongholds, hidden in a different spot in every campaign.
class WADE_LW_Place
{
	int m_iId;
	string m_sName;
	int m_iKind;
	float m_fX;
	float m_fZ;
	int m_iValue;
	int m_iHolder = WADE_LW_ESide.NONE;
	float m_fStock;
	//! Seconds that a side has stood here unopposed while someone else holds the place.
	float m_fCapture;
	int m_iCapturer = WADE_LW_ESide.NONE;
	//! For a cache: the place it belongs to, and whether it is still standing.
	int m_iParent = -1;
	bool m_bStanding = true;
	//! What each side last saw of its enemy here: men, and the war second of that report.
	ref array<int> m_aSeenMen = {0, 0};
	ref array<int> m_aSeenAt = {-1, -1};

	//------------------------------------------------------------------------------------------------
	bool CanBeHeld()
	{
		return m_iKind == WADE_LW_EPlace.TOWN || m_iKind == WADE_LW_EPlace.PASS || m_iKind == WADE_LW_EPlace.OILFIELD;
	}

	//------------------------------------------------------------------------------------------------
	//! Where a side can rest, draw stock and fall back to.
	bool IsHomeOf(int side)
	{
		return m_iHolder == side && m_bStanding && m_iKind != WADE_LW_EPlace.JUNCTION;
	}
}
