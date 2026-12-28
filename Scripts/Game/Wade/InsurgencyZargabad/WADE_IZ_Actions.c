//! Insurgency on Zargabad: takes the suitcase of a dead insurgent.
class WADE_IZ_IntelAction : ScriptedUserAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		return WADE_INS_Tools.IsFit(user);
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		WADE_IZ_DirectorComponent director = WADE_IZ_DirectorComponent.GetInstance();
		if (Replication.IsServer() && director)
			director.TakeIntel(pOwnerEntity);
	}

	//------------------------------------------------------------------------------------------------
	override bool HasLocalEffectOnlyScript()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
	}
}

//! Insurgency on Zargabad: travels between the base and the mobile headquarters. A character can only be moved by its own player's game.
class WADE_IZ_TeleportAction : ScriptedUserAction
{
	[Attribute("0", UIWidgets.CheckBox, "Goes to the base instead of the mobile headquarters.")]
	protected bool m_bToBase;

	//------------------------------------------------------------------------------------------------
	protected bool IsPossible(IEntity user)
	{
		return IsOnFoot(user) && (m_bToBase || WADE_IZ_DirectorComponent.GetInstance().IsHeadquartersReady());
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOnFoot(IEntity user)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(user);
		return character && WADE_IZ_DirectorComponent.GetInstance() && !character.IsInVehicle();
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		return IsOnFoot(user);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		if (IsPossible(user))
			return true;

		SetCannotPerformReason("MHQ must be halted first!");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!pUserEntity || pUserEntity != SCR_PlayerController.GetLocalControlledEntity() || !IsPossible(pUserEntity))
			return;

		WADE_IZ_DirectorComponent director = WADE_IZ_DirectorComponent.GetInstance();
		vector place = director.GetHeadquarters();
		if (m_bToBase)
			place = director.GetBase();

		SCR_Global.TeleportPlayer(SCR_PlayerController.GetLocalPlayerId(), place);
	}

	//------------------------------------------------------------------------------------------------
	override bool HasLocalEffectOnlyScript()
	{
		return true;
	}
}
