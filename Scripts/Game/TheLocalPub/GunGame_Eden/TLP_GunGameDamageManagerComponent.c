class TLP_GunGameDamageManagerComponentClass : SCR_CharacterDamageManagerComponentClass
{
}

//! Gun Game uses a single pool. Only lethal hits enter the normal character death machinery.
class TLP_GunGameDamageManagerComponent : SCR_CharacterDamageManagerComponent
{
	[RplProp()]
	protected float m_fRemaining = 100;
	TLP_GunGameHit m_Hit;
	bool m_bVulnerable;
	TLP_GunGameVisit m_Visit;
	map<int, ref TLP_GunGameVisit> m_Visits;

	void CloseGuide()
	{
		Rpc(RpcAsk_CloseGuide);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_CloseGuide()
	{
		if (m_Visit)
			m_Visit.Close();
	}

	//------------------------------------------------------------------------------------------------
	float HealthFraction()
	{
		if (IsDestroyed())
			return 0;

		return m_fRemaining * 0.01;
	}

	void ResetPool()
	{
		m_fRemaining = 100;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	override bool HijackDamageHandling(notnull BaseDamageContext damageContext)
	{
		if (!Replication.IsServer() || damageContext.damageType == EDamageType.TRUE)
			return super.HijackDamageHandling(damageContext);

		if (!m_bVulnerable || m_fRemaining <= 0)
			return true;

		if (damageContext.damageType == EDamageType.HEALING || damageContext.damageType == EDamageType.REGENERATION || damageContext.damageType == EDamageType.BLEEDING || damageContext.damageValue <= 0)
			return true;

		if (m_Visit && m_Visit.Reading())
			return true;

		if (damageContext.instigator)
		{
			int shooter = damageContext.instigator.GetInstigatorPlayerID();
			if (shooter > 0 && m_Visits)
			{
				TLP_GunGameVisit attacker = m_Visits.Get(shooter);
				if (attacker && attacker.Reading())
					return true;
			}
		}

		if (m_Hit)
			m_Hit.Record(damageContext);

		float amount = damageContext.damageValue;
		// The PM delivers about 3.5 raw kinetic damage at close range.
		if (damageContext.damageType == EDamageType.KINETIC)
			amount *= 10;
		if (m_Hit && m_Hit.m_bBayonet && damageContext.damageType == EDamageType.MELEE)
			amount = 100;

		m_fRemaining = Math.Max(0, m_fRemaining - amount);
		Replication.BumpMe();
		if (m_fRemaining <= 0)
		{
			Instigator instigator = damageContext.instigator;
			if (!instigator)
				instigator = Instigator.CreateInstigatorGM();

			if (m_Hit)
				m_Hit.m_bLethal = true;

			RemoveHeldWeapon(GetOwner());
			Kill(instigator);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	// Remove the equipped weapon before the native death animation detaches it.
	static void RemoveHeldWeapon(IEntity actor)
	{
		BaseWeaponManagerComponent manager = BaseWeaponManagerComponent.Cast(actor.FindComponent(BaseWeaponManagerComponent));
		InventoryStorageManagerComponent inventory = InventoryStorageManagerComponent.Cast(actor.FindComponent(InventoryStorageManagerComponent));
		if (manager && manager.GetCurrentWeapon() && inventory)
			inventory.TryDeleteItem(manager.GetCurrentWeapon().GetOwner());
	}

	//! Only the owning client can reliably equip a returned weapon.
	void WeaponRestored()
	{
		if (Replication.IsServer())
			Rpc(RpcDo_WeaponRestored);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_WeaponRestored()
	{
		if (!GetGame().GetGameMode() || !GetGame().GetPlayerController() || GetGame().GetPlayerController().GetControlledEntity() != GetOwner())
			return;

		TLP_GunGameDisplayComponent display = TLP_GunGameDisplayComponent.Cast(GetGame().GetGameMode().FindComponent(TLP_GunGameDisplayComponent));
		if (display)
			display.RetryEquip();
	}

	//------------------------------------------------------------------------------------------------
	//! The owning client simulates character movement. A server-only teleport can snap back.
	void MoveToArena(vector position)
	{
		if (!Replication.IsServer())
			return;

		BaseGameEntity body = BaseGameEntity.Cast(GetOwner());
		if (!body || !body.GetRplComponent())
			return;

		vector previous = body.GetOrigin();
		Rpc(RpcDo_MoveToArena, position);
		body.GetRplComponent().ForceNodeMovement(previous);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_MoveToArena(vector position)
	{
		BaseGameEntity body = BaseGameEntity.Cast(GetOwner());
		if (!body)
			return;

		vector pose[4];
		body.GetWorldTransform(pose);
		pose[3] = position;
		body.Teleport(pose);
		Physics physics = body.GetPhysics();
		if (physics)
		{
			physics.SetVelocity(vector.Zero);
			physics.SetAngularVelocity(vector.Zero);
		}
	}
}
