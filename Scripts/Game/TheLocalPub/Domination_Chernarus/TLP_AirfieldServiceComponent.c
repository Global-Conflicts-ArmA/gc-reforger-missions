//! Keep the ammo box's resource and rearm components without mirroring its arsenal into the trunk.
[BaseContainerProps()]
class TLP_ServiceBoxStorage : SCR_BaseLinkedStorageLogic
{
	protected override void DelayedInit(SCR_UniversalInventoryStorageComponent inventoryStorage)
	{
		// This service box has no linked inventory.
	}
}

[ComponentEditorProps(category: "GameScripted/Domination")]
class TLP_AirfieldServiceComponentClass : ScriptComponentClass
{
}

//! Each spawner replacement gets its own server timer. No world search for trucks.
class TLP_AirfieldServiceComponent : ScriptComponent
{
	protected static const int REFILL_MS = 300000;
	protected static const float BASE_RADIUS = 1150;
	protected static const float SUPPLY_RANGE_M = 1.0;
	protected static const int CARGO_TANK = 10;

	[Attribute("0", UIWidgets.CheckBox, "Refill the M923A1 cargo tank instead of supplies")]
	protected bool m_bTanker;

	protected IEntity m_Core;
	protected bool m_bStarted;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (SCR_Global.IsEditMode() || !Replication.IsServer())
			return;

		// Wait for the stock truck's slotted tank or supply box to finish initialising.
		GetGame().GetCallqueue().CallLater(StartService, 1000, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartService()
	{
		IEntity truck = GetOwner();
		if (!truck || !Replication.IsServer())
			return;

		ConfigureSupplyRange(truck);

		// Disable catalogues on the service boxes independently of the trunk UI.
		SlotManagerComponent manager = SlotManagerComponent.Cast(truck.FindComponent(SlotManagerComponent));
		int disabled = 0;
		if (manager)
		{
			array<EntitySlotInfo> slots = {};
			manager.GetSlotInfos(slots);
			foreach (EntitySlotInfo slot : slots)
			{
				IEntity part = slot.GetAttachedEntity();
				if (!part)
					continue;

				SCR_ArsenalComponent arsenal = SCR_ArsenalComponent.Cast(part.FindComponent(SCR_ArsenalComponent));
				if (!arsenal)
					continue;

				arsenal.SetArsenalEnabled(false);
				if (!arsenal.IsArsenalEnabled())
					disabled++;
			}
		}

		PrintFormat("Domination | Service %1 disabled arsenals=%2", truck.GetPrefabData().GetPrefabName(), disabled);
		Refill();
	}

	//------------------------------------------------------------------------------------------------
	protected void ConfigureSupplyRange(IEntity truck)
	{
		// Only the default supply lookup. Transfers and service actions have separate ranges.
		SCR_ResourceComponent resources = SCR_ResourceComponent.FindResourceComponent(truck);
		SCR_ResourceConsumer consumer;
		if (!resources || !resources.GetConsumer(EResourceGeneratorID.DEFAULT, EResourceType.SUPPLIES, consumer) || !consumer)
		{
			PrintFormat("Domination | Service missing supply consumer on %1", truck.GetPrefabData().GetPrefabName(), level: LogLevel.WARNING);
			return;
		}

		if (consumer.SetResourceRange(SUPPLY_RANGE_M))
			GetGame().GetResourceGrid().UpdateInteractor(consumer);

		PrintFormat("Domination | Service %1 supply range=%2 m", truck.GetPrefabData().GetPrefabName(), consumer.GetResourceRange());
	}

	//------------------------------------------------------------------------------------------------
	protected bool FillFuel(IEntity truck)
	{
		array<SCR_FuelManagerComponent> managers = {};
		SCR_FuelManagerComponent.GetAllFuelManagers(truck, managers);
		foreach (SCR_FuelManagerComponent manager : managers)
		{
			array<SCR_FuelNode> nodes = {};
			manager.GetScriptedFuelNodesList(nodes);
			foreach (SCR_FuelNode node : nodes)
			{
				if (!node || node.GetFuelTankID() != CARGO_TANK || !node.CanProvideFuel())
					continue;

				float previous = node.GetFuel();
				float capacity = node.GetMaxFuel();
				if (previous < capacity)
					node.SetFuel(capacity);
				if (!m_bStarted || previous < capacity)
					PrintFormat("Domination | Service tanker cargo %1 -> %2/%3 L", previous, node.GetFuel(), capacity);
				return true;
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool FillSupplies(IEntity truck)
	{
		// The attached service box has both inventory storage and a supply container.
		SCR_ResourceComponent resources = SCR_ResourceComponent.FindResourceComponent(truck);
		SCR_ResourceContainer cargo;
		if (!resources || !resources.GetContainer(EResourceType.SUPPLIES, cargo) || !cargo)
			return false;

		float previous = cargo.GetResourceValue();
		float capacity = cargo.GetMaxResourceValue();
		if (previous < capacity)
			cargo.SetResourceValue(capacity);
		if (!m_bStarted || previous < capacity)
			PrintFormat("Domination | Service %1 supplies %2 -> %3/%4 enabled=%5", truck.GetPrefabData().GetPrefabName(), previous, cargo.GetResourceValue(), capacity, resources.IsResourceTypeEnabled(EResourceType.SUPPLIES));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Refill()
	{
		IEntity truck = GetOwner();
		if (!truck || !Replication.IsServer())
			return;
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(truck);
		if (damage && damage.IsDestroyed())
			return;

		if (!m_Core)
			m_Core = truck.GetWorld().FindEntityByName("Blufor_Airfield_core");
		if (m_Core && vector.DistanceXZ(truck.GetOrigin(), m_Core.GetOrigin()) <= BASE_RADIUS)
		{
			bool found;
			if (m_bTanker)
				found = FillFuel(truck);
			else
				found = FillSupplies(truck);
			if (!found)
				PrintFormat("Domination | Service cargo unavailable on %1", truck.GetPrefabData().GetPrefabName(), level: LogLevel.WARNING);
			else
				m_bStarted = true;
		}
		GetGame().GetCallqueue().CallLater(Refill, REFILL_MS, false);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (!SCR_Global.IsEditMode() && Replication.IsServer())
		{
			GetGame().GetCallqueue().Remove(StartService);
			GetGame().GetCallqueue().Remove(Refill);
		}
		super.OnDelete(owner);
	}
}
