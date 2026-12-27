//! GC Lobby fixes a group's authored transform before slotting. Provide its existing
//! spawnOverride for this mission only, preserving admin overrides and role reservations.
modded class GC_LobbyManager
{
	//------------------------------------------------------------------------------------------------
	override protected bool SpawnSlotEntity(GC_Slot slot, bool force, SCR_AIGroup expectedGroup = null, EntitySpawnParams spawnOverride = null)
	{
		if (Replication.IsServer() && GetManager() == this && slot && !slot.GetEntity() && !spawnOverride && !slot.GetAdminSpawnPoint())
		{
			GC_WookieeSchoolComponent school = GC_WookieeSchoolComponent.Active();
			if (school && school.GetOwner() == GetOwner())
			{
				SCR_AIGroup group = ResolveSlotGroup(slot);
				if (group && group.GetName().StartsWith("WS_"))
				{
					EntitySpawnParams placement = school.SpawnFor(group, slot.GetGroupSlotIndex());
					if (!placement)
						return false;
					return super.SpawnSlotEntity(slot, force, group, placement);
				}
			}
		}
		return super.SpawnSlotEntity(slot, force, expectedGroup, spawnOverride);
	}
}

//! Native invoker names persist between worlds even after removing their callbacks.
//! Lobby's completion list and slash dispatch let us expose this command only here.
[BaseContainerProps(configRoot: true)]
modded class SCR_ChatPanelManager
{
	//------------------------------------------------------------------------------------------------
	override void GC_CollectChatCommands(GC_ChatCompletion list, bool allowPrivateMessages)
	{
		super.GC_CollectChatCommands(list, allowPrivateMessages);
		GC_WookieeSchoolComponent school = GC_WookieeSchoolComponent.Active();
		if (school && school.IsStaging() && SCR_Global.IsAdmin())
			list.Add("reroll", "Replace the building and all three starts");
	}

	//------------------------------------------------------------------------------------------------
	override void Internal_OnChatCommand(SCR_ChatPanel panel, string command, string otherData)
	{
		if (command != "reroll" || !GC_WookieeSchoolComponent.Active())
		{
			super.Internal_OnChatCommand(panel, command, otherData);
			return;
		}

		otherData.TrimInPlace();
		GC_LobbyPlayerController player = GC_LobbyPlayerController.Cast(GetGame().GetPlayerController());
		if (player)
			player.GC_RequestSchoolReroll(!otherData.IsEmpty());
	}
}

modded class GC_LobbyPlayerController
{
	//------------------------------------------------------------------------------------------------
	void GC_RequestSchoolReroll(bool hasArguments)
	{
		if (GetGame().GetPlayerController() != this || !GC_WookieeSchoolComponent.Active())
			return;
		if (Replication.IsServer())
			GC_RpcAskSchoolReroll(hasArguments);
		else
			Rpc(GC_RpcAskSchoolReroll, hasArguments);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void GC_RpcAskSchoolReroll(bool hasArguments)
	{
		GC_WookieeSchoolComponent school = GC_WookieeSchoolComponent.Active();
		if (!Replication.IsServer() || !school)
			return;
		int id = GetPlayerId();
		if (id <= 0 || GetGame().GetPlayerManager().GetPlayerController(id) != this)
		{
			GC_AdminActionLogger.Log(id, "school-reroll", "Everon", "rejected-unresolved-requester");
			return;
		}
		GC_SchoolReply(school.RequestReroll(id, hasArguments));
	}

	//------------------------------------------------------------------------------------------------
	void GC_SchoolReply(string message)
	{
		if (!Replication.IsServer() || !GC_WookieeSchoolComponent.Active())
			return;
		if (GetGame().GetPlayerController() == this)
			GC_RpcDoSchoolReply(message);
		else
			Rpc(GC_RpcDoSchoolReply, message);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void GC_RpcDoSchoolReply(string message)
	{
		if (GetGame().GetPlayerController() != this || !GC_WookieeSchoolComponent.Active())
			return;
		SCR_ChatComponent chat = SCR_ChatComponent.Cast(FindComponent(SCR_ChatComponent));
		if (chat)
			chat.ShowMessage(message);
	}
}
