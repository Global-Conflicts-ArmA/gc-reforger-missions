//! Attacks from where the soldier stands. The usual attack starts with a run to better cover, and nobody aims on the run.
class WADE_CL_PostAttackBehavior : SCR_AIAttackBehavior
{
	//------------------------------------------------------------------------------------------------
	void WADE_CL_PostAttackBehavior(SCR_AIUtilityComponent utility, SCR_AIActivityBase groupActivity, BaseTarget target, BaseTarget prevTarget, float priorityLevel = PRIORITY_LEVEL_NORMAL)
	{
	}

	//------------------------------------------------------------------------------------------------
	override float CustomEvaluate()
	{
		float priority = super.CustomEvaluate();
		m_bUseCombatMove = false;
		return priority;
	}
}

//! Answers every new target with that attack.
class WADE_CL_PostTargetReaction : SCR_AITargetReaction_SelectedTargetChanged
{
	//------------------------------------------------------------------------------------------------
	override protected void CreateAttackActionForTarget(notnull SCR_AIUtilityComponent utility, notnull BaseTarget target, BaseTarget prevTarget)
	{
		if (target.GetTargetEntity())
			utility.AddAction(new WADE_CL_PostAttackBehavior(utility, null, target, prevTarget));
	}
}

//! A soldier in a trench, a bunker or a gun nest, or behind sandbags. He turns, aims, shoots and ducks, but nothing
//! makes him leave his spot: no better cover, no hurt comrade and no helicopter in the distance.
class WADE_CL_Sentry
{
	protected ChimeraCharacter m_Soldier;
	protected vector m_vSpot;
	protected AIControlComponent m_Control;
	protected CharacterControllerComponent m_Controller;
	protected SCR_AIUtilityComponent m_Utility;
	protected bool m_bHeld;
	protected float m_fDownUntil;
	protected float m_fNextDuck;

	//! A blast can throw him out of his position. From this far away he walks back.
	protected static const float LOST = 2.5;

	//------------------------------------------------------------------------------------------------
	//! Holds a soldier where he is now. Keep the result and call Update several times a second.
	static WADE_CL_Sentry Create(IEntity soldier)
	{
		SCR_AIUtilityComponent utility = WADE_CL_Tools.GetUtility(soldier);
		if (!utility || !utility.m_ConfigComponent)
			return null;

		WADE_CL_Sentry sentry = new WADE_CL_Sentry();
		sentry.m_Soldier = ChimeraCharacter.Cast(soldier);
		sentry.m_vSpot = soldier.GetOrigin();
		sentry.m_Control = AIControlComponent.Cast(soldier.FindComponent(AIControlComponent));
		sentry.m_Controller = CharacterControllerComponent.Cast(soldier.FindComponent(CharacterControllerComponent));
		sentry.m_Utility = utility;
		if (!sentry.m_Soldier || !sentry.m_Controller)
			return null;

		utility.m_ConfigComponent.m_Reaction_SelectedTargetChanged = new WADE_CL_PostTargetReaction();
		utility.m_ConfigComponent.m_Reaction_RetreatFromTarget = null;
		return sentry;
	}

	//------------------------------------------------------------------------------------------------
	//! False once the soldier is out of the fight.
	bool Update()
	{
		if (!WADE_CL_Tools.IsAlive(m_Soldier) || !m_Utility)
			return false;

		if (!IsOnDuty())
		{
			Hold(false);
			return true;
		}

		if (m_Soldier.IsInVehicle())
		{
			Hold(false);
			m_vSpot = m_Soldier.GetOrigin();
			WADE_CL_Tools.DropErrands(m_Utility);
			return true;
		}

		Hold(IsAtSpot());
		if (m_bHeld)
		{
			WADE_CL_Tools.DropErrands(m_Utility);
			StayReady();
		}

		if (!m_Controller.IsUnconscious())
			UpdateStance();

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! A Game Master can play the soldier himself or give his group an order. Then he is free to go. So is a gunner on
	//! his way back to his gun: he gets up when an enemy is out of its reach and sits down again after that.
	protected bool IsOnDuty()
	{
		if (!m_Control.IsAIActivated() || GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(m_Soldier) > 0)
			return false;

		if (SCR_AIGetInVehicle.Cast(m_Utility.GetCurrentBehavior()))
			return false;

		AIGroup group = m_Control.GetAIAgent().GetParentGroup();
		return !group || !group.GetCurrentWaypoint();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAtSpot()
	{
		if (vector.DistanceXZ(m_Soldier.GetOrigin(), m_vSpot) > LOST)
			return false;

		return m_bHeld || !m_Utility.FindActionOfType(SCR_AIMoveIndividuallyBehavior);
	}

	//------------------------------------------------------------------------------------------------
	protected void Hold(bool hold)
	{
		if (hold && !m_Controller.GetDisableMovementControls())
			m_Controller.SetDisableMovementControls(true);

		if (!hold && m_bHeld)
			m_Controller.SetDisableMovementControls(false);

		m_bHeld = hold;
	}

	//------------------------------------------------------------------------------------------------
	//! Whoever is busy running somewhere does not shoot, even if he gets nowhere. So he does not get to start.
	protected void StayReady()
	{
		m_Utility.SetStateAllActionsOfType(SCR_AIHealWaitBehavior, EAIActionState.FAILED);
		m_Utility.SetStateAllActionsOfType(SCR_AIMoveAndInvestigateBehavior, EAIActionState.FAILED);
		m_Utility.SetStateAllActionsOfType(SCR_AIMoveInFormationBehavior, EAIActionState.FAILED);
		m_Utility.SetStateAllActionsOfType(SCR_AIAvoidCharacterBehavior, EAIActionState.FAILED);
		m_Utility.SetStateAllActionsOfType(SCR_AIMoveFromDangerBehavior, EAIActionState.FAILED, true);

		// Covering fire and watching where shots come from include a search for cover.
		SCR_AIBehaviorBase behavior = m_Utility.GetCurrentBehavior();
		if (behavior)
			behavior.m_bUseCombatMove = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Goes down to reload and now and then under fire, and comes up again to shoot.
	protected void UpdateStance()
	{
		float now = WADE_CL_Tools.Now();
		if (m_Controller.IsReloading())
		{
			m_fDownUntil = now + 0.5;
		}
		else if (now > m_fNextDuck && m_Utility.m_ThreatSystem.GetState() == EAIThreatState.THREATENED)
		{
			m_fDownUntil = now + Math.RandomFloat(2, 4.5);
			m_fNextDuck = m_fDownUntil + Math.RandomFloat(4, 9);
		}

		ECharacterStance stance = ECharacterStance.STAND;
		if (now < m_fDownUntil)
			stance = ECharacterStance.CROUCH;

		if (m_Controller.GetStance() != stance)
			SCR_AIStanceHandling.SetStance(m_Controller, stance);
	}
}
