//! Insurgency: one of the weapons caches hidden in the houses. The platoon wins by destroying all of them.
class WADE_INS_Cache : WADE_INS_Secret
{
	protected static const float FUSE = 30;

	protected static const ref array<ResourceName> STACKS = {
		"{863FB4BA8B6E5BDE}worlds/Wade/Insurgency/Prefabs/INS_Cache.et"
	};

	protected static ref array<WADE_INS_Cache> s_aAll = {};

	protected IEntity m_Crates;
	protected bool m_bDestroyed;
	protected float m_fFuse;

	//------------------------------------------------------------------------------------------------
	bool Place(float heading)
	{
		m_Crates = WADE_INS_Tools.SpawnAt(STACKS[0], m_vPlace, heading);
		s_aAll.Insert(this);
		return m_Crates != null;
	}

	//------------------------------------------------------------------------------------------------
	void ~WADE_INS_Cache()
	{
		if (s_aAll)
			s_aAll.RemoveItem(this);
	}

	//------------------------------------------------------------------------------------------------
	static WADE_INS_Cache Find(IEntity crates)
	{
		foreach (WADE_INS_Cache cache : s_aAll)
		{
			if (cache && cache.m_Crates == crates)
				return cache;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	override bool IsOpen()
	{
		return !m_bDestroyed;
	}

	//------------------------------------------------------------------------------------------------
	override float GetWeight()
	{
		return 5;
	}

	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Weapons cache";
	}

	//------------------------------------------------------------------------------------------------
	override protected int GetColor()
	{
		return WADE_INS_Map.CACHE;
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody rigged the crates with the explosives in them.
	void Light()
	{
		if (m_fFuse <= 0 && !m_bDestroyed)
			m_fFuse = FUSE;
	}

	//------------------------------------------------------------------------------------------------
	override void Update()
	{
		if (m_bDestroyed)
			return;

		if (m_fFuse > 0)
		{
			m_fFuse -= 1;
			if (m_fFuse > 0 && !WADE_INS_Tools.IsWrecked(m_Crates))
				return;
		}
		else if (!WADE_INS_Tools.IsWrecked(m_Crates))
		{
			return;
		}

		m_bDestroyed = true;
		WADE_INS_Tools.SpawnAt(WADE_INS_Prefabs.BLAST_CACHE, m_vPlace + "0 0.5 0", 0);
		WADE_INS_Tools.Remove(m_Crates);
		m_Crates = null;
		Forget();
		m_Director.GetMap().Mark(m_sName + "_Destroyed", "destroy", WADE_INS_Map.CACHE, m_vPlace, "Cache destroyed");
		m_Director.OnCacheDestroyed(this);
	}
}
