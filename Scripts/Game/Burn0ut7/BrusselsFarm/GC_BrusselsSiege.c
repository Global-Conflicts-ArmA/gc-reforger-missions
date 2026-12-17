[BaseContainerProps()]
class GC_BrusselsDeadline : GC_MissionScript
{
	static const int DURATION = 2400;

	[Attribute("0")]
	bool m_bBefore;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		return (manager.GetPhaseElapsedSeconds() < DURATION) == m_bBefore;
	}
}

[BaseContainerProps()]
class GC_BrusselsRespawnsExhausted : GC_MissionScript
{
	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		// The first condition sample precedes the Begin siege ticket grant.
		if (manager.GetPhaseElapsedSeconds() <= 0)
			return false;

		// A wave reserves its last ticket before it finishes spawning the player.
		return manager.GC_GetFactionRespawnTickets("GC_CDF") == 0 && !manager.GC_IsRespawnWavePending();
	}
}

//! Reservations cover group members that the engine has not registered yet.
class GC_BrusselsGroup
{
	AIGroup m_Group;
	int m_iReserved;
	int m_iCreated;
	int m_iLastOrder;
	ref map<IEntity, ref GC_BrusselsProgress> m_mMembers = new map<IEntity, ref GC_BrusselsProgress>();
}

class GC_BrusselsProgress
{
	vector m_vLast;
	int m_iSince;
	bool m_bRetried;
}

[BaseContainerProps()]
class GC_BrusselsSiege : GC_MissionScript
{
	[Attribute("", UIWidgets.ResourceNamePicker, "Six-member VDV assault group", "et")]
	ResourceName m_sInfantry;
	[Attribute("", UIWidgets.ResourceNamePicker, "Patrol", "et")]
	ResourceName m_sScout;
	[Attribute("", UIWidgets.ResourceNamePicker, "Rare patrol", "et")]
	ResourceName m_sArmor;
	[Attribute("", UIWidgets.ResourceNamePicker, "Vehicle crew", "et")]
	ResourceName m_sCrew;
	[Attribute("", UIWidgets.ResourceNamePicker, "Barrage effect", "et")]
	ResourceName m_sRound;

	protected static const int FIRST_WAVE_SECONDS = 150;
	protected static const int AI_LIMIT = 100;
	protected static const int SQUAD_SIZE = 6;
	protected GC_LobbyManager m_Manager;
	protected IEntity m_Entry;
	protected vector m_vFarm;
	protected ref array<ref GC_BrusselsGroup> m_aGroups = {};
	protected int m_iSerial;
	protected int m_iWave;
	protected int m_iCommitted;
	protected int m_iNextWave;
	protected int m_iNextVehicle;
	protected int m_iRemaining;
	protected int m_iNextGroup;
	protected int m_iSector;
	protected float m_fFront;
	protected int m_iMisses;
	protected int m_iBend;
	protected int m_iRespawn;
	protected int m_iNextCheck;
	protected static const int FIRST_BARRAGE = 1200;
	protected static const int BARRAGE_SECONDS = 30;
	protected int m_iNextBarrage;
	protected int m_iRoundsLeft;
	protected int m_iClustersLeft;
	protected int m_iInCluster;
	protected float m_fSpread;
	protected int m_iNextImpact;
	protected int m_iBarrageEnd;
	protected vector m_vSector;

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		m_Entry = GetGame().GetWorld().FindEntityByName("FarmEntry");
		IEntity grounds = GetGame().GetWorld().FindEntityByName("FarmGrounds");
		if (!grounds || !m_Entry || !Replication.IsServer() || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return false;

		m_Manager = manager;
		m_vFarm = grounds.GetOrigin();
		m_iNextWave = FIRST_WAVE_SECONDS;
		m_iNextVehicle = FIRST_WAVE_SECONDS + Math.RandomIntInclusive(60, 210);
		m_iNextBarrage = FIRST_BARRAGE;
		m_iRespawn = 45;
		AnnounceRespawn();
		GetGame().GetCallqueue().Remove(Tick);
		GetGame().GetCallqueue().CallLater(Tick, 1000, true);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void AnnounceRespawn()
	{
		if (m_iRespawn < GC_BrusselsDeadline.DURATION)
			m_Manager.GC_AnnounceRespawnWave("GC_CDF", Math.Max(0, m_iRespawn - m_Manager.GetPhaseElapsedTime()));
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		if (!Replication.IsServer() || !m_Manager || m_Manager != GC_LobbyManager.GetManager() || !m_Entry
			|| m_Manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			GetGame().GetCallqueue().Remove(Tick);
			return;
		}

		int now = m_Manager.GetPhaseElapsedSeconds();
		if (now >= GC_BrusselsDeadline.DURATION)
		{
			GetGame().GetCallqueue().Remove(Tick);
			return;
		}

		if (now >= m_iRespawn)
		{
			m_iRespawn = now + 45;
			if (m_Manager.GC_GetFactionRespawnTickets("GC_CDF") > 0)
				m_Manager.GC_QueueRespawnWave({"GC_CDF"}, 0, true);
			AnnounceRespawn();
		}

		if (now >= FIRST_WAVE_SECONDS && now >= m_iNextCheck && GetGame().GetAIWorld())
		{
			m_iNextCheck = now + 5;
			UpdateWaves(now);
		}
		if (now >= FIRST_BARRAGE)
			UpdateBarrage(now);
	}

	//------------------------------------------------------------------------------------------------
	protected bool Alive(IEntity entity)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(entity);
		return character && character.GetCharacterController() && !character.GetCharacterController().IsDead();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateWaves(int now)
	{
		array<AIAgent> agents = {};
		GetGame().GetAIWorld().GetAIAgents(agents);
		int occupied;
		foreach (AIAgent agent : agents)
		{
			if (agent && Alive(agent.GetControlledEntity()) && GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(agent.GetControlledEntity()) <= 0)
				occupied++;
		}

		for (int i = m_aGroups.Count() - 1; i >= 0; i--)
		{
			GC_BrusselsGroup record = m_aGroups[i];
			if (!record.m_Group)
			{
				m_aGroups.Remove(i);
				continue;
			}
			agents.Clear();
			record.m_Group.GetAgents(agents);
			int living = 0;
			foreach (AIAgent member : agents)
			{
				if (!member)
					continue;
				IEntity unit = member.GetControlledEntity();
				if (!Alive(unit))
					continue;
				living++;
				CheckMovement(unit, record, now);
			}

			int pending = Math.Max(0, record.m_iReserved - record.m_mMembers.Count());
			if (now - record.m_iCreated >= 60)
				pending = 0;
			occupied += pending;
			if (!living && !pending)
				m_aGroups.Remove(i);
		}

		if (now >= m_iNextVehicle && occupied + 3 + m_iRemaining * SQUAD_SIZE <= AI_LIMIT)
		{
			if (Patrol(now))
			{
				occupied += 3;
				m_iNextVehicle = now + Math.RandomIntInclusive(210, 420);
			}
			else
				m_iNextVehicle = now + 30;
		}

		int capacity = (AI_LIMIT - occupied) / SQUAD_SIZE;
		// Reinforce as soon as a whole squad fits, even if earlier waves are intact.
		if (m_iRemaining == 0 && now >= m_iNextWave && capacity > 0)
			BeginWave(now, Math.Min(capacity, Math.RandomIntInclusive(4, 6)), occupied);

		if (m_iRemaining > 0 && capacity > 0 && now >= m_iNextGroup)
			SendGroup(now);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckMovement(IEntity unit, GC_BrusselsGroup record, int now)
	{
		vector pos = unit.GetOrigin();
		GC_BrusselsProgress progress = record.m_mMembers.Get(unit);
		if (!progress)
		{
			progress = new GC_BrusselsProgress();
			record.m_mMembers.Set(unit, progress);
		}

		// A stationary defender of captured ground is still participating.
		if (vector.DistanceXZ(pos, m_vFarm) < 95 || vector.DistanceXZ(pos, progress.m_vLast) > 12
			|| GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(unit) > 0)
		{
			progress.m_iSince = now;
			progress.m_vLast = pos;
			progress.m_bRetried = false;
			return;
		}

		if (now - progress.m_iSince >= 180)
		{
			SCR_EntityHelper.DeleteEntityAndChildren(unit);
		}
		else if (!progress.m_bRetried && now - progress.m_iSince >= 90)
		{
			progress.m_bRetried = true;
			if (now - record.m_iLastOrder >= 60)
			{
				GC_WaypointOrders.Apply(record.m_Group, {"FarmGate", "SweepFarm"}, true);
				record.m_iLastOrder = now;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool Deploy(GC_PrefabSpawn spawn, string groupName, vector pos, int now, int count)
	{
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]) + 0.25;
		m_Entry.SetOrigin(pos);
		vector facing = (m_vFarm - pos).VectorToAngles();
		m_Entry.SetYawPitchRoll(Vector(facing[0], 0, 0));
		if (!m_Manager.GC_SpawnFromMissionAnchor(spawn, m_Entry))
		{
			PrintFormat("Brussels Farm | Spawn failed %1 at %2", spawn.m_sPrefab, pos, level: LogLevel.WARNING);
			return false;
		}

		GC_BrusselsGroup record = new GC_BrusselsGroup();
		record.m_Group = AIGroup.Cast(GetGame().GetWorld().FindEntityByName(groupName));
		record.m_iReserved = count;
		record.m_iCreated = now;
		m_aGroups.Insert(record);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void BeginWave(int now, int count, int occupied)
	{
		m_iWave++;
		if (m_iWave == 1)
			m_iSector = Math.RandomInt(0, 6);
		else
			m_iSector = (m_iSector + Math.RandomInt(1, 6)) % 6;
		PrintFormat("Brussels Farm | Wave %1 begins at %2s, sector %3, groups %4, AI living or reserved %5/%6", m_iWave, now, m_iSector, count, occupied, AI_LIMIT);
		m_iBend = Math.RandomIntInclusive(1, 3);
		if (Math.RandomFloat01() < 0.5)
			m_iBend = -m_iBend;
		m_iRemaining = count;
		m_iCommitted = 0;
		m_iNextGroup = now;
		m_iMisses = 0;
		m_fFront = -(count - 1) * 42 + Math.RandomFloat(-20, 20);
	}

	//------------------------------------------------------------------------------------------------
	protected bool Concealed(vector pos, bool vehicle, array<IEntity> viewers)
	{
		BaseWorld world = GetGame().GetWorld();
		if (ChimeraWorldUtils.TryGetWaterSurfaceSimple(GetGame().GetWorld(), pos))
			return false;

		float height = 2.2;
		float width = 3;
		if (vehicle)
		{
			height = 3.5;
			width = 4.5;
		}

		TraceBox box = new TraceBox();
		box.Start = pos;
		box.Mins = Vector(-width, 0.1, -width);
		box.Maxs = Vector(width, height, width);
		box.Flags = TraceFlags.ENTS;
		box.LayerMask = EPhysicsLayerDefs.Projectile;
		if (world.TracePosition(box, null) < 0 || box.TraceEnt)
			return false;

		TraceParam ray = new TraceParam();
		ray.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		ray.LayerMask = EPhysicsLayerDefs.Projectile;
		ray.End = pos + vector.Up * height;
		ray.Start = m_vFarm + vector.Up * 4;
		if (world.TraceMove(ray, null) >= 1)
			return false;
		foreach (IEntity viewer : viewers)
		{
			ray.Start = viewer.GetOrigin() + vector.Up * 1.8;
			ray.Exclude = viewer;
			if (world.TraceMove(ray, null) >= 1)
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void GetViewers(array<IEntity> viewers)
	{
		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		foreach (int id : ids)
		{
			IEntity body = GC_LobbyPlayerController.ResolvePlayingCharacter(players, id);
			if (Alive(body))
				viewers.Insert(body);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SendGroup(int now)
	{
		// Keep one bearing per wave. Each squad has its own depth, frontage and approach.
		float angle = m_iSector * Math.PI2 / 6;
		vector outward = Vector(Math.Sin(angle), 0, Math.Cos(angle));
		vector side = Vector(outward[2], 0, -outward[0]);
		array<IEntity> viewers = {};
		GetViewers(viewers);
		m_iNextGroup = now + 5;
		for (int attempt; attempt < 32; attempt++)
		{
			float depth = Math.RandomFloat(505, 735);
			if (m_iMisses > 0 || attempt >= 16)
				depth = Math.RandomFloat(560, 810);
			vector pos = m_vFarm + outward * depth + side * (m_fFront + Math.RandomFloat(-6, 6));
			pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
			if (!Concealed(pos, false, viewers))
				continue;

			GC_AIGroupSpawn spawn = new GC_AIGroupSpawn();
			spawn.m_sPrefab = m_sInfantry;
			m_iSerial++;
			spawn.m_sEntityName = "FarmAssault" + m_iSerial.ToString();
			int strip = Math.Round(m_fFront / 65);
			int route = (m_iSector * 6 + 36 + strip) % 36;
			// A common turn direction keeps adjacent groups from crossing each other.
			int bend = (route + 36 + m_iBend) % 36;
			spawn.m_aWaypoints = {"Cover" + route.ToString(), "Approach" + bend.ToString(), "SweepFarm"};
			if (!Deploy(spawn, spawn.m_sEntityName, pos, now, SQUAD_SIZE))
				break;

			m_iCommitted += SQUAD_SIZE;
			m_iRemaining--;
			m_iMisses = 0;
			m_fFront += Math.RandomFloat(68, 102);
			m_iNextGroup = now + Math.RandomIntInclusive(6, 14);
			if (m_iRemaining == 0)
				m_iNextWave = now + Math.RandomIntInclusive(40, 60);
			PrintFormat("Brussels Farm | Wave %1, %2s, entry %3, cover %4, approach %5, committed %6", m_iWave, now, pos, route, bend, m_iCommitted);
			return;
		}

		// Never reveal a spawn to satisfy the timer. Try another strip on this front.
		m_iMisses++;
		if (m_iMisses >= 3)
		{
			m_fFront += 65;
			m_iMisses = 0;
			if (m_fFront > 340)
			{
				m_iRemaining = 0;
				m_iNextWave = now + 10;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool Patrol(int now)
	{
		// Village road, bridge approach, southern forest track, eastern field and southern road.
		array<vector> roads = {"5960 0 6917", "7190 0 7674", "7330 0 6030", "7700 0 7032", "6719 0 5985"};
		array<IEntity> viewers = {};
		GetViewers(viewers);
		vector pos;
		bool found;
		int start = Math.RandomInt(0, roads.Count());
		for (int i; i < roads.Count(); i++)
		{
			pos = roads[(start + i) % roads.Count()];
			pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
			if (Concealed(pos, true, viewers))
			{
				found = true;
				break;
			}
		}
		if (!found)
			return false;

		GC_SpawnCrewGroup crew = new GC_SpawnCrewGroup();
		m_iSerial++;
		crew.m_sGroupName = "FarmPatrol" + m_iSerial.ToString();
		crew.m_bPassengers = false;
		crew.m_bKeepGunnersSeated = true;
		crew.m_aCharacters = {m_sCrew, m_sCrew, m_sCrew};
		crew.m_aWaypoints = {"FarmGate", "SweepFarm"};
		crew.m_fWaypointDelay = 3;
		GC_CrewedVehicleSpawn spawn = new GC_CrewedVehicleSpawn();
		spawn.m_aCrewGroups = {crew};
		spawn.m_sPrefab = m_sScout;
		if (Math.RandomFloat01() < 0.18)
			spawn.m_sPrefab = m_sArmor;
		if (!Deploy(spawn, crew.m_sGroupName, pos, now, 3))
			return false;
		PrintFormat("Brussels Farm | Patrol at %1s, entry %2", now, pos);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void BeginBarrage(int now)
	{
		// Keep the opening effects beyond even the corners of the 270 m square AO.
		float distance = 255;
		m_fSpread = 40;
		if (m_iNextBarrage != FIRST_BARRAGE)
		{
			float duration = GC_BrusselsDeadline.DURATION - FIRST_BARRAGE;
			float progress = (now - FIRST_BARRAGE) / duration;
			distance = 140 - 96 * progress;
			m_fSpread = 30 - 18 * progress;
		}

		float angle = Math.RandomFloat(0, Math.PI2);
		m_vSector = m_vFarm + Vector(Math.Sin(angle), 0, Math.Cos(angle)) * distance;
		m_iRoundsLeft = Math.RandomIntInclusive(10, 20);
		m_iClustersLeft = Math.RandomIntInclusive((m_iRoundsLeft + 2) / 3, Math.Min(7, m_iRoundsLeft / 2));
		m_iInCluster = 0;
		m_iBarrageEnd = now + BARRAGE_SECONDS;
		m_iNextImpact = now;

		// Reserve a complete 30-second window before relief.
		int latest = GC_BrusselsDeadline.DURATION - BARRAGE_SECONDS - now;
		m_iNextBarrage = GC_BrusselsDeadline.DURATION;
		if (latest >= 300)
			m_iNextBarrage = now + Math.RandomIntInclusive(300, Math.Min(600, latest));

		PrintFormat("Brussels Farm | Barrage started at %1s, sector %2, rounds %3, clusters %4", now, m_vSector, m_iRoundsLeft, m_iClustersLeft);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateBarrage(int now)
	{
		if (now >= m_iNextBarrage)
			BeginBarrage(now);

		if (!m_iRoundsLeft || now < m_iNextImpact || now >= m_iBarrageEnd)
			return;

		if (!m_iInCluster)
		{
			// Every cluster gets two effects. Randomly choose which clusters get a third.
			m_iInCluster = 2;
			if (Math.RandomInt(0, m_iClustersLeft) < m_iRoundsLeft - 2 * m_iClustersLeft)
				m_iInCluster++;
			m_iClustersLeft--;
		}

		float angle = Math.RandomFloat(0, Math.PI2);
		float radius = m_fSpread * Math.Sqrt(Math.RandomFloat01());
		SpawnBarrageEffect(m_vSector + Vector(Math.Sin(angle), 0, Math.Cos(angle)) * radius);
		m_iRoundsLeft--;
		m_iInCluster--;

		// Reserve one tick per effect and one extra tick between clusters.
		int spare = Math.Max(0, m_iBarrageEnd - 2 - now - m_iRoundsLeft - m_iClustersLeft);
		if (m_iInCluster > 0)
			m_iNextImpact = now + 1 + Math.Min(spare, Math.RandomInt(0, 2));
		else if (m_iClustersLeft > 0)
			m_iNextImpact = now + 2 + spare / m_iClustersLeft;
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnBarrageEffect(vector target)
	{
		target[1] = GetGame().GetWorld().GetSurfaceY(target[0], target[2]);
		Resource projectile = Resource.Load(m_sRound);
		if (!projectile || !projectile.IsValid())
			return;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[3] = target + vector.Up * 100;
		SCR_Math3D.LookAt(params.Transform[3], target, vector.Up, params.Transform);
		IEntity shell = GetGame().SpawnEntityPrefab(projectile, GetGame().GetWorld(), params);
		if (!shell)
			return;
		ProjectileMoveComponent movement = ProjectileMoveComponent.Cast(shell.FindComponent(ProjectileMoveComponent));
		if (movement)
		{
			movement.Launch(-vector.Up, vector.Zero, 0.25, shell, null, null, null, null);
		}
		else
			SCR_EntityHelper.DeleteEntityAndChildren(shell);
	}
}

// The static leader-change event can outlive its original world in Workbench.
[BaseContainerProps()]
class GC_BrusselsLeaderMarker : SCR_MapMarkerEntrySquadLeader
{
	protected override void OnPlayerLeaderChanged(int groupID, int playerId)
	{
		if (m_GroupsManager && m_GroupsManager == SCR_GroupsManagerComponent.GetInstance())
			super.OnPlayerLeaderChanged(groupID, playerId);
	}
}
