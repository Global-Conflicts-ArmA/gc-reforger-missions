// A single physical monitor owns a single deployment. Losing the lens never resets it.
[ComponentEditorProps(category: "GC Missions/Wookiee School")]
class GC_WSCameraComponentClass : SCR_GadgetComponentClass {}

class GC_WSCameraComponent : SCR_GadgetComponent
{
	protected static const ResourceName FEED = "{6BF452EB00CA0003}worlds/Burn0ut7/WookieeSchool/WookieeSchool/Camera/WS_Feed.et";
	protected bool m_bPlaced;
	protected GC_WSLensComponent m_PlacedLens;
	protected IEntity m_Installer;

	protected GC_WSLensComponent m_Viewing;
	protected CameraBase m_Feed;
	protected CameraBase m_Previous;
	protected bool m_bListening;
	protected bool m_bSecondary;
	protected float m_fNextClick;

	static GC_WSCameraComponent HeldBy(IEntity character)
	{
		if (!character)
			return null;
		SCR_GadgetManagerComponent manager = SCR_GadgetManagerComponent.GetGadgetManager(character);
		if (!manager)
			return null;
		GC_WSCameraComponent device = GC_WSCameraComponent.Cast(manager.GetHeldGadgetComponent());
		if (!device || device.GetMode() != EGadgetMode.IN_HAND)
			return null;
		return device;
	}

	//------------------------------------------------------------------------------------------------
	override SCR_EUseContext GetUseMask()
	{
		return SCR_EUseContext.FROM_ACTION | SCR_EUseContext.FROM_INVENTORY;
	}

	//------------------------------------------------------------------------------------------------
	override void UpdateVisibility(EGadgetMode mode)
	{
		super.UpdateVisibility(mode);
		bool show = mode == EGadgetMode.IN_HAND || mode == EGadgetMode.ON_GROUND;
		for (IEntity model = GetOwner().GetChildren(); model; model = model.GetSibling())
		{
			if (show)
				model.SetFlags(EntityFlags.VISIBLE, true);
			else
				model.ClearFlags(EntityFlags.VISIBLE, true);
		}
	}

	override EGadgetType GetType()
	{
		return EGadgetType.SPECIALIST_ITEM;
	}

	//------------------------------------------------------------------------------------------------
	override void OnParentSlotChanged(InventoryStorageSlot oldSlot, InventoryStorageSlot newSlot)
	{
		super.OnParentSlotChanged(oldSlot, newSlot);
		GetGame().GetCallqueue().Remove(AssignQuickSlot);
		if (newSlot && !System.IsConsoleApp())
			GetGame().GetCallqueue().CallLater(AssignQuickSlot, 100);
	}

	//------------------------------------------------------------------------------------------------
	protected void AssignQuickSlot()
	{
		IEntity character = SCR_PlayerController.GetLocalControlledEntity();
		if (!character)
			return;
		SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(character.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inventory || !inventory.Contains(GetOwner()))
			return;

		SCR_CharacterInventoryStorageComponent storage = inventory.GetCharacterStorage();
		if (!storage || storage.GetEntityIndexInQuickslots(GetOwner()) >= 0)
			return;

		array<int> slots = {9, 7, 6, 5, 8};
		foreach (int index : slots)
		{
			if (!storage.GetQuickSlotItems().IsIndexValid(index) || storage.GetContainerFromQuickslot(index))
				continue;
			if (storage.StoreItemToQuickSlot(GetOwner(), index) >= 0)
			{
				if (SCR_WeaponSwitchingBaseUI.s_bOpened)
					SCR_WeaponSwitchingBaseUI.RefreshQuickSlots(index);
				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static bool CanUse(IEntity user)
	{
		return user && GC_WookieeSchoolComponent.Active() && SCR_AIDamageHandling.IsAlive(user)
			&& GC_LobbyManager.GetManager().GetLobbyPhase() == SCR_EGameModeState.GAME;
	}

	override void OnModeChanged(EGadgetMode mode, IEntity charOwner)
	{
		super.OnModeChanged(mode, charOwner);
		StopMonitor();
		if (mode != EGadgetMode.IN_HAND || !charOwner || charOwner != SCR_PlayerController.GetLocalControlledEntity())
			return;
		// Capture even a short press between monitor updates.
		GetGame().GetInputManager().AddActionListener("GC_WSCameraPrimary", EActionTrigger.DOWN, OnCameraPressed);
		m_bListening = true;
		m_bSecondary = true;
		GetGame().GetCallqueue().CallLater(UpdateMonitor, 16, true);
	}

	protected void OnCameraPressed()
	{
		ActivateAction();
	}

	protected void StopMonitor()
	{
		if (m_bListening)
			GetGame().GetInputManager().RemoveActionListener("GC_WSCameraPrimary", EActionTrigger.DOWN, OnCameraPressed);
		m_bListening = false;
		GetGame().GetCallqueue().Remove(UpdateMonitor);
		CloseFeed();
	}

	string CameraActionLabel()
	{
		GC_LobbyPlayerController pc = GC_LobbyPlayerController.Cast(GetGame().GetPlayerController());
		if (pc && pc.GC_SetupActive())
			return "Camera available after setup";
		if (m_Feed)
			return "Exit camera";
		return "Place / view camera";
	}

	override void ActivateAction()
	{
		ToggleActive(true, SCR_EUseContext.FROM_ACTION);
	}

	override void ToggleActive(bool state, SCR_EUseContext context)
	{
		IEntity user = SCR_PlayerController.GetLocalControlledEntity();
		if (!CanUse(user) || HeldBy(user) != this || GetGame().GetMenuManager().IsAnyMenuOpen() || GetGame().GetMenuManager().IsAnyDialogOpen())
			return;
		float now = user.GetWorld().GetWorldTime();
		if (now < m_fNextClick)
			return;
		m_fNextClick = now + 300;
		if (m_Feed)
		{
			CloseFeed();
			return;
		}
		GC_LobbyPlayerController pc = GC_LobbyPlayerController.Cast(GetGame().GetPlayerController());
		if (!pc)
			return;
		if (pc.GC_SetupActive())
		{
			SCR_HintManagerComponent.ShowCustomHint("Place the camera after setup.", "", 2);
			return;
		}
		vector view[4];
		user.GetWorld().GetCurrentCamera(view);
		view[2].Normalize();
		pc.GC_RequestWSCamera(this, view[2]);
	}

	protected void UpdateMonitor()
	{
		IEntity user = SCR_PlayerController.GetLocalControlledEntity();
		if (!user || HeldBy(user) != this)
		{
			StopMonitor();
			return;
		}
		if (!CanUse(user) || GetGame().GetMenuManager().IsAnyMenuOpen() || GetGame().GetMenuManager().IsAnyDialogOpen())
		{
			CloseFeed();
			m_bSecondary = true;
			return;
		}
		if (m_Feed && (!m_Viewing || !m_Viewing.Working() || GetGame().GetCameraManager().CurrentCamera() != m_Feed))
			CloseFeed();

		InputManager input = GetGame().GetInputManager();
		input.ActivateContext("GC_WSCameraControls");
		if (input.IsUsingMouseAndKeyboard())
		{
			input.ResetAction("CharacterWeaponADS");
			input.ResetAction("CharacterWeaponADSHold");
		}
		bool secondary = input.GetActionValue("GC_WSCameraSecondary") > 0.5;
		if (secondary && !m_bSecondary && m_Feed)
			CloseFeed();
		m_bSecondary = secondary;
	}

	// Authority only. First use places, subsequent uses request the original feed.
	GC_WSLensComponent UseDevice(IEntity user, vector aim, out string notice)
	{
		if (!Replication.IsServer())
			return null;
		if (!m_bPlaced)
		{
			m_PlacedLens = GC_WSLensComponent.Deploy(user, aim);
			if (!m_PlacedLens)
			{
				notice = "Aim at clear, level ground nearby.";
				return null;
			}
			m_bPlaced = true;
			m_Installer = user;
			notice = "Camera placed. Use again to view.";
			return null;
		}
		if (!m_PlacedLens || !m_PlacedLens.Working())
			notice = "Camera destroyed. Signal lost.";
		else if (user == m_Installer)
			return m_PlacedLens;
		else
			notice = "This monitor belongs to another operator.";
		return null;
	}

	void OpenFeed(GC_WSLensComponent lens)
	{
		if (!lens || !lens.Working() || !CanUse(SCR_PlayerController.GetLocalControlledEntity()))
			return;
		CloseFeed();
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		vector forward = lens.Forward();
		Math3D.AnglesToMatrix(forward.VectorToAngles(), params.Transform);
		params.Transform[3] = lens.GetOwner().GetOrigin() + forward * 0.18;
		CameraManager cameras = GetGame().GetCameraManager();
		m_Previous = cameras.CurrentCamera();
		m_Viewing = lens;
		lens.SetLocalViewer(this);
		m_Feed = CameraBase.Cast(GetGame().SpawnEntityPrefabLocal(Resource.Load(FEED), GetOwner().GetWorld(), params));
		if (!m_Feed || !m_Previous || !cameras.SetCamera(m_Feed))
			CloseFeed();
	}

	void CloseFeed()
	{
		if (m_Viewing)
			m_Viewing.SetLocalViewer(null);
		if (m_Feed)
		{
			CameraManager cameras = GetGame().GetCameraManager();
			if (cameras && cameras.CurrentCamera() == m_Feed && m_Previous)
				cameras.SetCamera(m_Previous);
			delete m_Feed;
		}
		m_Feed = null;
		m_Previous = null;
		m_Viewing = null;
	}

	override void OnDelete(IEntity owner)
	{
		GetGame().GetCallqueue().Remove(AssignQuickSlot);
		StopMonitor();
		super.OnDelete(owner);
	}
}

class GC_WSCameraHint : SCR_AvailableActionContext
{
	void Configure(string label)
	{
		m_sAction = "GC_WSCameraPrimary";
		m_sName = label;
	}
}

// The stock display advertises left-click as Unequip for every handheld gadget.
modded class SCR_AvailableActionsDisplay
{
	protected ref GC_WSCameraHint m_WSCameraHint;

	override protected int GetAvailableActions(notnull SCR_AvailableActionsConditionData data, array<ref SCR_AvailableActionContext> inActions, out array<SCR_AvailableActionContext> outActions, float timeSlice)
	{
		int count = super.GetAvailableActions(data, inActions, outActions, timeSlice);
		GC_WSCameraComponent camera = GC_WSCameraComponent.Cast(data.GetHeldGadgetComponent());
		if (!camera || !GC_WookieeSchoolComponent.Active() || !GetGame().GetInputManager().IsUsingMouseAndKeyboard()
			|| GetGame().GetMenuManager().IsAnyMenuOpen() || camera != GC_WSCameraComponent.HeldBy(SCR_PlayerController.GetLocalControlledEntity()))
			return count;

		for (int i = outActions.Count() - 1; i >= 0; i--)
		{
			if (outActions[i].GetActionName() == "GadgetCancel")
				outActions.RemoveOrdered(i);
		}
		if (!m_WSCameraHint)
			m_WSCameraHint = new GC_WSCameraHint();
		m_WSCameraHint.Configure(camera.CameraActionLabel());
		outActions.InsertAt(m_WSCameraHint, 0);
		return outActions.Count();
	}
}

modded class GC_LobbyPlayerController
{
	protected float m_fWSNextCamera;

	void GC_RequestWSCamera(GC_WSCameraComponent monitor, vector aim)
	{
		RplId id = Replication.FindItemId(monitor);
		if (Replication.IsServer())
			GC_RpcAskWSCamera(id, aim);
		else
			Rpc(GC_RpcAskWSCamera, id, aim);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void GC_RpcAskWSCamera(RplId id, vector aim)
	{
		IEntity user = GetControlledEntity();
		if (!Replication.IsServer() || !GC_WSCameraComponent.CanUse(user) || GC_SetupActive())
			return;
		GC_Slot slot = GC_LobbyManager.GetManager().GetSlotByPlayerId(GetPlayerId());
		if (!slot || slot.GetEntity() != user || !slot.GetAuthoredPrefab().GetPath().EndsWith("_Security.et"))
			return;
		GC_WSCameraComponent monitor = GC_WSCameraComponent.HeldBy(user);
		if (!monitor || Replication.FindItemId(monitor) != id)
			return;
		float now = user.GetWorld().GetWorldTime();
		if (now < m_fWSNextCamera)
			return;
		m_fWSNextCamera = now + 250;

		string notice;
		GC_WSLensComponent lens = monitor.UseDevice(user, aim, notice);
		RplId target = RplId.Invalid();
		if (lens)
			target = Replication.FindItemId(lens);
		if (GetGame().GetPlayerController() == this)
			GC_RpcDoWSCamera(id, target, notice);
		else
			Rpc(GC_RpcDoWSCamera, id, target, notice);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void GC_RpcDoWSCamera(RplId id, RplId target, string notice)
	{
		if (GetGame().GetPlayerController() != this || !GC_WSCameraComponent.CanUse(GetControlledEntity()))
			return;
		GC_WSCameraComponent monitor = GC_WSCameraComponent.HeldBy(GetControlledEntity());
		if (!monitor || Replication.FindItemId(monitor) != id)
			return;
		if (!notice.IsEmpty())
			SCR_HintManagerComponent.ShowCustomHint(notice, "", 2);
		else
			monitor.OpenFeed(GC_WSLensComponent.Cast(Replication.FindItem(target)));
	}
}

// GadgetContext maps a left mouse release to stow. The engine dispatches
// that listener before a held gadget can cancel it in a frame update.
modded class SCR_GadgetManagerComponent
{
	override void RemoveHeldGadget()
	{
		if (GC_WSCameraComponent.Cast(GetHeldGadgetComponent()) && GC_WookieeSchoolComponent.Active())
		{
			InputManager input = GetGame().GetInputManager();
			if (input && input.IsUsingMouseAndKeyboard() && input.GetActionTriggered("GadgetCancel"))
				return;
		}
		super.RemoveHeldGadget();
	}
}
