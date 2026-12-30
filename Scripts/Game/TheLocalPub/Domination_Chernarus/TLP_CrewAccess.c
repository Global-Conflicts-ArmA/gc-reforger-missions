//! Qualifications come only from the current GC slot. No population state is used.
class TLP_CrewAccess
{
	static const string AIR = "Players_Pilotsquad";
	static const string ARMOUR = "Players_Armoursquad";
	static const string ARTY = "Players_ArtySquad";

	// Unique to Rain in the authored roster. Available even when the group is streamed out.
	static bool IsRainObserver(string role)
	{
		return role.EndsWith("/Character_US_2003_W_FO.et");
	}

	static bool Qualified(IEntity user, string groupName)
	{
		if (!user)
			return false;

		int id = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(user);
		GC_LobbyManager lobby = GC_LobbyManager.GetManager();
		if (id <= 0 || !lobby)
			return false;

		GC_Slot slot = lobby.GetSlotByPlayerId(id);
		if (!slot || slot.GetPlayerId() != id || slot.IsKIA())
			return false;
		if (Replication.IsServer() && slot.GetEntity() != user)
			return false;

		// These authored GC slot prefabs are unique to the three specialist
		// squads. The named editor group may be absent on a remote client.
		string role = slot.GetAuthoredPrefab();
		if (groupName == ARTY)
			return role.EndsWith("/Character_US_2003_W_MortarCO.et") || role.EndsWith("/Character_US_2003_W_MortarCrew.et") || IsRainObserver(role);
		if (groupName == AIR)
			return role.EndsWith("/Character_2009_US_Pilot.et");
		if (groupName == ARMOUR)
			return role.EndsWith("/Character_US_CrewCommander_P.et") || role.EndsWith("/Character_US_CrewGunner_P.et") || role.EndsWith("/Character_US_CrewDriver_P.et");
		return false;
	}

	static string Requirement(IEntity root, BaseCompartmentSlot seat)
	{
		if (!root || !root.GetPrefabData())
			return "";

		string path = root.GetPrefabData().GetPrefabName();
		path.ToLower();
		if (path.EndsWith("/tlp_chernodomi_domm777.et") || path.EndsWith("/m777_howitzer.et"))
			return ARTY;

		Vehicle vehicle = Vehicle.Cast(root);
		if (!vehicle)
			return "";

		bool aircraft = HelicopterControllerComponent.Cast(vehicle.GetVehicleController()) != null || path.Contains("/helicopters/") || path.Contains("/tlp_chernodomi_domlynx.et") || path.Contains("/tlp_chernodomi_domchinook.et") || path.Contains("/tlp_chernodomi_dommh60.et");
		bool armour = vehicle.m_eVehicleType == EVehicleType.APC || path.Contains("/tracked/") || path.Contains("/ifv/") || path.Contains("/bmp") || path.Contains("/btr") || path.Contains("/brdm") || path.Contains("/lav25") || path.Contains("/m113") || path.Contains("/tlp_chernodomi_dombradley");
		if (!aircraft && !armour)
			return "";

		// A null seat represents GC's passenger-operated driver control.
		if (seat)
		{
			string name = seat.GetCompartmentName(true);
			if (seat.GetUIInfo())
				name += " " + seat.GetUIInfo().GetName();
			name.ToLower();
			bool command = name.Contains("commander") || name.Contains("_cmd_");
			bool pilot = seat.GetType() == ECompartmentType.PILOT || seat.IsPiloting() || name.Contains("pilot");
			if (!pilot && !command && (aircraft || seat.GetType() != ECompartmentType.TURRET))
				return "";
		}

		if (aircraft)
			return AIR;
		return ARMOUR;
	}

	static string Reason(string groupName)
	{
		if (groupName == AIR)
			return "Requires a Starlight pilot slot.";
		if (groupName == ARTY)
			return "Requires a Rain artillery slot.";
		return "Requires a Hammer armour crew slot.";
	}

	static bool AllowGun(IEntity user, BaseUserAction action)
	{
		if (Qualified(user, ARTY))
			return true;
		action.SetCannotPerformReason(Reason(ARTY));
		return false;
	}
}

//! Check the cockpit action itself before the get-in animation starts.
class TLP_PilotEntryAction : SCR_GetInUserAction
{
	protected string RequiredGroup()
	{
		return TLP_CrewAccess.AIR;
	}

	override bool CanBePerformedScript(IEntity user)
	{
		if (!TLP_CrewAccess.Qualified(user, RequiredGroup()))
		{
			SetCannotPerformReason(TLP_CrewAccess.Reason(RequiredGroup()));
			return false;
		}
		return super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, RequiredGroup()))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_PilotSwitchAction : SCR_SwitchSeatAction
{
	protected string RequiredGroup()
	{
		return TLP_CrewAccess.AIR;
	}

	override bool CanBePerformedScript(IEntity user)
	{
		if (!TLP_CrewAccess.Qualified(user, RequiredGroup()))
		{
			SetCannotPerformReason(TLP_CrewAccess.Reason(RequiredGroup()));
			return false;
		}
		return super.CanBePerformedScript(user);
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (TLP_CrewAccess.Qualified(pUserEntity, RequiredGroup()))
			super.PerformAction(pOwnerEntity, pUserEntity);
	}
}

class TLP_ArmourEntryAction : TLP_PilotEntryAction
{
	override protected string RequiredGroup()
	{
		return TLP_CrewAccess.ARMOUR;
	}
}

class TLP_ArmourSwitchAction : TLP_PilotSwitchAction
{
	override protected string RequiredGroup()
	{
		return TLP_CrewAccess.ARMOUR;
	}
}

class TLP_CrewLockClass : SCR_BaseLockComponentClass
{
}

//! Stock get-in and switch-seat actions both ask this component.
class TLP_CrewLock : SCR_BaseLockComponent
{
	protected string m_sDeniedGroup;

	override bool IsLocked(IEntity user, BaseCompartmentSlot compartmentSlot)
	{
		m_sDeniedGroup = "";
		if (super.IsLocked(user, compartmentSlot))
			return true;
		if (!user || !compartmentSlot || GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(user) <= 0)
			return false;

		string groupName = TLP_CrewAccess.Requirement(GetOwner(), compartmentSlot);
		if (groupName.IsEmpty() || TLP_CrewAccess.Qualified(user, groupName))
			return false;

		m_sDeniedGroup = groupName;
		return true;
	}

	override LocalizedString GetCannotPerformReason(IEntity user)
	{
		if (m_sDeniedGroup.IsEmpty())
			return super.GetCannotPerformReason(user);
		return TLP_CrewAccess.Reason(m_sDeniedGroup);
	}
}

class TLP_CrewControllerClass : GC_LobbyPlayerControllerClass
{
}

class TLP_CrewController : GC_LobbyPlayerController
{
	protected SCR_CompartmentAccessComponent m_TLPAccess;
	protected TextWidget m_TLPRestriction;

	override VehicleControllerComponent GC_GetSeatController()
	{
		VehicleControllerComponent controller = super.GC_GetSeatController();
		if (!controller)
			return null;

		string groupName = TLP_CrewAccess.Requirement(controller.GetOwner(), null);
		if (!groupName.IsEmpty() && !TLP_CrewAccess.Qualified(GetControlledEntity(), groupName))
			return null;
		return controller;
	}

	override void OnControlledEntityChanged(IEntity from, IEntity to)
	{
		super.OnControlledEntityChanged(from, to);
		TLP_ClearRestriction();
		if (!Replication.IsServer())
			return;

		if (m_TLPAccess)
			m_TLPAccess.GetOnCompartmentEntered().Remove(TLP_OnEntry);
		GetGame().GetCallqueue().Remove(TLP_CheckSeat);
		m_TLPAccess = null;
		if (!to)
			return;

		m_TLPAccess = SCR_CompartmentAccessComponent.Cast(to.FindComponent(SCR_CompartmentAccessComponent));
		if (!m_TLPAccess)
			return;

		m_TLPAccess.GetOnCompartmentEntered().Insert(TLP_OnEntry);
		if (m_TLPAccess.GetCompartment())
			GetGame().GetCallqueue().CallLater(TLP_CheckSeat, 1, false, 0);
	}

	protected void TLP_OnEntry(IEntity vehicle, BaseCompartmentManagerComponent manager, int managerId, int slotId, bool move)
	{
		GetGame().GetCallqueue().Remove(TLP_CheckSeat);
		GetGame().GetCallqueue().CallLater(TLP_CheckSeat, 1, false, 0);
	}

	//! Covers captured vehicles, nested turret seats and entry paths bypassing user actions.
	protected void TLP_CheckSeat(int attempt)
	{
		IEntity user = GetControlledEntity();
		if (!Replication.IsServer() || !user || !m_TLPAccess || m_TLPAccess.GetOwner() != user)
			return;

		BaseCompartmentSlot seat = m_TLPAccess.GetCompartment();
		if (!seat || seat.GetOccupant() != user || m_TLPAccess.IsGettingOut())
			return;

		IEntity root = seat.GetOwner().GetRootParent();
		string groupName = TLP_CrewAccess.Requirement(root, seat);
		bool permitted = groupName.IsEmpty() || TLP_CrewAccess.Qualified(user, groupName);
		if (attempt == 0 && root && root.GetPrefabData())
			PrintFormat("Domination | Seat check player=%1 vehicle=%2 seat=%3 required=%4 allowed=%5 localLock=%6", GetPlayerId(), root.GetPrefabData().GetPrefabName(), seat.GetCompartmentName(true), groupName, permitted, root.FindComponent(TLP_CrewLock) != null);
		if (permitted)
			return;

		if (attempt == 0)
		{
			PrintFormat("Domination | Denied crew seat player=%1 vehicle=%2 seat=%3 required=%4", GetPlayerId(), root.GetPrefabData().GetPrefabName(), seat.GetCompartmentName(true), groupName);
			Rpc(TLP_SeatDenied, groupName);
		}
		// Owner movement is asynchronous. Verify the actual seat after the RPC.
		int delay = 150;
		if (attempt >= 4)
			delay = 500;
		if (attempt < 12)
			GetGame().GetCallqueue().CallLater(TLP_CheckSeat, delay, false, attempt + 1);
		// The engine rejects a seat transfer mid-animation. Retry as soon
		// as the seat settles without repeatedly sending movement RPCs.
		if (attempt > 0 && (m_TLPAccess.IsGettingIn() || m_TLPAccess.IsSwitchingSeatsAnim()))
			return;
		if (groupName == TLP_CrewAccess.AIR && m_TLPAccess.MoveInVehicle(root, ECompartmentType.CARGO))
			return;

		int door = seat.PickDoorIndexForPoint(user.GetOrigin());
		m_TLPAccess.AskOwnerToGetOutFromVehicle(EGetOutType.TELEPORT, door, ECloseDoorAfterActions.INVALID, false);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void TLP_SeatDenied(string groupName)
	{
		TLP_ClearRestriction();
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (!workspace)
			return;

		m_TLPRestriction = TextWidget.Cast(workspace.CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.IGNORE_CURSOR | WidgetFlags.NOFOCUS, Color.FromInt(0xFFFFCE67), 100));
		if (!m_TLPRestriction)
			return;

		m_TLPRestriction.SetFont("{EABA4FE9D014CCEF}UI/Fonts/RobotoCondensed/RobotoCondensed_Bold.fnt");
		m_TLPRestriction.SetExactFontSize(34);
		m_TLPRestriction.SetShadow(5, 0xFF000000, 1, 1, 2);
		m_TLPRestriction.SetText(TLP_CrewAccess.Reason(groupName));
		FrameSlot.SetSizeToContent(m_TLPRestriction, true);
		FrameSlot.SetAnchor(m_TLPRestriction, 0.5, 0.40);
		FrameSlot.SetAlignment(m_TLPRestriction, 0.5, 0.5);
		FrameSlot.SetPos(m_TLPRestriction, 0, 0);
		GetGame().GetCallqueue().CallLater(TLP_ClearRestriction, 4000, false);
	}

	protected void TLP_ClearRestriction()
	{
		GetGame().GetCallqueue().Remove(TLP_ClearRestriction);
		if (m_TLPRestriction)
			m_TLPRestriction.RemoveFromHierarchy();
		m_TLPRestriction = null;
	}
}
