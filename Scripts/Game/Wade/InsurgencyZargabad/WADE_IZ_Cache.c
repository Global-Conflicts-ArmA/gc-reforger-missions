//! Insurgency on Zargabad: an ammo cache. Only a demolition charge destroys it, and every hint puts a question mark on the map that is closer than the last one.
class WADE_IZ_Cache : WADE_INS_Cache
{
	protected static const float REACH = 4; // A charge has to be this close
	protected static const float WIDEST = 500;
	protected static const float STEP = 50;

	protected int m_iHints;
	protected ref array<IEntity> m_aArmed = {};
	protected ref array<IEntity> m_aSeen = {};

	//------------------------------------------------------------------------------------------------
	override bool Place(float heading)
	{
		m_Crates = WADE_INS_Tools.SpawnAt(WADE_IZ_Prefabs.CACHE, m_vPlace, heading);
		if (!m_Crates)
			return false;

		// Bullets, grenades and bombs don't hurt it.
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(m_Crates);
		if (damage)
			damage.EnableDamageHandling(false);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Ammo cache";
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
	//! An armed charge can't be picked up, so one that is gone has gone off.
	override void Update()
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
		WADE_INS_Tools.Remove(m_Crates);
		m_Crates = null;
		Forget();
		m_Director.GetMap().Mark(m_sName + "_Destroyed", "destroy", WADE_INS_Map.CACHE, m_vPlace, "Cache destroyed");
		m_Director.OnCacheDestroyed(this);
	}

	//------------------------------------------------------------------------------------------------
	protected string GetHintName(int hint)
	{
		return m_sName + "_Hint_" + hint;
	}

	//------------------------------------------------------------------------------------------------
	//! The next hint could hardly be any better.
	override bool IsPrecise()
	{
		return m_iHints * STEP >= WIDEST;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts a question mark on the map, somewhere around the cache. It says how far off it can be.
	override float Reveal(float least, float most)
	{
		float radius = Math.Max(WIDEST - m_iHints * STEP, STEP);
		vector place = m_vPlace + Vector(Math.RandomFloat(-radius, radius), 0, Math.RandomFloat(-radius, radius));
		int range = Math.Round(Math.Sqrt(radius * radius * 2));
		range -= range % 50;
		m_Director.GetMap().Mark(GetHintName(m_iHints), "mark-question", WADE_IZ_DirectorComponent.RED, place, range.ToString() + "m");
		m_iHints++;
		m_fKnown = range;
		return range;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Forget()
	{
		for (int i = 0; i < m_iHints; i++)
		{
			m_Director.GetMap().Unmark(GetHintName(i));
		}
	}
}
