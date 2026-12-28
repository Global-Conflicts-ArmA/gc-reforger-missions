class WADE_HC_DoctorDamageComponentClass : SCR_CharacterDamageManagerComponentClass
{
}

//! Takes the place of the doctor's own damage manager. He can be shot, bleed and pass out, but only a game master can
//! kill him. No other character uses it.
class WADE_HC_DoctorDamageComponent : SCR_CharacterDamageManagerComponent
{
	protected static const float SAVED_HEALTH = 0.01;

	protected bool m_bKnockOutQueued;

	//------------------------------------------------------------------------------------------------
	protected bool IsSavedFrom(Instigator instigator)
	{
		return !instigator || instigator.GetInstigatorType() != InstigatorType.INSTIGATOR_GM;
	}

	//------------------------------------------------------------------------------------------------
	//! Waits a frame, because this is reached from inside hit zone callbacks.
	protected void QueueKnockOut()
	{
		if (m_bKnockOutQueued)
			return;

		m_bKnockOutQueued = true;
		GetGame().GetCallqueue().Call(KnockOut);
	}

	//------------------------------------------------------------------------------------------------
	protected void KnockOut()
	{
		m_bKnockOutQueued = false;
		ChimeraCharacter character = ChimeraCharacter.Cast(GetOwner());
		if (!character || IsDestroyed())
			return;

		CharacterControllerComponent controller = character.GetCharacterController();
		if (!controller || controller.IsDead())
			return;

		// A hit zone only reports being destroyed once, so give it a sliver of health for the next hit to take.
		array<HitZone> hitZones = {};
		GetAllHitZones(hitZones);
		foreach (HitZone hitZone : hitZones)
		{
			if (hitZone.GetDamageState() != EDamageState.DESTROYED)
				continue;

			if (SCR_CharacterHitZone.Cast(hitZone) || SCR_CharacterHealthHitZone.Cast(hitZone))
				hitZone.SetHealthScaled(SAVED_HEALTH);
		}

		HitZone resilience = GetResilienceHitZone();
		if (resilience)
			resilience.SetHealthScaled(0);

		controller.SetUnconscious(true);
	}

	//------------------------------------------------------------------------------------------------
	override void Kill(notnull Instigator instigator)
	{
		if (IsSavedFrom(instigator))
		{
			QueueKnockOut();
			return;
		}

		super.Kill(instigator);
	}

	//------------------------------------------------------------------------------------------------
	//! Death is the main hit zone being destroyed. Falls also arrive there, and the base class spreads them to the legs.
	override bool HijackDamageHandling(notnull BaseDamageContext damageContext)
	{
		if (damageContext.struckHitZone && damageContext.struckHitZone == GetDefaultHitZone()
			&& damageContext.damageType != EDamageType.COLLISION && damageContext.damageValue > 0
			&& IsSavedFrom(damageContext.instigator))
		{
			QueueKnockOut();
			return true;
		}

		return super.HijackDamageHandling(damageContext);
	}
}
