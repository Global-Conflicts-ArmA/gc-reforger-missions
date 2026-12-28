[ComponentEditorProps(category: "Wade", description: "Character damage for someone who can be knocked out but not killed")]
class WADE_LF_UnkillableDamageManagerComponentClass : SCR_CharacterDamageManagerComponentClass
{
}

//! Replaces the damage manager on one character. Shots, falls and blood loss knock that character out instead of killing.
//! A game master and the Respawn button can still kill, and so can the wreck of a destroyed vehicle.
class WADE_LF_UnkillableDamageManagerComponent : SCR_CharacterDamageManagerComponent
{
	protected bool m_bLF_KnockOutQueued;

	protected static const float LF_SAVED_HEALTH = 0.01;

	//------------------------------------------------------------------------------------------------
	protected bool LF_IsSavedFrom(Instigator instigator)
	{
		return !instigator || instigator.GetInstigatorType() != InstigatorType.INSTIGATOR_GM;
	}

	//------------------------------------------------------------------------------------------------
	//! Waits a frame, because this is reached from inside hit zone callbacks.
	protected void LF_QueueKnockOut()
	{
		if (m_bLF_KnockOutQueued)
			return;

		m_bLF_KnockOutQueued = true;
		GetGame().GetCallqueue().Call(LF_KnockOut);
	}

	//------------------------------------------------------------------------------------------------
	protected void LF_KnockOut()
	{
		m_bLF_KnockOutQueued = false;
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
				hitZone.SetHealthScaled(LF_SAVED_HEALTH);
		}

		HitZone resilience = GetResilienceHitZone();
		if (resilience)
			resilience.SetHealthScaled(0);

		controller.SetUnconscious(true);
	}

	//------------------------------------------------------------------------------------------------
	override void Kill(notnull Instigator instigator)
	{
		if (LF_IsSavedFrom(instigator))
		{
			LF_QueueKnockOut();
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
			&& LF_IsSavedFrom(damageContext.instigator))
		{
			LF_QueueKnockOut();
			return true;
		}

		return super.HijackDamageHandling(damageContext);
	}
}
