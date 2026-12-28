//! Keep the transmitter's native damage phases, but exclude impact and processed fragment damage too.
class TLP_DominationTowerHitZone : SCR_HitZone
{
	//------------------------------------------------------------------------------------------------
	override float ComputeEffectiveDamage(notnull BaseDamageContext damageContext, bool isDOT)
	{
		if (damageContext.damageType != EDamageType.EXPLOSIVE)
			return 0;

		return super.ComputeEffectiveDamage(damageContext, isDOT);
	}
}
