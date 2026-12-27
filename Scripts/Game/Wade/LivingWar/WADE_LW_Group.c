enum WADE_LW_EJob
{
	NONE,
	PATROL,
	AMBUSH,
	RESUPPLY,
	ATTACK,
	DEFEND,
	RETREAT,
	REST
}

//! Living war: one army squad or insurgent cell. It is either at a place, or somewhere along a leg.
class WADE_LW_Group
{
	int m_iId;
	int m_iSide;
	int m_iMen;
	int m_iMaxMen;
	float m_fMorale = 80;
	float m_fAmmo = 100;
	int m_iJob = WADE_LW_EJob.NONE;

	//! The place it stands at, or last left.
	int m_iPlace;
	//! The leg it is on, or -1 at a place, and how far it is from that leg's first end.
	int m_iLeg = -1;
	float m_fAlong;
	bool m_bBackward;
	float m_fX;
	float m_fZ;

	//! Where it is going. With a stop leg, it halts that far along the leg instead of at the place.
	int m_iGoal = -1;
	int m_iStopLeg = -1;
	float m_fStopAlong;
	//! Seconds left of the job once it has arrived.
	float m_fWait;
	//! Seconds it has stood still, which is how long it has had to dig in.
	float m_fStill;
	//! Supplies it carries, and the place they are meant for.
	float m_fCargo;
	int m_iDeliverTo = -1;
	//! Seconds until a wiped out group forms again.
	float m_fReform;
	//! Seconds in which it slips away from fights after breaking off.
	float m_fSlip;

	//! True while real soldiers stand in for the group near players. The war then neither moves it nor lets it fight.
	//! Not part of the war file: after a restart every group is on the map only.
	bool m_bAwake;
	//! True while its real soldiers are in a fight. Nobody gives it new orders then.
	bool m_bBusy;
	//! Worked out again on every step, so not part of the war file.
	int m_iContacts;

	//------------------------------------------------------------------------------------------------
	bool IsAlive()
	{
		return m_iMen > 0;
	}

	//------------------------------------------------------------------------------------------------
	bool IsMoving()
	{
		return m_iGoal >= 0 || m_iStopLeg >= 0;
	}

	//------------------------------------------------------------------------------------------------
	bool IsAt(int place)
	{
		return m_iLeg < 0 && m_iPlace == place;
	}

	//------------------------------------------------------------------------------------------------
	bool IsWeak()
	{
		return m_iMen * 2 < m_iMaxMen || m_fAmmo < 30 || m_fMorale < 45;
	}

	//------------------------------------------------------------------------------------------------
	void Stop()
	{
		m_iGoal = -1;
		m_iStopLeg = -1;
	}
}
