//! Server-owned for one campaign. A rolled reward keeps its type until delivery.
class TLP_Chernodomi_Reward
{
	ResourceName Prefab;
	//! Player-facing vehicle name, shared by queued and delivered notifications.
	string Label;
	string Article;
	string Bay;
	float HalfWidth;
	float HalfLength;
	bool Permanent;
	bool Replacement;

	//------------------------------------------------------------------------------------------------
	void TLP_Chernodomi_Reward(ResourceName prefab, string label, string article, string bay, float halfWidth, float halfLength, bool permanent = false)
	{
		Prefab = prefab;
		Label = label;
		Article = article;
		Bay = bay;
		HalfWidth = halfWidth;
		HalfLength = halfLength;
		Permanent = permanent;
	}
}

class TLP_Chernodomi_Rewards
{
	protected static const int MHQ_DELAY = 300;
	protected static const int CHECK_INTERVAL = 15;
	protected TLP_DominationArea m_Owner;
	protected ref array<ref TLP_Chernodomi_Reward> m_aLight = {};
	protected ref array<ref TLP_Chernodomi_Reward> m_aHard = {};
	protected ref array<ref TLP_Chernodomi_Reward> m_aPending = {};
	protected ref TLP_Chernodomi_Reward m_Unlock;
	protected IEntity m_Truck;
	protected int m_iReplacement;
	protected int m_iNextCheck;

	//------------------------------------------------------------------------------------------------
	void TLP_Chernodomi_Rewards(TLP_DominationArea owner)
	{
		m_Owner = owner;
		m_aLight.Insert(new TLP_Chernodomi_Reward(
			"{2CE3925D1803A664}Prefabs/Vehicles/Wheeled/M998/M1025_Armed_BGM71_MERDC.et",
			"TOW Humvee", "A", "Light", 1.3, 2.7));
		m_aLight.Insert(new TLP_Chernodomi_Reward(
			"{D41D9CB52F3597EB}Prefabs/Vehicles/Wheeled/M998/M998_uncovered_Pintle_M2.et",
			"M2 Humvee (uncovered)", "An", "Light", 1.3, 2.7));
		m_aLight.Insert(new TLP_Chernodomi_Reward(
			"{AEA02B023BB4500A}Prefabs/Vehicles/Wheeled/M998/CRX_M1025_armed_M2HB_gunshield_GPK.et",
			"M2 Humvee (GPK)", "An", "Light", 1.3, 2.7));
		m_aHard.Insert(new TLP_Chernodomi_Reward(
			"{E59B0861ABEF1EBC}Prefabs/Vehicles/Tracked/M1A1/M1A1_MERDC.et",
			"M1A1 Abrams", "An", "Heavy", 2.1, 5.2));
		m_aHard.Insert(new TLP_Chernodomi_Reward(
			"{6EDAC82F356D1052}worlds/TheLocalPub/Domination_Chernarus/Prefabs/Vehicles/TLP_Chernodomi_MHQ_2.et",
			"MHQ 2", "An", "MHQ", 1.6, 4.7, true));
	}

	//------------------------------------------------------------------------------------------------
	//! Tier belongs to the completed side objective, independent of main AO difficulty.
	bool Award(bool hard)
	{
		if (!Replication.IsServer() || !m_Owner)
			return false;

		array<ref TLP_Chernodomi_Reward> pool = m_aLight;
		if (hard)
			pool = m_aHard;

		int pick = Math.RandomInt(0, pool.Count());
		TLP_Chernodomi_Reward reward = pool[pick];
		if (reward.Permanent)
		{
			// Reserve immediately, even if the bay is occupied when the objective completes.
			m_Unlock = reward;
			pool.Remove(pick);
		}
		if (!m_aPending.Contains(reward) && Deliver(reward))
			return true;

		m_aPending.Insert(reward);
		m_iNextCheck = CHECK_INTERVAL - 1;
		GetGame().GetCallqueue().CallLater(m_Owner.NotifyAll, 5000, false, "Side objective completed! Your " + reward.Label + " is queued for delivery.");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool HasWork()
	{
		return !m_aPending.IsEmpty() || m_Unlock != null;
	}

	//------------------------------------------------------------------------------------------------
	//! Called once per second by the side objective director. No persistent storage or second timer.
	void Tick()
	{
		if (!Replication.IsServer() || !m_Owner)
			return;

		if (m_iReplacement > 0)
		{
			m_iReplacement--;
			if (m_iReplacement == 0)
			{
				m_Unlock.Replacement = true;
				m_aPending.Insert(m_Unlock);
				m_iNextCheck = 0;
			}
		}
		else if (m_Unlock && !m_aPending.Contains(m_Unlock))
		{
			SCR_DamageManagerComponent damage;
			if (m_Truck)
				damage = SCR_DamageManagerComponent.GetDamageManager(m_Truck);
			if (!m_Truck || (damage && damage.IsDestroyed()))
			{
				m_Truck = null;
				m_iReplacement = MHQ_DELAY;
			}
		}

		if (m_aPending.IsEmpty())
			return;
		if (m_iNextCheck > 0)
		{
			m_iNextCheck--;
			return;
		}

		m_iNextCheck = CHECK_INTERVAL - 1;
		// A blocked bay must not hold up other categories. One spawn per pass.
		for (int i; i < m_aPending.Count(); i++)
		{
			TLP_Chernodomi_Reward reward = m_aPending[i];
			if (!Deliver(reward))
				continue;
			m_aPending.RemoveOrdered(i);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool Deliver(TLP_Chernodomi_Reward reward)
	{
		BaseWorld world = GetGame().GetWorld();
		string prefix = "Reward_" + reward.Bay + "_";
		for (int n = 1; n <= 64; n++)
		{
			string name = prefix + n.ToString();
			IEntity bay = world.FindEntityByName(name);
			if (!bay)
				continue;

			EntitySpawnParams params = new EntitySpawnParams();
			params.TransformMode = ETransformMode.WORLD;
			bay.GetTransform(params.Transform);
			if (!Clear(world, params.Transform, reward))
				continue;

			Resource resource = Resource.Load(reward.Prefab);
			if (!resource || !resource.IsValid())
				return false;
			IEntity vehicle = GetGame().SpawnEntityPrefab(resource, world, params);
			if (!vehicle)
				return false;

			if (reward.Permanent)
				m_Truck = vehicle;
			if (reward.Replacement)
				m_Owner.NotifyAll(reward.Label + " has respawned at your base.");
			else
				GetGame().GetCallqueue().CallLater(m_Owner.NotifyAll, 5000, false, "Side objective completed! " + reward.Article + " " + reward.Label + " has spawned at your base.");
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Sample overlapping slices along the authored heading so adjacent diagonal bays can be used.
	protected bool Clear(BaseWorld world, vector transform[4], TLP_Chernodomi_Reward reward)
	{
		if (ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, transform[3]))
			return false;

		vector right = transform[0];
		vector forward = transform[2];
		int slices = Math.Ceil(reward.HalfLength * 2);
		float step = reward.HalfLength * 2 / slices;
		float dx = Math.AbsFloat(right[0]) * reward.HalfWidth + Math.AbsFloat(forward[0]) * step * 0.5;
		float dz = Math.AbsFloat(right[2]) * reward.HalfWidth + Math.AbsFloat(forward[2]) * step * 0.5;
		TraceBox box = new TraceBox();
		box.Flags = TraceFlags.ENTS;
		box.LayerMask = EPhysicsLayerDefs.Projectile;
		box.Mins = Vector(-dx, 0.15, -dz);
		box.Maxs = Vector(dx, 3.6, dz);
		for (int i; i < slices; i++)
		{
			box.Start = transform[3] + forward * ((i + 0.5) * step - reward.HalfLength);
			if (world.TracePosition(box, null) < 0 || box.TraceEnt)
				return false;
		}
		return true;
	}
}
