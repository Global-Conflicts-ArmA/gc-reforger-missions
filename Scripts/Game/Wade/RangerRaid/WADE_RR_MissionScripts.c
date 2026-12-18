//! Ranger Raid: tunes each Ranger's radios once. PRC-152s join the platoon net;
//! every other personal radio joins the owning group's authored frequency.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Ranger Raid radio nets")]
class WADE_RR_RadioNetsScript : GC_MissionScript
{
	[Attribute("48000", UIWidgets.EditBox, "Platoon net in kHz, set on every PRC-152.")]
	protected int m_iPlatoonFrequency;

	[Attribute("RHS_USAF", UIWidgets.EditBox, "Faction whose playable groups are tuned.")]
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

//! Ranger Raid: puts guards up in towers. Groups and their members spawn on the ground, so once
//! the members exist each listed group's members are lifted by the platform height above the
//! group's position and turned to its heading. Author each group at the foot of its tower (the
//! tower's origin) and give it a small Defend waypoint at the platform.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Ranger Raid tower guards")]
class WADE_RR_TowerGuardScript : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "Names of the AI groups to place. Author each group at the foot of its tower, facing out.")]
	protected ref array<string> m_aGroupNames;

	[Attribute("3.5", UIWidgets.EditBox, "Platform height above the group's position, in metres.", params: "0 50")]
	protected float m_fPlatformHeight;

	[Attribute("1", UIWidgets.EditBox, "Sideways spacing between members of one group, in metres.", params: "0 5")]
	protected float m_fSpacing;

	protected static ref array<string> s_aPending;
	protected static float s_fSpacing;
	protected static float s_fPlatformHeight;
	protected static int s_iTries;

	protected static const int MAX_TRIES = 30;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!m_aGroupNames || m_aGroupNames.IsEmpty())
			return false;

		s_aPending = {};
		s_aPending.Copy(m_aGroupNames);
		s_fSpacing = m_fSpacing;
		s_fPlatformHeight = m_fPlatformHeight;
		s_iTries = 0;
		GetGame().GetCallqueue().Remove(PlaceAll);
		PlaceAll();
		if (!s_aPending.IsEmpty())
			GetGame().GetCallqueue().CallLater(PlaceAll, 1000, true);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static void PlaceAll()
	{
		s_iTries++;
		for (int i = s_aPending.Count() - 1; i >= 0; i--)
		{
			if (Place(s_aPending[i]))
				s_aPending.Remove(i);
		}

		if (s_aPending.IsEmpty() || s_iTries >= MAX_TRIES)
		{
			GetGame().GetCallqueue().Remove(PlaceAll);
			foreach (string missing : s_aPending)
				PrintFormat("WADE_RR | Tower guard group %1 not found or empty", missing, level: LogLevel.WARNING);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! True once the group's members are on their platform.
	protected static bool Place(string groupName)
	{
		AIGroup group = AIGroup.Cast(GetGame().GetWorld().FindEntityByName(groupName));
		if (!group)
			return false;

		array<AIAgent> agents = {};
		group.GetAgents(agents);
		if (agents.IsEmpty())
			return false;

		vector mat[4];
		group.GetWorldTransform(mat);
		vector side = mat[0];
		for (int i; i < agents.Count(); i++)
		{
			BaseGameEntity character = BaseGameEntity.Cast(agents[i].GetControlledEntity());
			if (!character)
				continue;

			vector placed[4];
			placed[0] = mat[0];
			placed[1] = mat[1];
			placed[2] = mat[2];
			placed[3] = mat[3] + side * (s_fSpacing * (i - (agents.Count() - 1) * 0.5));
			placed[3][1] = placed[3][1] + s_fPlatformHeight;
			character.Teleport(placed);
		}

		return true;
	}
}

//! Ranger Raid: puts each player's own character prone when it first appears near this entity
//! during the match. Runs locally on every client (stance is owner-controlled), so place it as a
//! plain world entity at the patrol base; it needs no replication.
[ComponentEditorProps(category: "GameScripted/Wade", description: "Ranger Raid prone start")]
class WADE_RR_ProneStartComponentClass : ScriptComponentClass
{
}

class WADE_RR_ProneStartComponent : ScriptComponent
{
	[Attribute("150", UIWidgets.EditBox, "Characters that appear within this many meters start prone.")]
	protected float m_fRadius;

	[Attribute("RHS_USAF", UIWidgets.EditBox, "Only characters of this faction are affected.")]
	protected string m_sFactionKey;

	protected IEntity m_Handled;

	//------------------------------------------------------------------------------------------------
	override protected void OnPostInit(IEntity owner)
	{
		if (!GetGame().InPlayMode() || RplSession.Mode() == RplMode.Dedicated)
			return;

		GetGame().GetCallqueue().CallLater(Tick, 500, true);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnDelete(IEntity owner)
	{
		GetGame().GetCallqueue().Remove(Tick);
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		GC_LobbyGameMode mode = GC_LobbyGameMode.GetGameMode();
		PlayerController controller = GetGame().GetPlayerController();
		if (!mode || mode.GetState() != SCR_EGameModeState.GAME || !controller)
			return;

		ChimeraCharacter character = ChimeraCharacter.Cast(controller.GetControlledEntity());
		if (!character || character == m_Handled)
			return;

		CharacterControllerComponent control = character.GetCharacterController();
		if (!control || control.IsDead() || CompartmentAccessComponent.GetVehicleIn(character))
			return;

		m_Handled = character;
		FactionAffiliationComponent affiliation = FactionAffiliationComponent.Cast(character.FindComponent(FactionAffiliationComponent));
		Faction faction;
		if (affiliation)
			faction = affiliation.GetAffiliatedFaction();
		if (!faction || faction.GetFactionKey() != m_sFactionKey)
			return;

		if (vector.DistanceXZ(character.GetOrigin(), GetOwner().GetOrigin()) > m_fRadius)
			return;

		control.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOPRONE);
	}
}
