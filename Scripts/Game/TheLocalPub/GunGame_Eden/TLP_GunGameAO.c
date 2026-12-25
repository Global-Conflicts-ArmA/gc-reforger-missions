//! Bind only the Gun Game instance. Ordinary lobby limits register through their game mode.
modded class GC_AOLimitEntity
{
	//------------------------------------------------------------------------------------------------
	bool TLP_BindGunGame(TLP_GunGameAO system, array<vector> points)
	{
		if (!Replication.IsServer() || !system || (m_System && m_System != system))
			return false;

		m_System = system;
		return SetBehavior(GC_EAOBehavior.SOFT_KILL, TLP_GunGameAO.GRACE_SECONDS, 0) && SetPolygon(points, false, "") && SetEnabled(true);
	}
}

//! Use GC's per-character enrollment, grace clocks and expiry with Gun Game's own scheduler and HUD.
class TLP_GunGameAO : GC_AOLimitSystem
{
	static const int GRACE_SECONDS = 5;
	static const int WALL_RANGE_METRES = 10;
	static const int SEGMENTS = 60;

	protected GC_AOLimitEntity m_Limit;

	//------------------------------------------------------------------------------------------------
	override bool Register(GC_AOLimitEntity limit)
	{
		if (!Replication.IsServer() || limit != m_Limit)
			return false;

		if (!m_aLimits.Contains(limit))
			m_aLimits.Insert(limit);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void SendWarning(int playerId, IEntity character, float seconds, string warningText = "RETURN TO AO")
	{
		// Publish the GC deadline with the other player HUD fields.
	}

	//------------------------------------------------------------------------------------------------
	bool MoveTo(vector center, float radius)
	{
		ClearPlayers();
		if (!m_Limit)
		{
			EntitySpawnParams params = new EntitySpawnParams();
			params.TransformMode = ETransformMode.WORLD;
			params.Transform[3] = center;
			Resource prefab = Resource.Load("{8F470B543A20D944}Prefabs/Logic/Mission/AOLimit.et");
			if (!prefab || !prefab.IsValid())
				return false;

			m_Limit = GC_AOLimitEntity.Cast(GetGame().SpawnEntityPrefab(prefab, GetGame().GetWorld(), params));
		}

		if (!m_Limit)
			return false;

		m_Limit.SetOrigin(center);
		array<vector> points = {};
		for (int i = 0; i < SEGMENTS; i++)
		{
			float angle = 2 * Math.PI * i / SEGMENTS;
			points.Insert(center + Vector(Math.Cos(angle), 0, Math.Sin(angle)) * radius);
		}

		if (!m_Limit.TLP_BindGunGame(this, points))
			return false;

		GC_BoundaryWallComponent wall = GC_BoundaryWallComponent.Cast(m_Limit.FindComponent(GC_BoundaryWallComponent));
		if (wall)
			wall.TLP_SetPerimeter(points);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	void Enroll(IEntity actor)
	{
		if (m_Limit)
			m_Limit.ObserveCharacter(actor, null);
	}

	//------------------------------------------------------------------------------------------------
	int Deadline(int id, IEntity actor, int now)
	{
		Enroll(actor);
		GC_AOPlayerState state = EvaluatePlayer(id, actor, null, now * 0.001);
		m_mPlayers.Set(id, state);
		if (state.m_Selected)
			return Math.Round(state.m_fDeadline * 1000);

		return 0;
	}
}

//! Gun Game has no lobby controller. Use the prefab's clipped, distance-faded mesh locally.
modded class GC_BoundaryWallComponent
{
	protected TLP_GunGameDisplayComponent m_TLPDisplay;

	void TLP_SetPerimeter(array<vector> points)
	{
		Configure(true, TLP_GunGameAO.WALL_RANGE_METRES, 3, 0x80FF1010);
		// Configure refreshes lobby geometry. Publish the mission polygon afterwards.
		m_aPolygon.Copy(points);
		Replication.BumpMe();
	}

	override protected void Initialize()
	{
		super.Initialize();
		if (System.IsConsoleApp() || SCR_Global.IsEditMode() || !GetGame().GetGameMode() || !GC_AOLimitEntity.Cast(GetOwner()))
			return;

		m_TLPDisplay = TLP_GunGameDisplayComponent.Cast(GetGame().GetGameMode().FindComponent(TLP_GunGameDisplayComponent));
		if (m_TLPDisplay)
			SetEventMask(GetOwner(), EntityEvent.FRAME);
	}

	override void EOnFrame(IEntity owner, float timeSlice)
	{
		if (!m_TLPDisplay)
		{
			super.EOnFrame(owner, timeSlice);
			return;
		}

		m_fVisualElapsed += timeSlice;
		if (m_fVisualElapsed < 0.033)
			return;

		m_fVisualElapsed = 0;
		PlayerController pc = GetGame().GetPlayerController();
		IEntity body;
		if (pc)
			body = pc.GetControlledEntity();

		if (!m_bEnabled || !m_TLPDisplay.TLP_Live() || !body || !SCR_AIDamageHandling.IsAlive(body) || m_aPolygon.Count() < 3)
		{
			if (m_Wall)
				ClearMesh();
			return;
		}

		vector pos = body.GetOrigin();
		vector camera[4];
		owner.GetWorld().GetCurrentCamera(camera);
		pos[1] = camera[3][1];
		if (m_bPositionValid && vector.DistanceSq(pos, m_vLastVisualPosition) < 0.0025)
			return;

		vector flat = pos;
		flat[1] = 0;
		float nearest = m_fRange * m_fRange;
		for (int i; i < m_aPolygon.Count(); i++)
		{
			vector a = m_aPolygon[i];
			vector b = m_aPolygon[(i + 1) % m_aPolygon.Count()];
			a[1] = 0;
			b[1] = 0;
			nearest = Math.Min(nearest, Math3D.PointLineSegmentDistanceSqr(flat, a, b));
		}

		if (nearest >= m_fRange * m_fRange)
		{
			if (m_Wall)
				m_Wall.ClearFlags(EntityFlags.VISIBLE);
			m_bPositionValid = false;
			return;
		}

		if (m_bFailed || (!m_Wall && !CreateWall(m_aPolygon)))
			return;

		if (UpdateWallMesh(pos, m_aPolygon))
			m_Wall.SetFlags(EntityFlags.VISIBLE);
		else
			m_Wall.ClearFlags(EntityFlags.VISIBLE);
	}
}
