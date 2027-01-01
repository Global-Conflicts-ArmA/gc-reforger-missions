//! The C8A1 rifle the Canadians carry can fall through the ground when it is dropped, and never stops falling. Such rifles are removed.
class GEORGE_IM_LostWeapons
{
	protected static const float CHECK_SECONDS = 5;
	protected static const float DEPTH = 50;

	protected ref array<IEntity> m_aWeapons = {};
	protected float m_fNextCheck;

	//------------------------------------------------------------------------------------------------
	//! Called several times per second with the living players.
	void Update(notnull array<IEntity> players)
	{
		float now = GEORGE_IM_Tools.Now();
		if (now < m_fNextCheck)
			return;

		m_fNextCheck = now + CHECK_SECONDS;
		Remember(players);
		BaseWorld world = GetGame().GetWorld();
		for (int i = m_aWeapons.Count() - 1; i >= 0; i--)
		{
			IEntity weapon = m_aWeapons[i];
			if (!weapon)
			{
				m_aWeapons.Remove(i);
				continue;
			}

			vector place = weapon.GetOrigin();
			if (weapon.GetParent() || place[1] > world.GetSurfaceY(place[0], place[2]) - DEPTH)
				continue;

			PrintFormat("GEORGE_IM | Removed a weapon that fell through the ground at %1: %2", place, weapon.GetPrefabData().GetPrefabName());
			m_aWeapons.Remove(i);
			SCR_EntityHelper.DeleteEntityAndChildren(weapon);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Remember(notnull array<IEntity> carriers)
	{
		array<IEntity> carried = {};
		foreach (IEntity carrier : carriers)
		{
			if (!GEORGE_IM_Tools.IsAlive(carrier))
				continue;

			BaseWeaponManagerComponent manager = BaseWeaponManagerComponent.Cast(carrier.FindComponent(BaseWeaponManagerComponent));
			if (!manager)
				continue;

			carried.Clear();
			manager.GetWeaponsList(carried);
			foreach (IEntity weapon : carried)
			{
				if (weapon && weapon.GetPrefabData() && !m_aWeapons.Contains(weapon))
					m_aWeapons.Insert(weapon);
			}
		}
	}
}
