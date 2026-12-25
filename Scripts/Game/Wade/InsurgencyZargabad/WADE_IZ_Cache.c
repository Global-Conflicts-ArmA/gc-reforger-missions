//! Insurgency on Zargabad: the ammo cache. Only a demolition charge destroys it, and every suitcase narrows down where it is.
class WADE_IZ_Cache
{
	protected static const float REACH = 4; // A charge has to be this close
	protected static const float WIDEST = 500;
	protected static const float STEP = 50;

	protected int m_iNumber;
	protected int m_iHints;
	protected vector m_vPlace;
	protected IEntity m_Crate;
	protected bool m_bDestroyed;
	protected ref array<IEntity> m_aArmed = {};
	protected ref array<IEntity> m_aSeen = {};

	//------------------------------------------------------------------------------------------------
	void WADE_IZ_Cache(int number)
	{
		m_iNumber = number;
	}

	//------------------------------------------------------------------------------------------------
	bool Place(vector place, float heading)
	{
		m_vPlace = place;
		m_Crate = WADE_INS_Tools.SpawnAt(WADE_IZ_Prefabs.CACHE, place, heading);
		if (!m_Crate)
			return false;

		// Bullets, grenades and bombs don't hurt it.
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(m_Crate);
		if (damage)
			damage.EnableDamageHandling(false);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	vector GetPlace()
	{
		return m_vPlace;
	}

	//------------------------------------------------------------------------------------------------
	bool IsDestroyed()
	{
		return m_bDestroyed;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Collect(IEntity entity)
	{
		SCR_ExplosiveChargeComponent charge = SCR_ExplosiveChargeComponent.Cast(entity.FindComponent(SCR_ExplosiveChargeComponent));
		if (charge && charge.GetUsedFuzeType() != SCR_EFuzeType.NONE)
			m_aSeen.Insert(entity);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Call every tick. An armed charge can't be picked up, so one that is gone has gone off.
	void Watch()
	{
		if (m_bDestroyed)
			return;

		foreach (IEntity charge : m_aArmed)
		{
			if (!charge || charge.IsDeleted())
			{
				Destroy();
				return;
			}
		}

		m_aSeen.Clear();
		GetGame().GetWorld().QueryEntitiesBySphere(m_vPlace, REACH, Collect, null, EQueryEntitiesFlags.ALL);
		m_aArmed.Copy(m_aSeen);
	}

	//------------------------------------------------------------------------------------------------
	protected void Destroy()
	{
		m_bDestroyed = true;
		m_aArmed.Clear();
		WADE_INS_Tools.Remove(m_Crate);
		m_Crate = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts a question mark on the map, somewhere around the cache. It says how far off it can be.
	void Hint()
	{
		float radius = Math.Max(WIDEST - m_iHints * STEP, STEP);
		vector place = m_vPlace + Vector(Math.RandomFloat(-radius, radius), 0, Math.RandomFloat(-radius, radius));
		int range = Math.Round(Math.Sqrt(radius * radius * 2));
		range -= range % 50;
		string name = string.Format("IZ_Intel_%1_%2", m_iNumber, m_iHints);
		WADE_IZ_DirectorComponent.GetInstance().GetMap().Mark(name, "mark-question", WADE_IZ_DirectorComponent.RED, place, range.ToString() + "m");
		m_iHints++;
	}
}
