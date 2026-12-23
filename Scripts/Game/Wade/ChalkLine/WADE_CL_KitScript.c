//! Chalk Line: what every soldier of the platoon gets on top of his own loadout. He carries mortar shells for the
//! mortar team, to be dropped off at the mortar, and his radios are put on their nets. Late joiners get the same.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Chalk Line mortar shells and radio nets")]
class WADE_CL_KitScript : GC_MissionScript
{
	[Attribute("{14260CFC175F3490}Prefabs/Weapons/Ammo/Ammo_Shell_81mm_HE_L41A3.et", UIWidgets.ResourceNamePicker, "Shell.", "et")]
	protected ResourceName m_sShell;

	[Attribute("2", UIWidgets.EditBox, "Shells for each soldier.", params: "0 10")]
	protected int m_iShells;

	[Attribute("1", UIWidgets.EditBox, "Shells for a soldier who already has a heavy load.", params: "0 10")]
	protected int m_iHeavyShells;

	[Attribute("", UIWidgets.EditBox, "Parts of the prefab names of soldiers with a heavy load.")]
	protected ref array<string> m_aHeavyRoles;

	[Attribute("", UIWidgets.ResourceNamePicker, "Backpack for soldiers whose pockets are too small for a shell.", "et")]
	protected ResourceName m_sBackpack;

	[Attribute("ANPRC77", UIWidgets.EditBox, "Part of the prefab name of the radios that are always on the platoon net. Otherwise a soldier's first radio is on the net of his own section and a second one on the platoon net.")]
	protected string m_sPlatoonRadio;

	[Attribute("{73950FBA2D7DB5C5}Prefabs/Items/Equipment/Radios/US/Radio_ANPRC68.et", UIWidgets.ResourceNamePicker, "Second radio for commanders.", "et")]
	protected ResourceName m_sCommandRadio;

	[Attribute("", UIWidgets.EditBox, "Parts of the prefab names of soldiers who get the second radio.")]
	protected ref array<string> m_aCommandRoles;

	[Attribute("48000", UIWidgets.EditBox, "Platoon net in kHz.")]
	protected int m_iPlatoonNet;

	[Attribute("UK", UIWidgets.EditBox, "Faction of the platoon.")]
	protected FactionKey m_sFaction;

	protected GC_LobbyManager m_Manager;
	//! When each soldier was first seen. Zero once he has his kit.
	protected ref map<IEntity, float> m_mSoldiers = new map<IEntity, float>();

	protected static ref array<ref WADE_CL_KitScript> s_aRunning;

	protected static const int UPDATE_MS = 2000;
	//! A loadout needs a few seconds after the soldier appears.
	protected static const float SETTLE_SECONDS = 6;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer())
			return false;

		if (!s_aRunning)
			s_aRunning = {};

		if (s_aRunning.Contains(this))
			return true;

		m_Manager = manager;
		s_aRunning.Insert(this);
		GetGame().GetCallqueue().CallLater(Update, UPDATE_MS, true);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Update()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager != m_Manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			GetGame().GetCallqueue().Remove(Update);
			s_aRunning.RemoveItem(this);
			return;
		}

		float now = WADE_CL_Tools.Now();
		array<IEntity> soldiers = {};
		WADE_CL_Tools.CollectPlayers(m_sFaction, soldiers);
		foreach (IEntity soldier : soldiers)
		{
			float seen;
			if (!m_mSoldiers.Find(soldier, seen))
			{
				m_mSoldiers.Insert(soldier, now);
				continue;
			}

			if (seen <= 0 || now - seen < SETTLE_SECONDS)
				continue;

			m_mSoldiers.Set(soldier, 0);
			InventoryStorageManagerComponent inventory = InventoryStorageManagerComponent.Cast(soldier.FindComponent(InventoryStorageManagerComponent));
			if (!inventory)
				continue;

			IssueRadio(soldier, inventory);
			IssueShells(soldier, inventory);
			TuneRadios(inventory, FindSectionNet(GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(soldier)));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasRole(IEntity soldier, array<string> roles)
	{
		string name = soldier.GetPrefabData().GetPrefabName();
		foreach (string role : roles)
		{
			if (name.Contains(role))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Section commanders listen to their own section and to the platoon.
	protected void IssueRadio(IEntity soldier, InventoryStorageManagerComponent inventory)
	{
		if (!HasRole(soldier, m_aCommandRoles))
			return;

		if (!inventory.TrySpawnPrefabToStorage(m_sCommandRadio))
			PrintFormat("WADE_CL | No room for a second radio on %1", FilePath.StripPath(soldier.GetPrefabData().GetPrefabName()), level: LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	protected void IssueShells(IEntity soldier, InventoryStorageManagerComponent inventory)
	{
		string name = soldier.GetPrefabData().GetPrefabName();
		int wanted = m_iShells;
		if (HasRole(soldier, m_aHeavyRoles))
			wanted = m_iHeavyShells;

		int given = Give(inventory, wanted);
		if (given < wanted && !m_sBackpack.IsEmpty() && inventory.TrySpawnPrefabToStorage(m_sBackpack))
			given += Give(inventory, wanted - given);

		PrintFormat("WADE_CL | %1 of %2 mortar shells for %3", given, wanted, FilePath.StripPath(name));
	}

	//------------------------------------------------------------------------------------------------
	protected int Give(InventoryStorageManagerComponent inventory, int count)
	{
		int given;
		for (int i; i < count; i++)
		{
			if (inventory.TrySpawnPrefabToStorage(m_sShell, null, -1, EStoragePurpose.PURPOSE_DEPOSIT))
				given++;
		}

		return given;
	}

	//------------------------------------------------------------------------------------------------
	protected void TuneRadios(InventoryStorageManagerComponent inventory, int sectionNet)
	{
		bool sectionTuned;
		array<IEntity> items = {};
		inventory.GetItems(items);
		foreach (IEntity item : items)
		{
			BaseRadioComponent radio = BaseRadioComponent.Cast(item.FindComponent(BaseRadioComponent));
			if (!radio || radio.TransceiversCount() == 0 || !item.GetPrefabData())
				continue;

			int net = sectionNet;
			if (sectionTuned || item.GetPrefabData().GetPrefabName().Contains(m_sPlatoonRadio))
				net = m_iPlatoonNet;
			else
				sectionTuned = true;

			if (net > 0)
				radio.GetTransceiver(0).SetFrequency(net);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected int FindSectionNet(int playerId)
	{
		foreach (SCR_AIGroup group : m_Manager.GetRegisteredGroups())
		{
			if (group && group.GetPlayerIDs().Contains(playerId))
				return group.GetRadioFrequency();
		}

		return 0;
	}
}
