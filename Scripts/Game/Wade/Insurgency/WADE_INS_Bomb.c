//! Insurgency: a bomb under a heap of trash beside a road. It goes off when somebody passes too fast, so a careful
//! patrol sees it first and an engineer can cut the wires.
class WADE_INS_Bomb : WADE_INS_Secret
{
	protected static const float REACH = 7;
	protected static const float CAREFUL = 2.8; // Meters per second, about 10 km/h

	protected static ref array<WADE_INS_Bomb> s_aAll = {};

	protected IEntity m_Trash;
	protected bool m_bOver;

	//------------------------------------------------------------------------------------------------
	bool Place(float heading)
	{
		m_Trash = WADE_INS_Tools.SpawnOnGround("{49174CAFEE681B73}worlds/Wade/Insurgency/Prefabs/INS_Bomb.et", m_vPlace, heading);
		s_aAll.Insert(this);
		return m_Trash != null;
	}

	//------------------------------------------------------------------------------------------------
	void ~WADE_INS_Bomb()
	{
		if (s_aAll)
			s_aAll.RemoveItem(this);
	}

	//------------------------------------------------------------------------------------------------
	static WADE_INS_Bomb Find(IEntity trash)
	{
		foreach (WADE_INS_Bomb bomb : s_aAll)
		{
			if (bomb && bomb.m_Trash == trash)
				return bomb;
		}

		return null;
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
	void Watch()
	{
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
	protected void Explode()
	{
		WADE_INS_Tools.SpawnAt(WADE_INS_Prefabs.BLAST_BOMB, m_vPlace + "0 0.4 0", 0);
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
		m_Director.AddScore(20);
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
