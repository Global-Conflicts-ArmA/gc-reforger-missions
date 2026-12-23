//! The Local Files: the HVT can be shot, bleed out and pass out, but never dies, so either team can carry him to a
//! helicopter. Off for every other character. Only a game master can still kill him.
modded class SCR_CharacterDamageManagerComponent
{
	[Attribute("0", UIWidgets.CheckBox, "This character never dies. Damage that would kill knocks them unconscious instead.", category: "Wade")]
	protected bool m_bWADE_CannotDie;

	protected bool m_bWADE_KnockOutQueued;

	protected static const float WADE_SAVED_HEALTH = 0.01;

	//------------------------------------------------------------------------------------------------
	bool WADE_CannotDie()
	{
		return m_bWADE_CannotDie;
	}

	//------------------------------------------------------------------------------------------------
	protected bool WADE_IsSavedFrom(Instigator instigator)
	{
		return m_bWADE_CannotDie && (!instigator || instigator.GetInstigatorType() != InstigatorType.INSTIGATOR_GM);
	}

	//------------------------------------------------------------------------------------------------
	//! Waits a frame, because this is reached from inside hit zone callbacks.
	protected void WADE_QueueKnockOut()
	{
		if (m_bWADE_KnockOutQueued)
			return;

		m_bWADE_KnockOutQueued = true;
		GetGame().GetCallqueue().Call(WADE_KnockOut);
	}

	//------------------------------------------------------------------------------------------------
	protected void WADE_KnockOut()
	{
		m_bWADE_KnockOutQueued = false;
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
				hitZone.SetHealthScaled(WADE_SAVED_HEALTH);
		}

		HitZone resilience = GetResilienceHitZone();
		if (resilience)
			resilience.SetHealthScaled(0);

		controller.SetUnconscious(true);
	}

	//------------------------------------------------------------------------------------------------
	override void Kill(notnull Instigator instigator)
	{
		if (WADE_IsSavedFrom(instigator))
		{
			WADE_QueueKnockOut();
			return;
		}

		super.Kill(instigator);
	}

	//------------------------------------------------------------------------------------------------
	//! Death is the main hit zone being destroyed. Falls also arrive there, and the base class spreads them to the legs.
	override bool HijackDamageHandling(notnull BaseDamageContext damageContext)
	{
		if (m_bWADE_CannotDie && damageContext.struckHitZone && damageContext.struckHitZone == GetDefaultHitZone()
			&& damageContext.damageType != EDamageType.COLLISION && damageContext.damageValue > 0
			&& WADE_IsSavedFrom(damageContext.instigator))
		{
			WADE_QueueKnockOut();
			return true;
		}

		return super.HijackDamageHandling(damageContext);
	}
}

//! Turning a destroyed vehicle into a wreck deletes everyone inside, so that waits until he has been put out next to it.
//! A player's own machine has to answer first, which takes longer than the usual one frame.
modded class SCR_DestructionBaseHandler
{
	protected static const int WADE_WAIT_STEP = 100; // ms
	protected static const int WADE_WAIT_STEPS = 50;
	protected static const int WADE_EJECT_EVERY = 10;

	protected int m_iWADE_WaitSteps;

	//------------------------------------------------------------------------------------------------
	override void HandleDestruction()
	{
		if (m_iWADE_WaitSteps < WADE_WAIT_STEPS && WADE_PutOutUnkillable(m_iWADE_WaitSteps % WADE_EJECT_EVERY == 0))
		{
			m_iWADE_WaitSteps++;
			GetGame().GetCallqueue().CallLater(StartDestruction, WADE_WAIT_STEP, false, true);
			return;
		}

		m_iWADE_WaitSteps = 0;
		super.HandleDestruction();
	}

	//------------------------------------------------------------------------------------------------
	//! Returns true while someone who cannot die is still inside.
	protected bool WADE_PutOutUnkillable(bool eject)
	{
		Vehicle vehicle = Vehicle.Cast(m_pOwner);
		if (!vehicle || vehicle.IsDeleted())
			return false;

		BaseCompartmentManagerComponent manager = BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(BaseCompartmentManagerComponent));
		if (!manager)
			return false;

		bool inside;
		array<BaseCompartmentSlot> compartments = {};
		manager.GetCompartments(compartments);
		foreach (BaseCompartmentSlot compartment : compartments)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(compartment.GetOccupant());
			if (!character)
				continue;

			SCR_CharacterDamageManagerComponent damage = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
			if (!damage || !damage.WADE_CannotDie())
				continue;

			inside = true;
			if (eject)
				compartment.EjectOccupant(true, true);
		}

		return inside;
	}
}

//! The pause menu's Respawn button kills the player directly, so it does nothing for a character who cannot die.
modded class GC_LobbyRespawnComponent
{
	//------------------------------------------------------------------------------------------------
	override void RequestPlayerSuicide()
	{
		PlayerController controller = GetGame().GetPlayerController();
		if (controller)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(controller.GetControlledEntity());
			if (character)
			{
				SCR_CharacterDamageManagerComponent damage = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
				if (damage && damage.WADE_CannotDie())
					return;
			}
		}

		super.RequestPlayerSuicide();
	}
}
