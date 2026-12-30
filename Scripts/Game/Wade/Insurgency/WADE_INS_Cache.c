//! Insurgency: one of the weapons caches hidden in the houses. They keep the insurgents in the fight.
class WADE_INS_Cache : WADE_INS_Secret
{
	protected static const float FUSE = 30;

	protected static const ref array<ResourceName> STACKS = {
		"{863FB4BA8B6E5BDE}worlds/Wade/Insurgency/Prefabs/INS_Cache.et"
	};

	protected IEntity m_Crates;
	protected bool m_bDestroyed;
	protected float m_fFuse;

	//------------------------------------------------------------------------------------------------
	bool Place(float heading)
	{
		m_Crates = WADE_INS_Tools.SpawnAt(STACKS[0], m_vPlace, heading);
		return m_Crates != null;
	}

	//------------------------------------------------------------------------------------------------
	bool IsAbout(IEntity crates)
	{
		return crates && crates == m_Crates;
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
	protected string GetEndLabel()
	{
		return "Cache destroyed";
	}

	//------------------------------------------------------------------------------------------------
	protected void ReportEnd()
	{
		m_Director.OnCacheDestroyed(this);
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
		m_Director.GetMap().Mark(m_sName + "_Destroyed", "destroy", WADE_INS_Map.CACHE, m_vPlace, GetEndLabel());
		ReportEnd();
	}
}
