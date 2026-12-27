//! Living war: one real soldier who stands in for a man on the map.
class WADE_LW_Soldier
{
	protected ChimeraCharacter m_Character;
	protected float m_fAge;
	//! Rounds he had when his ammunition was handed out and when it was last counted. -1 until then.
	protected int m_iRoundsFull = -1;
	protected int m_iRounds;

	//------------------------------------------------------------------------------------------------
	void WADE_LW_Soldier(ChimeraCharacter character)
	{
		m_Character = character;
	}

	//------------------------------------------------------------------------------------------------
	ChimeraCharacter GetCharacter()
	{
		return m_Character;
	}

	//------------------------------------------------------------------------------------------------
	protected ECharacterLifeState GetState()
	{
		if (!m_Character || !m_Character.GetCharacterController())
			return ECharacterLifeState.DEAD;

		return m_Character.GetCharacterController().GetLifeState();
	}

	//------------------------------------------------------------------------------------------------
	bool IsAlive()
	{
		return GetState() != ECharacterLifeState.DEAD;
	}

	//------------------------------------------------------------------------------------------------
	//! Alive and on his feet.
	bool IsFit()
	{
		return GetState() == ECharacterLifeState.ALIVE;
	}

	//------------------------------------------------------------------------------------------------
	bool IsFighting()
	{
		if (!IsFit())
			return false;

		AIControlComponent control = AIControlComponent.Cast(m_Character.FindComponent(AIControlComponent));
		if (!control || !control.GetControlAIAgent())
			return false;

		SCR_AIInfoComponent info = SCR_AIInfoComponent.Cast(control.GetControlAIAgent().FindComponent(SCR_AIInfoComponent));
		return info && info.GetThreatState() >= EAIThreatState.ALERTED;
	}

	//------------------------------------------------------------------------------------------------
	//! Takes away what the group no longer had on the map. Waits until the game has filled his pockets.
	void HandOutAmmo(float seconds, float share)
	{
		if (m_iRoundsFull >= 0)
			return;

		m_fAge += seconds;
		if (m_fAge < 4 || !IsFit())
			return;

		array<MagazineComponent> magazines = {};
		int rounds = FindMagazines(magazines);
		if (share < 0.95)
		{
			// the loaded magazine comes first and stays, so nobody is left with an empty rifle
			int left = Math.Ceil(rounds * share);
			foreach (int index, MagazineComponent magazine : magazines)
			{
				int count = magazine.GetAmmoCount();
				if (index > 0 && left <= 0)
					Discard(magazine);
				else if (index > 0 && left < count)
					magazine.SetAmmoCount(left);

				left -= count;
			}

			magazines.Clear();
			rounds = Math.Ceil(rounds * share);
		}

		m_iRoundsFull = Math.Max(rounds, 1);
		m_iRounds = m_iRoundsFull;
	}

	//------------------------------------------------------------------------------------------------
	//! Share of his ammunition fired since the last count.
	float CountFired()
	{
		if (m_iRoundsFull < 0 || !IsAlive())
			return 0;

		array<MagazineComponent> magazines = {};
		int rounds = FindMagazines(magazines);
		float fired = Math.Max(m_iRounds - rounds, 0);
		m_iRounds = Math.Min(m_iRounds, rounds);
		return fired / m_iRoundsFull;
	}

	//------------------------------------------------------------------------------------------------
	//! Loaded ones first. Returns the rounds in all of them.
	protected int FindMagazines(notnull array<MagazineComponent> magazines)
	{
		BaseWeaponManagerComponent manager = BaseWeaponManagerComponent.Cast(m_Character.FindComponent(BaseWeaponManagerComponent));
		array<IEntity> weapons = {};
		if (manager)
			manager.GetWeaponsList(weapons);

		foreach (IEntity entity : weapons)
		{
			BaseWeaponComponent weapon = BaseWeaponComponent.Cast(entity.FindComponent(BaseWeaponComponent));
			if (!weapon)
				continue;

			MagazineComponent loaded = MagazineComponent.Cast(weapon.GetCurrentMagazine());
			if (loaded && !magazines.Contains(loaded))
				magazines.Insert(loaded);
		}

		InventoryStorageManagerComponent inventory = InventoryStorageManagerComponent.Cast(m_Character.FindComponent(InventoryStorageManagerComponent));
		array<IEntity> items = {};
		if (inventory)
			inventory.GetItems(items);

		foreach (IEntity item : items)
		{
			MagazineComponent magazine = MagazineComponent.Cast(item.FindComponent(MagazineComponent));
			if (magazine && !magazines.Contains(magazine))
				magazines.Insert(magazine);
		}

		int rounds = 0;
		foreach (MagazineComponent counted : magazines)
		{
			rounds += counted.GetAmmoCount();
		}

		return rounds;
	}

	//------------------------------------------------------------------------------------------------
	protected void Discard(MagazineComponent magazine)
	{
		InventoryStorageManagerComponent inventory = InventoryStorageManagerComponent.Cast(m_Character.FindComponent(InventoryStorageManagerComponent));
		if (inventory)
			inventory.TryDeleteItem(magazine.GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	void Delete()
	{
		if (m_Character)
			RplComponent.DeleteRplEntity(m_Character, false);
	}
}
