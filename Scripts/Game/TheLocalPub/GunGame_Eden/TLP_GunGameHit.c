class TLP_GunGameHit
{
	map<EntityID, int> m_mShots;
	IEntity m_Body;
	int m_iRound;
	bool m_bProcessed;
	int m_iKiller;
	int m_iWhen;
	int m_iStage = -1;
	bool m_bBayonet;
	bool m_bLethal;
	bool m_bKinetic;
	bool m_bBlast;
	ResourceName m_sFragment;

	//------------------------------------------------------------------------------------------------
	void Record(notnull BaseDamageContext context)
	{
		m_iWhen = GetGame().GetWorld().GetWorldTime();
		m_iKiller = 0;
		m_iStage = -1;
		m_bBayonet = false;
		m_sFragment = "";
		m_bKinetic = context.damageType == EDamageType.KINETIC;
		EDamageType kind = context.damageType;
		m_bBlast = kind == EDamageType.EXPLOSIVE || kind == EDamageType.FRAGMENTATION || kind == EDamageType.PROCESSED_FRAGMENTATION || kind == EDamageType.INCENDIARY;
		if (!context.instigator)
			return;

		m_iKiller = context.instigator.GetInstigatorPlayerID();
		if (!context.damageSource)
			return;

		if (context.damageType == EDamageType.MELEE)
		{
			EntityPrefabData data = context.damageSource.GetPrefabData();
			if (data)
				m_bBayonet = data.GetPrefabName() == TLP_GunGameArsenal.BAYONET;
		}
		else
		{
			// Secondary damage sources may be attached to the original projectile.
			IEntity source = context.damageSource;
			while (source)
			{
				if (m_mShots.Contains(source.GetID()))
				{
					m_iStage = m_mShots.Get(source.GetID());
					break;
				}

				if (m_bKinetic && source.GetPrefabData() && m_sFragment.IsEmpty())
					m_sFragment = source.GetPrefabData().GetPrefabName();

				source = source.GetParent();
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	int ResolveStage(TLP_GunGamePlayer player, TLP_GunGameArsenal arsenal, int last)
	{
		int stage = m_iStage;
		// A buckshot shell spawns separate pellet entities after the weapon's shot event.
		int elapsed = m_iWhen - player.m_iBuckshotTime;
		if (stage < 0 && m_bKinetic && player.m_iBuckshotStage == player.m_iStage && elapsed >= 0 && elapsed <= 750)
			stage = player.m_iBuckshotStage;

		// Splash and fragments can retain the instigator but lose the projectile entity.
		int flight = m_iWhen - player.m_iLaunchTime;
		if (stage < 0 && player.m_iLaunchStage == player.m_iStage && flight >= 0 && flight <= 5000)
		{
			ResourceName spall = arsenal.m_aStages[player.m_iStage].m_sSpall;
			if (m_bBlast || (!spall.IsEmpty() && m_sFragment == spall))
				stage = player.m_iLaunchStage;
		}

		if (m_bBayonet)
			stage = last;

		return stage;
	}
}

// Per-match projectile history shared by the hit records of all active characters.
class TLP_GunGameShots
{
	protected ref array<EntityID> m_aShotIds = {};
	protected int m_iNextShot;
	ref map<EntityID, int> m_mShots = new map<EntityID, int>();

	//------------------------------------------------------------------------------------------------
	void Reset()
	{
		m_mShots.Clear();
		m_aShotIds.Clear();
		m_iNextShot = 0;
	}

	//------------------------------------------------------------------------------------------------
	void Record(TLP_GunGamePlayer player, TLP_GunGameStage stage, IEntity projectile, int now)
	{
		if (!stage.m_sSpall.IsEmpty())
		{
			player.m_iLaunchStage = player.m_iStage;
			player.m_iLaunchTime = now;
		}

		if (stage.m_sAmmo == TLP_GunGameArsenal.BUCKSHOT)
		{
			player.m_iBuckshotStage = player.m_iStage;
			player.m_iBuckshotTime = now;
		}

		if (m_aShotIds.Count() < 8192)
			m_aShotIds.Insert(projectile.GetID());
		else
		{
			m_mShots.Remove(m_aShotIds[m_iNextShot]);
			m_aShotIds[m_iNextShot] = projectile.GetID();
			m_iNextShot = (m_iNextShot + 1) % 8192;
		}

		m_mShots.Set(projectile.GetID(), player.m_iStage);
	}
}
