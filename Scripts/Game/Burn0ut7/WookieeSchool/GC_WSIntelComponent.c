[ComponentEditorProps(category: "GC Missions/Wookiee School")]
class GC_WSIntelComponentClass : SCR_GadgetComponentClass {}

class GC_WSIntelComponent : SCR_GadgetComponent
{
	protected float m_fPickupTime;
	protected bool m_bGripped;
	protected SCR_ChimeraCharacter m_PickupCharacter;

	//------------------------------------------------------------------------------------------------
	override void OnParentSlotChanged(InventoryStorageSlot oldSlot, InventoryStorageSlot newSlot)
	{
		super.OnParentSlotChanged(oldSlot, newSlot);
		GetGame().GetCallqueue().Remove(RetryGrip);
		ClearEventMask(GetOwner(), EntityEvent.POSTFRAME);
		m_PickupCharacter = null;
		m_bGripped = false;
		if (!newSlot || !SCR_HandSlotStorageComponent.Cast(newSlot.GetStorage()))
			return;

		m_fPickupTime = GetOwner().GetWorld().GetWorldTime();
		m_PickupCharacter = SCR_ChimeraCharacter.Cast(newSlot.GetStorage().GetOwner());
		if (m_PickupCharacter && !System.IsConsoleApp())
		{
			GetOwner().ClearFlags(EntityFlags.VISIBLE, true);
			SetEventMask(GetOwner(), EntityEvent.POSTFRAME);
		}
		if (newSlot.GetStorage().GetOwner() == SCR_PlayerController.GetLocalControlledEntity())
			GetGame().GetCallqueue().CallLater(RetryGrip, 1500);
	}

	//------------------------------------------------------------------------------------------------
	//! The hand slot calls ShowOwner before the medkit pose has aligned the handle.
	override protected void EOnPostFrame(IEntity owner, float timeSlice)
	{
		if (!m_PickupCharacter)
		{
			ClearEventMask(owner, EntityEvent.POSTFRAME);
			return;
		}
		CharacterControllerComponent controller = m_PickupCharacter.GetCharacterController();
		if (controller && controller.GetAttachedGadgetAtLeftHandSlot() == owner)
		{
			vector grip = owner.CoordToParent("0 0.241 0.006");
			vector finger = GC_WSLensComponent.GetPoint(m_PickupCharacter, "LeftHandMiddle2");
			if (vector.Distance(grip, finger) < 0.06 || owner.GetWorld().GetWorldTime() - m_fPickupTime > 3000)
			{
				owner.SetFlags(EntityFlags.VISIBLE, true);
				ClearEventMask(owner, EntityEvent.POSTFRAME);
				return;
			}
		}
		owner.ClearFlags(EntityFlags.VISIBLE, true);
	}

	//------------------------------------------------------------------------------------------------
	//! The owning player runs the pickup gesture. Recover once if it missed the equip event.
	protected void RetryGrip()
	{
		SCR_ChimeraCharacter carrier = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());
		if (!carrier || !GC_WookieeSchoolComponent.Active())
			return;
		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(carrier.GetCharacterController());
		if (!controller || controller.IsDead() || controller.IsUnconscious() || controller.IsWeaponADS()
			|| controller.GetWeaponADSInput() || controller.GetItemInHandSlot() != GetOwner()
			|| controller.GetAttachedGadgetAtLeftHandSlot() == GetOwner())
			return;
		SCR_GadgetManagerComponent gadgets = SCR_GadgetManagerComponent.GetGadgetManager(carrier);
		if (gadgets)
			gadgets.SetGadgetMode(GetOwner(), EGadgetMode.IN_HAND);
	}

	//------------------------------------------------------------------------------------------------
	//! Called by the authoritative match. Slot membership alone can include a hidden gadget.
	bool CheckGrip(SCR_CharacterControllerComponent controller)
	{
		if (controller.GetItemInHandSlot() != GetOwner())
			return false;
		bool aiming = controller.IsWeaponADS() || controller.GetWeaponADSInput();
		if (!aiming && controller.GetAttachedGadgetAtLeftHandSlot() == GetOwner())
		{
			m_bGripped = true;
			return true;
		}

		// Allow the initial pickup and replication to finish, never a later holster.
		if (!aiming && !m_bGripped && GetOwner().GetWorld().GetWorldTime() - m_fPickupTime < 4000)
			return false;

		InventoryStorageManagerComponent inventory = controller.GetInventoryStorageManager();
		SCR_HandSlotStorageComponent hand = SCR_HandSlotStorageComponent.Cast(controller.GetOwner().FindComponent(SCR_HandSlotStorageComponent));
		if (inventory && hand)
			inventory.TryRemoveItemFromStorage(GetOwner(), hand);
		return false;
	}
}
