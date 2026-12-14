//! Ranger Raid: tunes each Ranger's radios once. PRC-152s join the platoon net;
//! every other personal radio joins the owning group's authored frequency.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Ranger Raid radio nets")]
class WADE_RR_RadioNetsScript : GC_MissionScript
{
	[Attribute("48000", UIWidgets.EditBox, "Platoon net in kHz, set on every PRC-152.")]
	protected int m_iPlatoonFrequency;

	[Attribute("US", UIWidgets.EditBox, "Faction whose playable groups are tuned.")]
	protected string m_sFactionKey;

	protected static ref array<IEntity> s_aTuned;
	protected static GC_LobbyManager s_Manager;
	protected static int s_iPlatoonFrequency;
	protected static string s_sFactionKey;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		s_iPlatoonFrequency = m_iPlatoonFrequency;
		s_sFactionKey = m_sFactionKey;
		bool started = s_Manager == manager;
		s_Manager = manager;
		if (!started)
			s_aTuned = {};

		TuneAll();
		if (!started)
		{
			PrintFormat("WADE_RR | Radio nets active: platoon %1 kHz on PRC-152, squad nets on PRC-68", s_iPlatoonFrequency);
			// Late joiners are tuned on the next pass; tuned players are never retuned.
			GetGame().GetCallqueue().Remove(TuneAll);
			GetGame().GetCallqueue().CallLater(TuneAll, 5000, true);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static void TuneAll()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager != s_Manager)
		{
			GetGame().GetCallqueue().Remove(TuneAll);
			s_Manager = null;
			return;
		}

		PlayerManager playerManager = GetGame().GetPlayerManager();
		array<int> playerIds = {};
		foreach (SCR_AIGroup group : manager.GetRegisteredGroups())
		{
			if (!group || !group.GetFaction() || group.GetFaction().GetFactionKey() != s_sFactionKey)
				continue;

			playerIds.Clear();
			playerIds.Copy(group.GetPlayerIDs());
			foreach (int playerId : playerIds)
			{
				IEntity character = playerManager.GetPlayerControlledEntity(playerId);
				if (!character || s_aTuned.Contains(character))
					continue;

				if (TuneCharacter(character, group.GetRadioFrequency()))
					s_aTuned.Insert(character);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool TuneCharacter(IEntity character, int groupFrequency)
	{
		InventoryStorageManagerComponent inventory = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		if (!inventory || groupFrequency <= 0)
			return false;

		array<IEntity> items = {};
		inventory.GetItems(items);
		int tuned;
		foreach (IEntity item : items)
		{
			BaseRadioComponent radio = BaseRadioComponent.Cast(item.FindComponent(BaseRadioComponent));
			if (!radio || radio.TransceiversCount() < 1 || !item.GetPrefabData())
				continue;

			string prefab = item.GetPrefabData().GetPrefabName();
			int frequency = groupFrequency;
			if (prefab.Contains("ANPRC152"))
				frequency = s_iPlatoonFrequency;
			else if (!prefab.Contains("ANPRC68"))
				continue;

			radio.GetTransceiver(0).SetFrequency(frequency);
			tuned++;
		}

		return tuned > 0;
	}
}
