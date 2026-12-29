//! Only the local M777 uses these actions. Keep each upstream action's own checks and execution.
class TLP_ArtilleryStorageAction : SCR_OpenStorageAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}
}

class TLP_ArtilleryLoadAction : TOFTS_ArtilleryLoadAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_ArtilleryShootAction : TOFTS_ArtilleryShootAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_HowitzerFoldAction : TOFTS_HowitzerFoldAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_ArtilleryLoadPropellantAction : TOFTS_ArtilleryLoadPropellantAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_UnloadGunAction : TOFTS_UnloadGunAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_ClearMisfireAction : TOFTS_ClearMisfireAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_HowitzerTurnFoldAction : TOFTS_HowitzerTurnFoldAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_HowitzerTurnAction : TOFTS_HowitzerTurnAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_BreechToggleAction : TOFTS_BreechToggleAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_SledToggleAction : TOFTS_SledToggleAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_RamShellAction : TOFTS_RamShellAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_TakeShellFromSledAction : TOFTS_TakeShellFromSledAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_ArtilleryDisplayPowerAction : TOFTS_ArtilleryDisplayPowerAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_ArtilleryDisplayPageAction : TOFTS_ArtilleryDisplayPageAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_DisplayFocusAction : TOFTS_DisplayFocusAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_FDCLinkGunAction : TOFTS_FDCLinkGunAction
{
	override bool CanBePerformedScript(IEntity user)
	{
		return TLP_CrewAccess.AllowGun(user, this) && super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, TLP_CrewAccess.ARTY))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}
