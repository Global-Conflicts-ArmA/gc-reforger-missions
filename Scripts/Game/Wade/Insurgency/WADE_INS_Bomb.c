//! Insurgency: a bomb under a heap of trash beside a road. It goes off when somebody passes too fast, so a careful
//! patrol sees it first and an engineer can cut the wires.
class WADE_INS_Bomb : WADE_INS_Secret
{
	protected static const float REACH = 7;
	protected static const float CAREFUL = 2.8; // Meters per second, about 10 km/h

	protected IEntity m_Trash;
	protected bool m_bOver;
	protected float m_fHeading;
	protected float m_fSecond = -1; // Seconds until the bomb it is wired to goes off

	//------------------------------------------------------------------------------------------------
	bool Place(float heading)
	{
		m_fHeading = heading;
		m_Trash = WADE_INS_Tools.SpawnOnGround("{49174CAFEE681B73}worlds/Wade/Insurgency/Prefabs/INS_Bomb.et", m_vPlace, heading);
		return m_Trash != null;
	}

	//------------------------------------------------------------------------------------------------
	bool IsAbout(IEntity trash)
	{
		return trash && trash == m_Trash;
	}

	//------------------------------------------------------------------------------------------------
	override bool IsOpen()
	{
		return !m_bOver;
	}

	//------------------------------------------------------------------------------------------------
	override float GetWeight()
	{
		if (IsKnown())
			return 0.05;

		return 0.25;
	}

	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Roadside bomb";
	}

	//------------------------------------------------------------------------------------------------
	override protected int GetColor()
	{
		return WADE_INS_Map.BOMB;
	}

	//------------------------------------------------------------------------------------------------
	override protected string GetIcon()
	{
		return "mine-single";
	}

	//------------------------------------------------------------------------------------------------
	//! Call several times a second, a fast car is past in no time.
	void Watch(float seconds)
	{
		WaitForSecond(seconds);
		if (m_bOver)
			return;

		if (!m_Trash)
		{
			Finish();
			return;
		}

		foreach (WADE_INS_Player player : m_Director.GetPlayers().GetAll())
		{
			float distance = vector.Distance(player.m_vPosition, m_vPlace);
			// Somebody on foot has to run right past it.
			if (player.m_fSpeed < CAREFUL || distance > REACH || (!player.m_bRiding && distance > REACH * 0.6))
				continue;

			Explode();
			return;
		}

		if (WADE_INS_Tools.IsWrecked(m_Trash))
			Explode();
	}

	//------------------------------------------------------------------------------------------------
	protected void WaitForSecond(float seconds)
	{
		if (m_fSecond <= 0)
			return;

		m_fSecond -= seconds;
		if (m_fSecond > 0)
			return;

		vector place = WADE_INS_Tools.Offset(m_vPlace, m_fHeading + 180 * Math.RandomInt(0, 2), Math.RandomFloat(11, 16));
		WADE_INS_Tools.SpawnAt(WADE_INS_Prefabs.BLAST_BOMB, place + "0 0.4 0", 0);
	}

	//------------------------------------------------------------------------------------------------
	protected void Explode()
	{
		WADE_INS_Tools.SpawnAt(WADE_INS_Prefabs.BLAST_BOMB, m_vPlace + "0 0.4 0", 0);
		// Half of them are wired to a second one farther along the road, for whoever drives on or comes to help.
		if (WADE_INS_Tools.Chance(0.5))
			m_fSecond = Math.RandomFloat(0.9, 2.5);

		Finish();
		m_Director.AddScore(-1);
		if (WADE_INS_Tools.Chance(0.5))
			m_Director.Attack(m_vPlace, Math.RandomIntInclusive(3, 6));
	}

	//------------------------------------------------------------------------------------------------
	//! The wires are cut.
	void Disarm()
	{
		if (m_bOver)
			return;

		Finish();
		m_Director.AddScore(10);
		if (WADE_INS_Tools.Chance(0.5))
			m_Director.GetIntel().Give("The parts of a disarmed bomb point to a supplier", 200, 600);
	}

	//------------------------------------------------------------------------------------------------
	protected void Finish()
	{
		m_bOver = true;
		Forget();
		WADE_INS_Tools.Remove(m_Trash);
		m_Trash = null;
	}
}
