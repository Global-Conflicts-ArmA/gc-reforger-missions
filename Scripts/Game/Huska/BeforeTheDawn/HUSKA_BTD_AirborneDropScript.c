//! Before the Dawn (June 6, 1944 — Belleau Wood NE Sector: Fort Douay & Buire Village, 101st Airborne):
//! - Suppresses Squad Leader BFT map markers via custom SCR_MapMarkerEntrySquadLeader subclass
//! - Live random 4-sided high-altitude static-line parachute drop surrounding Fort Douay & Buire Village
//! - Full parachute landing damage immunity + auto-removal of chute pack + full heal (incl. ACE Medical) on touchdown
//! - Strict radio enforcement (only the 4 RTOs carry radios; RTOs unpack AN/PRC-77 manpack on landing)
//! - 5 soft conical volumetric-particle sweeping AA sky searchlights + dynamic spotlight & lens flare
//! - Close-in Douglas C-47 Skytrain armada directly over all 4 drop zones + player drops, with up to 3 C-47s
//!   struck by AA flak mid-air and spiraling down in flames to fiery ground crashes!
//! - Wide spread-out D-Day AA flak barrage across the entire pre-dawn sky + German illum flares
//! - Live RED -> BLUE map circle flip as Fort Douay and Buire Village are seized to secure the advance into Epaux-Bezu

//------------------------------------------------------------------------------------------------
//! Disables Squad Leader BFT markers on the map for Before the Dawn only (attached via mission marker config).
[BaseContainerProps()]
class HUSKA_BTD_NoBFTMarker : SCR_MapMarkerEntrySquadLeader
{
	//------------------------------------------------------------------------------------------------
	override protected void OnPlayerLeaderChanged(int groupID, int playerId)
	{
		// Intentionally empty: no blue-force tracker markers on 1944 paper maps.
	}

	//------------------------------------------------------------------------------------------------
	override void RegisterMarker(SCR_MapMarkerSquadLeader marker, SCR_AIGroup group)
	{
		// Intentionally empty: no blue-force tracker markers on 1944 paper maps.
	}
}

//------------------------------------------------------------------------------------------------
//! Extinguishes the 70 baked-in Belleau Wood terrain Campfire_burning.et entities on Fort Douay's
//! ramparts & roof on both server and clients without touching C-47 crash fires or terrain files.
[ComponentEditorProps(category: "GameScripted/BeforeTheDawn", description: "Extinguishes baked-in Belleau Wood terrain fires at Fort Douay")]
class HUSKA_BTD_FortFireCleanupComponentClass : ScriptComponentClass
{
}

class HUSKA_BTD_FortFireCleanupComponent : ScriptComponent
{
	protected static const vector FORT_DOUAY_CENTER = "8546 230 7701";
	protected static const float  FORT_DOUAY_RADIUS = 260.0;

	protected ref array<IEntity> m_aFiresToDelete = {};

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (!GetGame().InPlayMode())
			return;

		GetGame().GetCallqueue().CallLater(ExtinguishFortDouayFires, 250, false);
		GetGame().GetCallqueue().CallLater(ExtinguishFortDouayFires, 2000, false);
	}

	//------------------------------------------------------------------------------------------------
	protected bool CollectFortFireCallback(IEntity ent)
	{
		ParticleEffectEntity ptc = ParticleEffectEntity.Cast(ent);
		if (!ptc)
			return true;

		EntityPrefabData pdata = ptc.GetPrefabData();
		if (pdata && pdata.GetPrefabName().Contains("Campfire_burning"))
			m_aFiresToDelete.Insert(ptc);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void ExtinguishFortDouayFires()
	{
		IEntity owner = GetOwner();
		if (!owner)
			return;

		BaseWorld world = owner.GetWorld();
		if (!world)
			return;

		m_aFiresToDelete.Clear();
		world.QueryEntitiesBySphere(FORT_DOUAY_CENTER, FORT_DOUAY_RADIUS, CollectFortFireCallback, null, EQueryEntitiesFlags.ALL);

		int removed = 0;
		foreach (IEntity ent : m_aFiresToDelete)
		{
			if (!ent || ent.IsDeleted())
				continue;

			ParticleEffectEntity ptc = ParticleEffectEntity.Cast(ent);
			if (ptc)
				ptc.Stop();

			SCR_EntityHelper.DeleteEntityAndChildren(ent);
			removed++;
		}
		m_aFiresToDelete.Clear();

		if (removed > 0)
			PrintFormat("HUSKA_BTD | Extinguished %1 baked-in Belleau Wood terrain fires at Fort Douay", removed);
	}
}

//------------------------------------------------------------------------------------------------
//! Pure visual client-side WW2 German AA flak tracer streak (zero damage, zero suppression, zero network cost).
//! Uses Tracer_red.xob / Tracer_yellow.xob (+Z forward, trailing tail along -Z) climbing in a subtle ballistic arc.
[ComponentEditorProps(category: "GameScripted/BeforeTheDawn", description: "Visual WW2 AA flak tracer streak")]
class HUSKA_BTD_AATracerComponentClass : ScriptComponentClass
{
}

class HUSKA_BTD_AATracerComponent : ScriptComponent
{
	protected vector m_vPos;
	protected vector m_vVel;
	protected float m_fElapsed;
	protected float m_fLifetime;
	protected bool m_bActive;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (System.IsConsoleApp())
			return;
		SetEventMask(owner, EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	void Launch(vector startPos, vector velocity, float lifetimeSec)
	{
		m_vPos = startPos;
		m_vVel = velocity;
		m_fElapsed = 0.0;
		m_fLifetime = lifetimeSec;
		m_bActive = true;
		ApplyTransform(GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		if (!m_bActive || !owner || !GetGame().InPlayMode())
			return;

		m_fElapsed += timeSlice;
		if (m_fElapsed >= m_fLifetime)
		{
			m_bActive = false;
			SCR_EntityHelper.DeleteEntityAndChildren(owner);
			return;
		}

		// Mild ballistic gravity curve so tracer streams arch authentically across the night sky.
		m_vVel[1] = m_vVel[1] - 9.81 * timeSlice;
		m_vPos = m_vPos + m_vVel * timeSlice;
		ApplyTransform(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyTransform(IEntity owner)
	{
		if (!owner)
			return;

		vector fwd = m_vVel.Normalized();
		vector upRef = "0 1 0";
		if (Math.AbsFloat(vector.Dot(fwd, upRef)) > 0.98)
			upRef = "1 0 0";
		vector right = (upRef * fwd).Normalized();
		vector up = (fwd * right).Normalized();

		vector tm[4];
		tm[0] = right;
		tm[1] = up;
		tm[2] = fwd;
		tm[3] = m_vPos;
		owner.SetWorldTransform(tm);
		owner.SetScale(4.0);
	}
}

//------------------------------------------------------------------------------------------------
//! Sweeping German anti-aircraft sky searchlight component.
//! Combines a dynamic spotlight with a smooth conical additive ParticleEffectEntity light beam
//! (local +Y aligned to aim, LocalTransform=1) visible across the entire 04:30 pre-dawn sky with zero banding.
[ComponentEditorProps(category: "GameScripted/BeforeTheDawn", description: "Visible long-range WW2 AA sky searchlight")]
class HUSKA_BTD_SkySearchlightComponentClass : ScriptComponentClass
{
}

class HUSKA_BTD_SkySearchlightComponent : ScriptComponent
{
	protected static const ResourceName PREFAB_BEAM_PTC     = "{6E824B7D19443002}worlds/Huska/BeforeTheDawn/Prefabs/BTD_SearchlightBeam.et";
	protected static const ResourceName PREFAB_TRACER_RED   = "{6E824B7D1944300B}worlds/Huska/BeforeTheDawn/Prefabs/BTD_AATracer_Red.et";
	protected static const ResourceName PREFAB_TRACER_YEL   = "{6E824B7D1944300C}worlds/Huska/BeforeTheDawn/Prefabs/BTD_AATracer_Yellow.et";

	[Attribute("0", UIWidgets.Slider, "Center yaw bearing in degrees", "-180 180 1")]
	protected float m_fSweepCenterYaw;

	[Attribute("135", UIWidgets.Slider, "Half-arc yaw sweep in degrees", "15 180 1")]
	protected float m_fSweepArcYaw;

	[Attribute("0.22", UIWidgets.Slider, "Yaw oscillation speed (rad/s)", "0.05 1.5 0.01")]
	protected float m_fSweepSpeedYaw;

	[Attribute("44", UIWidgets.Slider, "Minimum elevation angle above horizon (deg)", "25 80 1")]
	protected float m_fMinPitchDeg;

	[Attribute("82", UIWidgets.Slider, "Maximum elevation angle above horizon (deg)", "35 88 1")]
	protected float m_fMaxPitchDeg;

	[Attribute("0.14", UIWidgets.Slider, "Elevation oscillation speed (rad/s)", "0.05 1.0 0.01")]
	protected float m_fSweepSpeedPitch;

	[Attribute("0", UIWidgets.Slider, "Phase offset in radians", "0 6.28 0.1")]
	protected float m_fPhaseOffset;

	[Attribute("960", UIWidgets.Slider, "Visible searchlight beam length (meters)", "200 2500 50")]
	protected float m_fBeamLength;

	protected LightEntity m_Light;
	protected ParticleEffectEntity m_BeamEffect;
	protected vector m_vOrigin;
	protected float m_fGameElapsed;
	protected float m_fShutoffAtGameTime = -1.0;
	protected float m_fNextLandCheck;
	protected bool m_bShutoffDone;

	// Local visual AA flak tracer bursts (Flakvierling 20mm/37mm cadence climbing into the night sky).
	protected float m_fNextTracerBurstTime;
	protected float m_fNextTracerShotTime;
	protected int m_iBurstRoundsLeft;
	protected float m_fBurstYawDeg;
	protected float m_fBurstElevDeg;
	protected float m_fBurstYawDrift;
	protected bool m_bBurstYellow;
	protected vector m_vBatteryOffset;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (System.IsConsoleApp())
			return;

		SetEventMask(owner, EntityEvent.INIT | EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		m_Light = LightEntity.Cast(owner);
		m_vOrigin = owner.GetOrigin();
		m_fGameElapsed = 0.0;
		m_fShutoffAtGameTime = -1.0;
		m_fNextLandCheck = 75.0;
		m_bShutoffDone = false;
		m_fNextTracerBurstTime = Math.RandomFloat(0.6, 3.2);
		m_fNextTracerShotTime = 0.0;
		m_iBurstRoundsLeft = 0;
		// Offset the paired AA gun pit ~14m beside the searchlight so tracer streams rise near (not inside) the beam lens.
		float offAng = m_fPhaseOffset * 1.9;
		m_vBatteryOffset = Vector(Math.Cos(offAng) * 14.0, 2.0, Math.Sin(offAng) * 14.0);
		SpawnLocalBeams(owner);
		ApplySkyAim(owner, 0.0);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (m_BeamEffect && !m_BeamEffect.IsDeleted())
			SCR_EntityHelper.DeleteEntityAndChildren(m_BeamEffect);
		m_BeamEffect = null;
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnLocalBeams(IEntity owner)
	{
		if (System.IsConsoleApp() || !owner)
			return;

		BaseWorld world = owner.GetWorld();
		if (!world)
			return;

		EntitySpawnParams sp = new EntitySpawnParams();
		sp.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(sp.Transform);
		sp.Transform[3] = m_vOrigin;

		if (!m_BeamEffect)
		{
			Resource resBeam = Resource.Load(PREFAB_BEAM_PTC);
			if (resBeam && resBeam.IsValid())
			{
				IEntity ent = GetGame().SpawnEntityPrefabLocal(resBeam, world, sp);
				m_BeamEffect = ParticleEffectEntity.Cast(ent);
				if (m_BeamEffect)
					m_BeamEffect.Play();
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasAnyUSParatrooperLanded(BaseWorld world)
	{
		PlayerManager players = GetGame().GetPlayerManager();
		if (!players || !world)
			return false;

		array<int> ids = {};
		players.GetPlayers(ids);
		foreach (int pid : ids)
		{
			SCR_ChimeraCharacter ch = GC_LobbyPlayerController.ResolvePlayingCharacter(players, pid);
			if (!ch || ch.GetFactionKey() != "US")
				continue;

			vector pos = ch.GetOrigin();
			float agl = pos[1] - world.GetSurfaceY(pos[0], pos[2]);
			CharacterControllerComponent ctrl = ch.GetCharacterController();
			if (agl <= 6.0 && (!ctrl || !ctrl.IsFalling()))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		if (m_bShutoffDone || !GetGame().InPlayMode())
			return;

		BaseWorld world = owner.GetWorld();
		if (!world)
			return;

		// Auto-delete searchlights & beams 5 minutes (300s) after US paratroopers touch down.
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (manager && manager.GetLobbyPhase() == SCR_EGameModeState.GAME)
		{
			m_fGameElapsed += timeSlice;

			// Fire sweeping German AA flak tracer bursts during the drop & flak window (stops ~35-55s after C-47s depart).
			if (m_fGameElapsed <= 130.0)
				TickLocalAATracerBursts(world);

			if (m_fShutoffAtGameTime < 0.0 && m_fGameElapsed >= m_fNextLandCheck)
			{
				m_fNextLandCheck = m_fGameElapsed + 2.0;
				if (HasAnyUSParatrooperLanded(world) || m_fGameElapsed >= 115.0)
					m_fShutoffAtGameTime = m_fGameElapsed + 300.0;
			}

			if (m_fShutoffAtGameTime > 0.0 && m_fGameElapsed >= m_fShutoffAtGameTime)
			{
				m_bShutoffDone = true;
				if (m_BeamEffect && !m_BeamEffect.IsDeleted())
					SCR_EntityHelper.DeleteEntityAndChildren(m_BeamEffect);
				m_BeamEffect = null;
				if (m_Light)
					m_Light.SetEnabled(false);
				SCR_EntityHelper.DeleteEntityAndChildren(owner);
				return;
			}
		}

		float t = world.GetWorldTime() * 0.001;
		ApplySkyAim(owner, t);
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplySkyAim(IEntity owner, float t)
	{
		// Organic Lissajous sky-hunting search pattern.
		float yawDeg = m_fSweepCenterYaw + Math.Sin(t * m_fSweepSpeedYaw + m_fPhaseOffset) * m_fSweepArcYaw
			+ Math.Sin(t * (m_fSweepSpeedYaw * 0.43) + m_fPhaseOffset * 1.7) * 24.0;

		float midElev = (m_fMinPitchDeg + m_fMaxPitchDeg) * 0.5;
		float ampElev = (m_fMaxPitchDeg - m_fMinPitchDeg) * 0.5;
		float elevDeg = midElev + Math.Sin(t * m_fSweepSpeedPitch + m_fPhaseOffset * 1.37) * ampElev;
		elevDeg = Math.Clamp(elevDeg, m_fMinPitchDeg, m_fMaxPitchDeg);

		float yawRad = yawDeg * Math.DEG2RAD;
		float elevRad = elevDeg * Math.DEG2RAD;

		float cosE = Math.Cos(elevRad);
		float sinE = Math.Sin(elevRad);
		float sinY = Math.Sin(yawRad);
		float cosY = Math.Cos(yawRad);

		vector fwd = Vector(cosE * sinY, sinE, cosE * cosY);
		vector right = Vector(cosY, 0.0, -sinY);
		vector up = Vector(-sinE * sinY, cosE, -sinE * cosY);

		vector tm[4];
		tm[0] = right;
		tm[1] = up;
		tm[2] = fwd;
		tm[3] = m_vOrigin;
		owner.SetWorldTransform(tm);

		if (m_Light)
			m_Light.SetLightDirection(fwd);

		// Enfusion PTC ConeAngle emits along local +Y -> pure right-handed rotation (right, fwd, -up) with scale 1.0!
		if (m_BeamEffect && !m_BeamEffect.IsDeleted())
		{
			vector beamMat[4];
			beamMat[0] = right;
			beamMat[1] = fwd;
			beamMat[2] = -up;
			beamMat[3] = m_vOrigin;
			m_BeamEffect.SetWorldTransform(beamMat);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Fires rapid 5-8 round Flakvierling 20mm/37mm visual tracer streams upward into the pre-dawn sky.
	protected void TickLocalAATracerBursts(BaseWorld world)
	{
		if (System.IsConsoleApp() || !world)
			return;

		if (m_iBurstRoundsLeft <= 0)
		{
			if (m_fGameElapsed < m_fNextTracerBurstTime)
				return;

			m_iBurstRoundsLeft = Math.RandomInt(5, 9);
			m_fBurstYawDeg = Math.RandomFloat(0.0, 360.0);
			m_fBurstElevDeg = Math.RandomFloat(40.0, 78.0);
			m_fBurstYawDrift = Math.RandomFloat(-3.2, 3.2);
			m_bBurstYellow = (Math.RandomFloat01() < 0.35);
			m_fNextTracerShotTime = m_fGameElapsed;
		}

		if (m_fGameElapsed < m_fNextTracerShotTime)
			return;

		m_iBurstRoundsLeft--;
		m_fNextTracerShotTime = m_fGameElapsed + Math.RandomFloat(0.095, 0.14);
		if (m_iBurstRoundsLeft <= 0)
			m_fNextTracerBurstTime = m_fGameElapsed + Math.RandomFloat(1.8, 4.4);

		// Walk gun aim slightly across the sky during the burst with natural AA dispersion.
		m_fBurstYawDeg += m_fBurstYawDrift;
		float yawRad = (m_fBurstYawDeg + Math.RandomFloat(-1.4, 1.4)) * Math.DEG2RAD;
		float elevRad = Math.Clamp(m_fBurstElevDeg + Math.RandomFloat(-1.4, 1.4), 36.0, 84.0) * Math.DEG2RAD;

		float cosE = Math.Cos(elevRad);
		vector dir = Vector(cosE * Math.Sin(yawRad), Math.Sin(elevRad), cosE * Math.Cos(yawRad));
		float speed = Math.RandomFloat(270.0, 345.0);
		float life = Math.RandomFloat(2.8, 4.0);

		ResourceName prefab = PREFAB_TRACER_RED;
		if (m_bBurstYellow)
			prefab = PREFAB_TRACER_YEL;

		Resource res = Resource.Load(prefab);
		if (!res || !res.IsValid())
			return;

		vector startPos = m_vOrigin + m_vBatteryOffset;
		EntitySpawnParams sp = new EntitySpawnParams();
		sp.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(sp.Transform);
		sp.Transform[3] = startPos;

		IEntity ent = GetGame().SpawnEntityPrefabLocal(res, world, sp);
		if (!ent)
			return;

		HUSKA_BTD_AATracerComponent tr = HUSKA_BTD_AATracerComponent.Cast(ent.FindComponent(HUSKA_BTD_AATracerComponent));
		if (tr)
			tr.Launch(startPos, dir * speed, life);
	}
}

//------------------------------------------------------------------------------------------------
//! Smooth departing WW2 Douglas C-47 Skytrain transport plane component.
//! Uses AeroplaneHavens C-47 Dakota (c47-licensed.xob: nose = +Z, tail = -Z, dorsal fin = +Y, wings = +/-X, 1:1 scale).
//! Supports mid-air AA flak hits, burning fire trail, spiraling dive, and fiery terrain impact!
[ComponentEditorProps(category: "GameScripted/BeforeTheDawn", description: "Departing WW2 C-47 Skytrain with flak crash sequence")]
class HUSKA_BTD_TransportFlyoverComponentClass : ScriptComponentClass
{
}

class HUSKA_BTD_TransportFlyoverComponent : ScriptComponent
{
	protected static const ResourceName PREFAB_CRASH_FIRE = "{6E824B7D19443004}worlds/Huska/BeforeTheDawn/Prefabs/BTD_CrashFire.et";
	protected static const ResourceName PREFAB_C47_WRECK  = "{6E824B7D19443008}worlds/Huska/BeforeTheDawn/Prefabs/BTD_C47Wreck.et";
	protected static const ResourceName PREFAB_FLAK_LARGE = "{6E824B7D19443009}worlds/Huska/BeforeTheDawn/Prefabs/BTD_FlakBurst_Large.et";
	protected static const ResourceName PREFAB_FLAK_SMALL = "{6E824B7D1944300A}worlds/Huska/BeforeTheDawn/Prefabs/BTD_FlakBurst_Small.et";

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected bool m_bFlightActive;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected vector m_vStartPos;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected vector m_vVelocity;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected float m_fYawDeg;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected float m_fBankBiasDeg;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected float m_fDuration;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected float m_fScale;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected bool m_bCrashing;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected vector m_vCrashStartPos;

	[RplProp(onRplName: "OnFlightStateChanged")]
	protected float m_fCrashRollDir;

	protected float m_fElapsed = 0.0;
	protected float m_fCrashElapsed = 0.0;
	protected float m_fScheduledHitTime = -1.0;
	protected float m_fNextTrailBlast = 1.8;
	protected IEntity m_AttachedFire;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		SetEventMask(owner, EntityEvent.INIT | EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		// Do NOT reset m_fScheduledHitTime / m_fElapsed here — Launch() is called immediately after
		// SpawnEntityPrefab() and BEFORE the deferred EOnInit() tick fires!
		if (!m_bFlightActive)
		{
			m_fElapsed = 0.0;
			m_fCrashElapsed = 0.0;
			m_fScheduledHitTime = -1.0;
			m_fNextTrailBlast = 1.8;
		}
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (m_AttachedFire && !m_AttachedFire.IsDeleted())
			SCR_EntityHelper.DeleteEntityAndChildren(m_AttachedFire);
		m_AttachedFire = null;
		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	//! Called on the server right after spawning the C-47 Skytrain prefab.
	//! hitTimeSec > 0 schedules a direct AA flak strike that sends this C-47 spiraling down in flames!
	void Launch(vector startPos, vector velocity, float yawDeg, float bankBiasDeg, float duration, float scale = 1.0, float hitTimeSec = -1.0)
	{
		m_vStartPos = startPos;
		m_vVelocity = velocity;
		m_fYawDeg = yawDeg;
		m_fBankBiasDeg = bankBiasDeg;
		m_fDuration = duration;
		m_fScale = scale;
		m_bCrashing = false;
		m_fCrashRollDir = 1.0;
		if (Math.RandomFloat01() < 0.5)
			m_fCrashRollDir = -1.0;
		m_fScheduledHitTime = hitTimeSec;
		m_fElapsed = 0.0;
		m_fCrashElapsed = 0.0;
		m_bFlightActive = true;

		Replication.BumpMe();
		ApplyFlightTransform(GetOwner(), 0.0);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnFlightStateChanged()
	{
		IEntity owner = GetOwner();
		if (!owner || !m_bFlightActive)
			return;

		if (m_bCrashing && !m_AttachedFire && !System.IsConsoleApp())
			SpawnLocalWingFire(owner);

		ApplyFlightTransform(owner, m_fElapsed);
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnLocalWingFire(IEntity owner)
	{
		BaseWorld world = owner.GetWorld();
		if (!world)
			return;

		Resource res = Resource.Load(PREFAB_CRASH_FIRE);
		if (!res || !res.IsValid())
			return;

		EntitySpawnParams sp = new EntitySpawnParams();
		sp.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(sp.Transform);
		sp.Transform[3] = owner.GetOrigin();
		m_AttachedFire = GetGame().SpawnEntityPrefabLocal(res, world, sp);
	}

	//------------------------------------------------------------------------------------------------
	protected void TriggerFlakHitAndCrash(IEntity owner)
	{
		if (!Replication.IsServer() || m_bCrashing || !owner)
			return;

		BaseWorld world = owner.GetWorld();
		vector hitPos = owner.GetOrigin();

		m_bCrashing = true;
		m_vCrashStartPos = hitPos;
		m_fCrashElapsed = 0.0;
		m_fNextTrailBlast = 2.4;
		Replication.BumpMe();

		if (world)
		{
			// Direct double flak strike tearing into the C-47's engine & wing!
			HUSKA_BTD_MissionController.SpawnAndTriggerWarhead(world, hitPos, PREFAB_FLAK_LARGE);
			HUSKA_BTD_MissionController.SpawnAndTriggerWarhead(world, hitPos + Vector(6, 2, -5), PREFAB_FLAK_SMALL);
		}

		if (!System.IsConsoleApp() && !m_AttachedFire)
			SpawnLocalWingFire(owner);

		PrintFormat("HUSKA_BTD | C-47 Skytrain struck by AA flak at %1 — going down in flames!", hitPos);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		if (!m_bFlightActive || !owner || !GetGame().InPlayMode())
			return;

		m_fElapsed += timeSlice;

		if (Replication.IsServer() && !m_bCrashing && m_fScheduledHitTime > 0.0 && m_fElapsed >= m_fScheduledHitTime)
			TriggerFlakHitAndCrash(owner);

		if (m_bCrashing)
		{
			m_fCrashElapsed += timeSlice;
			vector crashPos = ApplyCrashTransform(owner, m_fCrashElapsed);

			// Keep burning engine fire glued to the plunging wing!
			if (m_AttachedFire && !m_AttachedFire.IsDeleted())
			{
				vector fMat[4];
				Math3D.MatrixIdentity4(fMat);
				fMat[3] = crashPos;
				m_AttachedFire.SetWorldTransform(fMat);
			}

			if (Replication.IsServer())
			{
				BaseWorld world = owner.GetWorld();
				if (world)
				{
					// Periodic mid-air fuel/engine blasts as it goes down so players clearly track the burning plunge.
					if (m_fCrashElapsed >= m_fNextTrailBlast)
					{
						m_fNextTrailBlast = m_fCrashElapsed + Math.RandomFloat(1.5, 2.5);
						HUSKA_BTD_MissionController.SpawnAndTriggerWarhead(world, crashPos, PREFAB_FLAK_SMALL);
					}

					float groundY = world.GetSurfaceY(crashPos[0], crashPos[2]);
					if (crashPos[1] <= groundY + 3.5 || m_fCrashElapsed >= 28.0)
					{
						vector impactPos = Vector(crashPos[0], groundY + 0.5, crashPos[2]);
						HandleGroundCrashImpact(world, impactPos);
						m_bFlightActive = false;
						SCR_EntityHelper.DeleteEntityAndChildren(owner);
						return;
					}
				}
			}
			return;
		}

		ApplyFlightTransform(owner, m_fElapsed);

		if (Replication.IsServer() && m_fElapsed >= m_fDuration)
		{
			m_bFlightActive = false;
			SCR_EntityHelper.DeleteEntityAndChildren(owner);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void HandleGroundCrashImpact(BaseWorld world, vector impactPos)
	{
		// Huge audible fiery ground impact explosion!
		HUSKA_BTD_MissionController.SpawnAndTriggerWarhead(world, impactPos + "0 2 0", PREFAB_FLAK_LARGE);
		HUSKA_BTD_MissionController.SpawnAndTriggerWarhead(world, impactPos + "5 3 -4", PREFAB_FLAK_LARGE);

		// Spawn a persistent grounded C-47 Skytrain wreck tilted along its final crash heading!
		Resource wreckRes = Resource.Load(PREFAB_C47_WRECK);
		if (wreckRes && wreckRes.IsValid())
		{
			float crashYawDeg = m_fYawDeg + m_fCrashRollDir * (m_fCrashElapsed * 6.5);
			float yawRad = crashYawDeg * Math.DEG2RAD;
			float pitchRad = -11.0 * Math.DEG2RAD;
			float rollRad = (m_fCrashRollDir * 16.0) * Math.DEG2RAD;

			float cosP = Math.Cos(pitchRad);
			float sinP = Math.Sin(pitchRad);
			float sinY = Math.Sin(yawRad);
			float cosY = Math.Cos(yawRad);

			vector flightFwd = Vector(cosP * sinY, sinP, cosP * cosY);
			vector baseRight = Vector(cosY, 0.0, -sinY);
			vector baseUp = Vector(-sinP * sinY, cosP, -sinP * cosY);

			float cosR = Math.Cos(rollRad);
			float sinR = Math.Sin(rollRad);
			vector bankedRight = baseRight * cosR - baseUp * sinR;
			vector bankedUp = baseRight * sinR + baseUp * cosR;

			float groundY = world.GetSurfaceY(impactPos[0], impactPos[2]);
			EntitySpawnParams wsp = new EntitySpawnParams();
			wsp.TransformMode = ETransformMode.WORLD;
			wsp.Transform[0] = bankedRight;
			wsp.Transform[1] = bankedUp;
			wsp.Transform[2] = flightFwd;
			wsp.Transform[3] = Vector(impactPos[0], groundY - 0.35, impactPos[2]);

			IEntity wreck = GetGame().SpawnEntityPrefab(wreckRes, world, wsp);
			if (wreck)
				wreck.SetScale(1.0);
		}

		// Spawn persistent burning engine fire right on the wreck!
		Resource fireRes = Resource.Load(PREFAB_CRASH_FIRE);
		if (fireRes && fireRes.IsValid())
		{
			EntitySpawnParams sp = new EntitySpawnParams();
			sp.TransformMode = ETransformMode.WORLD;
			Math3D.MatrixIdentity4(sp.Transform);
			sp.Transform[3] = impactPos;
			GetGame().SpawnEntityPrefab(fireRes, world, sp);
		}

		PrintFormat("HUSKA_BTD | Downed C-47 Skytrain crashed & left burning wreck at %1!", impactPos);
	}

	//------------------------------------------------------------------------------------------------
	protected vector ApplyCrashTransform(IEntity owner, float ct)
	{
		// Spiraling flaming dive: rolls sharply toward broken wing, noses down -20 -> -44 deg, accelerates downward!
		float yawDeg = m_fYawDeg + m_fCrashRollDir * (ct * 6.5);
		float pitchDeg = -Math.Clamp(16.0 + ct * 2.4, 16.0, 44.0);
		float rollDeg = m_fCrashRollDir * Math.Clamp(32.0 + ct * 7.5, 32.0, 78.0);

		float yawRad = yawDeg * Math.DEG2RAD;
		float pitchRad = pitchDeg * Math.DEG2RAD;
		float rollRad = rollDeg * Math.DEG2RAD;

		// Forward speed slows slightly as it plunges downward with gravity acceleration.
		float horizSpeed = m_vVelocity.Length() * 0.78;
		float horizDist = horizSpeed * ct;
		float avgYawRad = (m_fYawDeg + m_fCrashRollDir * (ct * 3.25)) * Math.DEG2RAD;
		float dropY = 18.0 * ct + 1.9 * ct * ct;

		vector pos = Vector(
			m_vCrashStartPos[0] + Math.Sin(avgYawRad) * horizDist,
			m_vCrashStartPos[1] - dropY,
			m_vCrashStartPos[2] + Math.Cos(avgYawRad) * horizDist
		);

		SetPlaneMatrix(owner, pos, yawRad, pitchRad, rollRad);
		return pos;
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyFlightTransform(IEntity owner, float t)
	{
		if (!owner)
			return;

		float yawDeg = m_fYawDeg + m_fBankBiasDeg * 0.22 * Math.Clamp(t / 45.0, 0.0, 1.0);
		float pitchDeg = 1.4 + Math.Sin(t * 0.7 + m_fYawDeg) * 1.0;
		float rollDeg = m_fBankBiasDeg + Math.Sin(t * 1.2 + m_fBankBiasDeg) * 3.4;

		vector pos = m_vStartPos + m_vVelocity * t;
		pos[1] = pos[1] + t * 0.9;

		SetPlaneMatrix(owner, pos, yawDeg * Math.DEG2RAD, pitchDeg * Math.DEG2RAD, rollDeg * Math.DEG2RAD);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetPlaneMatrix(IEntity owner, vector pos, float yawRad, float pitchRad, float rollRad)
	{
		float cosP = Math.Cos(pitchRad);
		float sinP = Math.Sin(pitchRad);
		float sinY = Math.Sin(yawRad);
		float cosY = Math.Cos(yawRad);

		vector flightFwd = Vector(cosP * sinY, sinP, cosP * cosY);
		vector baseRight = Vector(cosY, 0.0, -sinY);
		vector baseUp = Vector(-sinP * sinY, cosP, -sinP * cosY);

		float cosR = Math.Cos(rollRad);
		float sinR = Math.Sin(rollRad);
		vector bankedRight = baseRight * cosR - baseUp * sinR;
		vector bankedUp = baseRight * sinR + baseUp * cosR;

		// AeroplaneHavens C-47 Dakota (c47-licensed.xob): nose = +Z, tail = -Z, dorsal fin = +Y, wings = +/-X (28.1m span, 1:1 scale)
		vector tm[4];
		tm[0] = bankedRight;
		tm[1] = bankedUp;
		tm[2] = flightFwd;
		tm[3] = pos;
		owner.SetWorldTransform(tm);

		float sc = m_fScale;
		if (sc <= 0.01)
			sc = 1.0;
		owner.SetScale(sc);
	}
}

//------------------------------------------------------------------------------------------------
//! Central server coordinator for Before the Dawn (101st Airborne — Fort Douay & Buire Village, securing the advance into Epaux-Bezu).
class HUSKA_BTD_MissionController
{
	// Four codenamed open-field Drop Zones (DZ ABLE, DZ BAKER, DZ CHARLIE, DZ DOG) surrounding Fort Douay & Buire.
	// Marked ovals sit in verified open fields; actual stick scatter lands both inside/near them AND blown further out!
	protected static const vector DZ_ABLE_CENTER    = "7320 0 9880";
	protected static const vector DZ_ABLE_RADII     = "340 0 240";
	protected static const float  DZ_ABLE_ROT_DEG   = -24.0;

	protected static const vector DZ_BAKER_CENTER   = "7590 0 6870";
	protected static const vector DZ_BAKER_RADII    = "320 0 220";
	protected static const float  DZ_BAKER_ROT_DEG  = 24.0;

	protected static const vector DZ_CHARLIE_CENTER  = "7600 0 8300";
	protected static const vector DZ_CHARLIE_RADII   = "340 0 240";
	protected static const float  DZ_CHARLIE_ROT_DEG = 32.0;

	protected static const vector DZ_DOG_CENTER     = "9580 0 7740";
	protected static const vector DZ_DOG_RADII      = "310 0 230";
	protected static const float  DZ_DOG_ROT_DEG    = -28.0;

	// Three tight German garrison exclusion boxes (Fort Douay, Buire Village, Epaux-Bezu) so widely scattered
	// jumpers can land across the entire surrounding countryside & dark woods without dropping onto garrisons.
	protected static const float FD_MIN_X    = 8180.0;
	protected static const float FD_MAX_X    = 8880.0;
	protected static const float FD_MIN_Z    = 7420.0;
	protected static const float FD_MAX_Z    = 8000.0;

	protected static const float BUIRE_MIN_X = 8200.0;
	protected static const float BUIRE_MAX_X = 8900.0;
	protected static const float BUIRE_MIN_Z = 8820.0;
	protected static const float BUIRE_MAX_Z = 9460.0;

	protected static const float EPAUX_MIN_X = 9420.0;
	protected static const float EPAUX_MAX_X = 10220.0;
	protected static const float EPAUX_MIN_Z = 8950.0;
	protected static const float EPAUX_MAX_Z = 9680.0;

	// High-altitude static-line drop (460-540m AGL -> ~95-115s under round canopy).
	protected static const float DROP_ALT_MIN = 460.0;
	protected static const float DROP_ALT_MAX = 540.0;
	protected static const float MIN_JUMPER_SEPARATION = 115.0;

	protected static const ResourceName PREFAB_CHUTE = "{F0A675A839C1ACAD}Prefabs/Items/Equipment/Backpacks/GMS_StaticLine_Parachute.et";
	protected static const ResourceName PREFAB_PRC77 = "{9B6B61BB3FE3DFB0}Prefabs/Items/Equipment/Radios/Radio_ANPRC77.et";
	protected static const ResourceName PREFAB_FLAK_SMALL = "{6E824B7D1944300A}worlds/Huska/BeforeTheDawn/Prefabs/BTD_FlakBurst_Small.et";
	protected static const ResourceName PREFAB_FLAK_LARGE = "{6E824B7D19443009}worlds/Huska/BeforeTheDawn/Prefabs/BTD_FlakBurst_Large.et";
	protected static const ResourceName PREFAB_ILLUM_WHITE = "{47665331979536BC}Prefabs/Weapons/Ammo/Ammo_Flare_40mm_StarParachute_White.et";
	protected static const ResourceName PREFAB_TRANSPORT_PLANE = "{6E824B7D19442001}worlds/Huska/BeforeTheDawn/Prefabs/BTD_TransportPlane.et";

	protected static GC_LobbyManager s_Manager;
	protected static ref set<IEntity> s_DroppedEntities = new set<IEntity>();
	protected static ref array<IEntity> s_PendingLandings = {};
	protected static ref set<IEntity> s_HasBeenAirborne = new set<IEntity>();
	protected static ref set<IEntity> s_LandingProtected = new set<IEntity>();
	protected static ref array<IEntity> s_ActivePlanes = {};
	protected static ref array<vector> s_RecentDropSpots = {};

	protected static int s_iDropQueueIndex;
	protected static int s_iCloseEscortPlanesSpawned;
	protected static int s_iDoomedPlanesAssigned;
	protected static float s_fMatchElapsed;
	protected static float s_fFlakUntil;
	protected static bool s_bHadActivePlanes;
	protected static bool s_bFlakTailScheduled;
	protected static float s_fBaseWindDirDeg;
	protected static float s_fWindGustUntil;
	protected static bool s_bWindSettled;
	protected static float s_fNextGermanFlareTime;
	protected static int s_iGermanFlaresFired;

	//------------------------------------------------------------------------------------------------
	static void Start(GC_LobbyManager manager)
	{
		if (!manager || !Replication.IsServer())
			return;

		Stop();
		s_Manager = manager;
		s_DroppedEntities = new set<IEntity>();
		s_PendingLandings = {};
		s_HasBeenAirborne = new set<IEntity>();
		s_LandingProtected = new set<IEntity>();
		s_ActivePlanes = {};
		s_RecentDropSpots = {};
		s_iDropQueueIndex = 0;
		s_iCloseEscortPlanesSpawned = 0;
		s_iDoomedPlanesAssigned = 0;
		s_fMatchElapsed = 0;
		s_fFlakUntil = 200.0;
		s_bHadActivePlanes = true;
		s_bFlakTailScheduled = false;
		s_fBaseWindDirDeg = Math.RandomFloat(0.0, 360.0);
		s_fWindGustUntil = 150.0;
		s_bWindSettled = false;
		s_fNextGermanFlareTime = 140.0;
		s_iGermanFlaresFired = 0;

		// Announce the single 22-minute 2nd Stick reinforcement wave so dead US spectators see a countdown HUD.
		manager.GC_AnnounceRespawnWave("US", 1320, 0, false);

		// Set shifting pre-dawn drop wind + launch the C-47 Skytrain armada!
		BaseWorld world = GetGame().GetWorld();
		if (world)
		{
			ApplyDropWindGusts(world);
			LaunchTransportFormation(world, false);
		}

		GetGame().GetCallqueue().CallLater(TickDropPoller, 200, true);
		GetGame().GetCallqueue().CallLater(TickFlakBarrage, 250, true);
		GetGame().GetCallqueue().CallLater(TickMissionWatch, 1000, true);
		Print("HUSKA_BTD | 101st Airborne controller started — NE sector, close C-47 armada, flak crashes & searchlights armed");
	}

	//------------------------------------------------------------------------------------------------
	//! Spawns a 12-plane C-47 Skytrain armada directly over ALL 4 drop zones (6 on Stick 2),
	//! with up to 3 C-47s scheduled to take direct AA flak hits and crash in flames!
	protected static void LaunchTransportFormation(BaseWorld world, bool isSecondStick)
	{
		Resource res = Resource.Load(PREFAB_TRANSPORT_PLANE);
		if (!res || !res.IsValid())
		{
			Print("HUSKA_BTD | WARNING: Failed to load BTD_TransportPlane.et", LogLevel.WARNING);
			return;
		}

		// 12 C-47s positioned directly across DZ ABLE, DZ BAKER, DZ CHARLIE, and DZ DOG (~530-585m AGL).
		array<vector> startOffsets = {
			// DZ CHARLIE (WSW open field — 3 C-47s sweeping N/NE)
			"7320 540 8120",
			"7600 570 8300",
			"7860 535 8460",
			// DZ DOG (ESE open field — 3 C-47s sweeping N/NW)
			"9320 555 7860",
			"9580 530 7740",
			"9820 585 7580",
			// DZ ABLE (NW open field — 3 C-47s sweeping NW/N)
			"7060 550 9980",
			"7320 535 9880",
			"7620 580 9760",
			// DZ BAKER (SW of Fort Douay open field — 3 C-47s sweeping N/NE)
			"7320 560 6780",
			"7590 535 6870",
			"7860 575 6960"
		};
		array<float> headingsDeg = { 350.0, 358.0, 12.0,  15.0, 8.0, 355.0,  345.0, 352.0, 10.0,  332.0, 356.0, 22.0 };
		array<float> speeds      = { 60.0,  64.0,  62.0,  61.0, 65.0, 63.0,  62.0,  64.0,  60.0,  63.0,  61.0,  65.0 };
		array<float> banks       = { -4.0,   3.0,   6.0,   5.0, -3.5, -5.0,  -6.0,   4.0,   5.5,  -7.0,   3.0,   6.5 };

		int planeCount = 12;
		if (isSecondStick)
			planeCount = 6;

		// Pick up to 3 doomed planes across different drop zones (Stick 1: 3 planes at ~11s, 22s, 35s; Stick 2: 1 plane).
		array<int> doomedIndices = {};
		if (!isSecondStick)
		{
			doomedIndices.Insert(Math.RandomInt(0, 3));   // 1 South DZ C-47
			doomedIndices.Insert(Math.RandomInt(3, 9));   // 1 West or East DZ C-47
			doomedIndices.Insert(Math.RandomInt(9, 12));  // 1 North DZ C-47
		}
		else
		{
			doomedIndices.Insert(Math.RandomInt(0, planeCount));
		}

		array<float> crashTimes = { 10.0, 19.0, 29.0 };
		int crashSlot = 0;

		for (int i = 0; i < planeCount; i++)
		{
			int idx = i;
			if (isSecondStick)
				idx = i * 2; // Spread the 6 Stick-2 planes across all 4 drop zones!

			vector spCoord = startOffsets[idx];
			float groundY = world.GetSurfaceY(spCoord[0], spCoord[2]);
			vector spawnPos = Vector(spCoord[0], groundY + spCoord[1], spCoord[2]);

			float hitTime = -1.0;
			if (doomedIndices.Contains(i) && crashSlot < crashTimes.Count())
			{
				hitTime = crashTimes[crashSlot] + Math.RandomFloat(-2.0, 2.5);
				crashSlot++;
			}

			SpawnSingleC47(world, res, spawnPos, headingsDeg[idx], speeds[idx], banks[idx], 85.0, hitTime);
		}

		PrintFormat("HUSKA_BTD | Launched %1 C-47 Skytrains directly across all 4 drop zones (%2 marked for AA flak crash)", planeCount, crashSlot);
	}

	//------------------------------------------------------------------------------------------------
	//! Spawns a single C-47 Skytrain right near a newly dropped player cluster so every jumper sees planes close overhead!
	//! The 1st close-escort C-47 is guaranteed to take a dramatic AA flak hit ~8.5s in so players watch it burn & crash!
	protected static void SpawnCloseEscortC47NearDrop(BaseWorld world, vector dropPos)
	{
		if (s_iCloseEscortPlanesSpawned >= 4)
			return;

		Resource res = Resource.Load(PREFAB_TRANSPORT_PLANE);
		if (!res || !res.IsValid())
			return;

		s_iCloseEscortPlanesSpawned++;

		// Place C-47 ~55-90m above and ~80m slightly behind/beside the jumper so it roars right past overhead!
		float yawDeg = Math.RandomFloat(-25.0, 25.0);
		if (yawDeg < 0)
			yawDeg += 360.0;
		float yawRad = yawDeg * Math.DEG2RAD;

		float lateral = Math.RandomFloat(-65.0, 65.0);
		vector spawnPos = Vector(
			dropPos[0] - Math.Sin(yawRad) * 85.0 + Math.Cos(yawRad) * lateral,
			dropPos[1] + Math.RandomFloat(55.0, 90.0),
			dropPos[2] - Math.Cos(yawRad) * 85.0 - Math.Sin(yawRad) * lateral
		);

		// First close-escort C-47 takes a direct flak hit ~8.5s after drop so every player has a front-row view!
		float hitTime = -1.0;
		if (s_iCloseEscortPlanesSpawned == 1)
			hitTime = Math.RandomFloat(7.5, 9.5);

		SpawnSingleC47(world, res, spawnPos, yawDeg, Math.RandomFloat(56.0, 64.0), Math.RandomFloat(-6.0, 6.0), 80.0, hitTime);
	}

	//------------------------------------------------------------------------------------------------
	protected static void SpawnSingleC47(BaseWorld world, Resource res, vector spawnPos, float yawDeg, float spd, float bankDeg, float duration, float hitTime)
	{
		float yawRad = yawDeg * Math.DEG2RAD;
		vector vel = Vector(Math.Sin(yawRad) * spd, 0.0, Math.Cos(yawRad) * spd);

		EntitySpawnParams sp = new EntitySpawnParams();
		sp.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(sp.Transform);
		sp.Transform[3] = spawnPos;

		IEntity plane = GetGame().SpawnEntityPrefab(res, world, sp);
		if (!plane)
			return;

		HUSKA_BTD_TransportFlyoverComponent fly = HUSKA_BTD_TransportFlyoverComponent.Cast(plane.FindComponent(HUSKA_BTD_TransportFlyoverComponent));
		if (fly)
			fly.Launch(spawnPos, vel, yawDeg, bankDeg, duration, 1.0, hitTime);

		s_ActivePlanes.Insert(plane);
	}

	//------------------------------------------------------------------------------------------------
	static void Stop()
	{
		GetGame().GetCallqueue().Remove(TickDropPoller);
		GetGame().GetCallqueue().Remove(TickFlakBarrage);
		GetGame().GetCallqueue().Remove(TickMissionWatch);
		s_Manager = null;
	}

	//------------------------------------------------------------------------------------------------
	static void TriggerSecondStick(GC_LobbyManager manager)
	{
		if (!manager || !Replication.IsServer())
			return;

		s_Manager = manager;
		s_RecentDropSpots.Clear();
		s_iDropQueueIndex = 0;
		s_iCloseEscortPlanesSpawned = 2; // Allow up to 2 close escort C-47s for Stick 2 too
		s_fFlakUntil = s_fMatchElapsed + 200.0;
		s_bHadActivePlanes = true;
		s_bFlakTailScheduled = false;
		s_fWindGustUntil = s_fMatchElapsed + 125.0;
		s_bWindSettled = false;

		BaseWorld world = GetGame().GetWorld();
		if (world)
		{
			ApplyDropWindGusts(world);
			LaunchTransportFormation(world, true);
		}

		int droppedNow = DropNewUSPlayers();
		PrintFormat("HUSKA_BTD | 101st 2nd Stick reinforcement drop executed (%1 paratroopers launched)", droppedNow);
	}

	//------------------------------------------------------------------------------------------------
	protected static void TickDropPoller()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager != s_Manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			Stop();
			return;
		}

		DropNewUSPlayers();
		ProcessLandedParatroopers();
	}

	//------------------------------------------------------------------------------------------------
	//! Wide, spread-out D-Day AA flak barrage running every 250ms across the entire NE sky!
	protected static void TickFlakBarrage()
	{
		if (!s_Manager || !Replication.IsServer())
			return;

		if (s_fMatchElapsed > s_fFlakUntil)
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		// Dense spread-out D-Day sky barrage: 2-3 bursts every 250ms while C-47s are overhead (~9/sec),
		// tapering to 1-2 bursts per 250ms (~5/sec) as sticks descend.
		int bursts = 1;
		if (!s_ActivePlanes.IsEmpty())
		{
			bursts = 2;
			if (Math.RandomFloat01() < 0.60)
				bursts = 3;
		}
		else if (Math.RandomFloat01() < 0.50)
		{
			bursts = 2;
		}

		for (int i = 0; i < bursts; i++)
			SpawnAmbientFlakBurst(world);
	}

	//------------------------------------------------------------------------------------------------
	protected static int DropNewUSPlayers()
	{
		PlayerManager players = GetGame().GetPlayerManager();
		BaseWorld world = GetGame().GetWorld();
		if (!players || !world)
			return 0;

		array<int> ids = {};
		players.GetPlayers(ids);
		int count = 0;

		foreach (int playerId : ids)
		{
			SCR_ChimeraCharacter character = GC_LobbyPlayerController.ResolvePlayingCharacter(players, playerId);
			if (!character || character.GetFactionKey() != "US")
				continue;

			if (s_DroppedEntities.Contains(character))
				continue;

			s_DroppedEntities.Insert(character);
			s_PendingLandings.Insert(character);
			count++;

			if (!IsRTOCharacter(character))
				StripStrayRadios(character);

			vector dropPos = PickRandomFourSidedDropPoint(world);

			// Spawn a close-in C-47 right overhead for the first few drop clusters so nobody drops far from a plane!
			if (s_iDropQueueIndex == 0 || (s_iDropQueueIndex % 4 == 0 && s_iCloseEscortPlanesSpawned < 4))
				SpawnCloseEscortC47NearDrop(world, dropPos);

			int staggerMs = (s_iDropQueueIndex % 16) * 250 + 150;
			s_iDropQueueIndex++;

			GetGame().GetCallqueue().CallLater(ExecuteParachuteDrop, staggerMs, false, playerId, character, dropPos);
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ExecuteParachuteDrop(int playerId, SCR_ChimeraCharacter character, vector dropPos)
	{
		if (!Replication.IsServer() || !character || character.IsDeleted())
			return;

		CharacterControllerComponent ctrl = character.GetCharacterController();
		if (ctrl && ctrl.IsDead())
			return;

		EnsureStaticLineChute(character);

		// Grant full drop & touchdown damage immunity so parachute landings can never kill or knock players unconscious.
		SetParachuteLandingProtection(character, true);
		GetGame().GetCallqueue().CallLater(ReleaseLandingProtectionFailsafe, 165000, false, character);

		// Spawn each paratrooper facing a different random compass heading (-180..180 deg) so sticks exit disoriented!
		float randomYawDeg = Math.RandomFloat(-180.0, 180.0);
		vector tm[4];
		Math3D.AnglesToMatrix(Vector(randomYawDeg, 0.0, 0.0), tm);
		tm[3] = dropPos;

		if (playerId > 0)
		{
			PlayerController pc = GetGame().GetPlayerManager().GetPlayerController(playerId);
			if (pc)
			{
				SCR_PlayerTeleportedFeedbackComponent fb = SCR_PlayerTeleportedFeedbackComponent.Cast(pc.FindComponent(SCR_PlayerTeleportedFeedbackComponent));
				if (fb)
					fb.PlayerTeleported(character, false, SCR_EPlayerTeleportedReason.DEFAULT);
			}
		}

		character.Teleport(tm);
		character.SetYawPitchRoll(Vector(randomYawDeg, 0.0, 0.0));

		vector initVel = "0 -12 0";
		Physics phys = character.GetPhysics();
		if (phys)
		{
			phys.SetVelocity(initVel);
			phys.SetAngularVelocity(vector.Zero);
		}

		// Engage GMS static-line freefall immediately while the character holds its exact random yaw so GMS
		// latches m_fSLHeading = randomYawDeg for body, canopy, head-locked 1st-person camera, and landing recovery!
		GMS_FreeFallComponent ff = GMS_FreeFallComponent.Cast(character.FindComponent(GMS_FreeFallComponent));
		if (ff && !ff.IsFreeFalling() && ff.FindParachuteBag())
			ff.StartFreeFall(initVel);
		else
			GetGame().GetCallqueue().CallLater(ApplyDropImpulse, 100, false, character, randomYawDeg);

		PrintFormat("HUSKA_BTD | Dropped 101st paratrooper %1 at %2 (heading %3 deg)", playerId, dropPos, Math.Round(randomYawDeg));
	}

	//------------------------------------------------------------------------------------------------
	protected static void ApplyDropImpulse(SCR_ChimeraCharacter character, float yawDeg)
	{
		if (!character || character.IsDeleted())
			return;

		GMS_FreeFallComponent ff = GMS_FreeFallComponent.Cast(character.FindComponent(GMS_FreeFallComponent));
		if (ff && ff.IsFreeFalling())
			return;

		character.SetYawPitchRoll(Vector(yawDeg, 0.0, 0.0));
		Physics phys = character.GetPhysics();
		if (phys)
			phys.SetVelocity("0 -12 0");

		if (ff && ff.FindParachuteBag())
			ff.StartFreeFall("0 -12 0");
	}

	//------------------------------------------------------------------------------------------------
	protected static void GetDropZoneSpec(int side, out vector center, out vector radii, out float rotDeg)
	{
		switch (side)
		{
			case 0: center = DZ_ABLE_CENTER;    radii = DZ_ABLE_RADII;    rotDeg = DZ_ABLE_ROT_DEG;    return;
			case 1: center = DZ_BAKER_CENTER;   radii = DZ_BAKER_RADII;   rotDeg = DZ_BAKER_ROT_DEG;   return;
			case 2: center = DZ_CHARLIE_CENTER; radii = DZ_CHARLIE_RADII; rotDeg = DZ_CHARLIE_ROT_DEG; return;
			default: center = DZ_DOG_CENTER;    radii = DZ_DOG_RADII;     rotDeg = DZ_DOG_ROT_DEG;     return;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsInsideObjectiveExclusion(float x, float z)
	{
		if (x >= FD_MIN_X && x <= FD_MAX_X && z >= FD_MIN_Z && z <= FD_MAX_Z)
			return true;
		if (x >= BUIRE_MIN_X && x <= BUIRE_MAX_X && z >= BUIRE_MIN_Z && z <= BUIRE_MAX_Z)
			return true;
		if (x >= EPAUX_MIN_X && x <= EPAUX_MAX_X && z >= EPAUX_MIN_Z && z <= EPAUX_MAX_Z)
			return true;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Only ~33% of jumpers land near/around one of the 4 marked open-field DZs;
	//! the other ~67% are haphazardly scattered across the wider surrounding countryside & woods!
	protected static vector PickRandomFourSidedDropPoint(BaseWorld world)
	{
		vector chosen = DZ_CHARLIE_CENTER;

		for (int attempt = 0; attempt < 48; attempt++)
		{
			float x, z;

			if (Math.RandomFloat01() < 0.33)
			{
				// ~33%: land randomly near/around one of the 4 marked open-field DZs (not dead-center).
				int side = Math.RandomInt(0, 4);
				vector center, radii;
				float rotDeg;
				GetDropZoneSpec(side, center, radii, rotDeg);

				float angle = Math.RandomFloat(0.0, Math.PI2);
				float r = Math.RandomFloat(0.25, 1.35);
				float lx = Math.Cos(angle) * radii[0] * r;
				float lz = Math.Sin(angle) * radii[2] * r;

				float rotRad = rotDeg * Math.DEG2RAD;
				float cosR = Math.Cos(rotRad);
				float sinR = Math.Sin(rotRad);
				x = center[0] + lx * cosR - lz * sinR;
				z = center[2] + lx * sinR + lz * cosR;
			}
			else
			{
				// ~67%: haphazard, widely scattered D-Day drops all across the surrounding countryside!
				x = Math.RandomFloat(7000.0, 9950.0);
				z = Math.RandomFloat(6680.0, 10250.0);
			}

			// Keep everyone inside the playable NE Belleau Wood sector bounds.
			if (x < 6900.0 || x > 10150.0 || z < 6620.0 || z > 10450.0)
				continue;

			if (IsInsideObjectiveExclusion(x, z))
				continue;

			vector candidate = Vector(x, 0, z);
			bool tooClose = false;
			foreach (vector existing : s_RecentDropSpots)
			{
				if (vector.DistanceXZ(candidate, existing) < MIN_JUMPER_SEPARATION)
				{
					tooClose = true;
					break;
				}
			}

			if (!tooClose || attempt == 31)
			{
				chosen = candidate;
				break;
			}
		}

		s_RecentDropSpots.Insert(chosen);
		float groundY = world.GetSurfaceY(chosen[0], chosen[2]);
		float alt = Math.RandomFloat(DROP_ALT_MIN, DROP_ALT_MAX);
		return Vector(chosen[0], groundY + alt, chosen[2]);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsRTOCharacter(IEntity character)
	{
		if (!character)
			return false;
		EntityPrefabData prefabData = character.GetPrefabData();
		if (!prefabData)
			return false;
		string prefabName = prefabData.GetPrefabName();
		return prefabName.Contains("US_101AB_RTO");
	}

	//------------------------------------------------------------------------------------------------
	protected static void StripStrayRadios(IEntity character)
	{
		SCR_InventoryStorageManagerComponent inv = SCR_InventoryStorageManagerComponent.Cast(character.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inv)
			return;

		array<IEntity> items = {};
		inv.GetItems(items);
		foreach (IEntity item : items)
		{
			if (!item || item.IsDeleted())
				continue;
			if (item.FindComponent(BaseRadioComponent) || item.FindComponent(SCR_RadioComponent))
				SCR_EntityHelper.DeleteEntityAndChildren(item);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void EnsureStaticLineChute(IEntity character)
	{
		EquipedLoadoutStorageComponent loadout = EquipedLoadoutStorageComponent.Cast(character.FindComponent(EquipedLoadoutStorageComponent));
		if (!loadout)
			return;

		IEntity backItem = loadout.GetClothFromArea(LoadoutBackpackArea);
		if (backItem && (backItem.FindComponent(GMS_StaticLineComponent) || backItem.FindComponent(GMS_ParachuteBagComponent)))
			return;

		SCR_InventoryStorageManagerComponent inv = SCR_InventoryStorageManagerComponent.Cast(character.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inv)
			return;

		if (backItem)
			SCR_EntityHelper.DeleteEntityAndChildren(backItem);

		inv.TrySpawnPrefabToStorage(PREFAB_CHUTE, null, -1, EStoragePurpose.PURPOSE_LOADOUT_PROXY);
	}

	//------------------------------------------------------------------------------------------------
	//! Enables/disables damage handling during parachute descent and touchdown.
	protected static void SetParachuteLandingProtection(IEntity trooper, bool protectedState)
	{
		if (!trooper || trooper.IsDeleted())
			return;

		SCR_CharacterDamageManagerComponent dmg = SCR_CharacterDamageManagerComponent.Cast(trooper.FindComponent(SCR_CharacterDamageManagerComponent));
		if (!dmg)
			return;

		if (protectedState)
		{
			s_LandingProtected.Insert(trooper);
			dmg.EnableDamageHandling(false);
		}
		else
		{
			s_LandingProtected.RemoveItem(trooper);
			dmg.EnableDamageHandling(true);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Fully heals the paratrooper (health, all hitzones, bleeding, pain, consciousness & ACE Medical vitals).
	protected static void HealParatrooperFully(IEntity trooper)
	{
		if (!trooper || trooper.IsDeleted())
			return;

		SCR_CharacterDamageManagerComponent dmg = SCR_CharacterDamageManagerComponent.Cast(trooper.FindComponent(SCR_CharacterDamageManagerComponent));
		if (dmg)
			dmg.FullHeal(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Hard safety failsafe so no player can ever remain damage-immune indefinitely after a drop.
	protected static void ReleaseLandingProtectionFailsafe(IEntity trooper)
	{
		if (!Replication.IsServer() || !trooper || trooper.IsDeleted())
			return;

		if (!s_LandingProtected.Contains(trooper))
			return;

		HealParatrooperFully(trooper);
		SetParachuteLandingProtection(trooper, false);
		Print("HUSKA_BTD | Landing protection failsafe released after drop window");
	}

	//------------------------------------------------------------------------------------------------
	//! Tracks ALL dropped US paratroopers: once airborne and safely touched down, removes the spent
	//! parachute backpack automatically for everyone, heals them fully, and restores normal damage.
	protected static void ProcessLandedParatroopers()
	{
		if (s_PendingLandings.IsEmpty())
			return;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		for (int i = s_PendingLandings.Count() - 1; i >= 0; i--)
		{
			IEntity trooper = s_PendingLandings[i];
			if (!trooper || trooper.IsDeleted())
			{
				s_PendingLandings.Remove(i);
				continue;
			}

			vector pos = trooper.GetOrigin();
			float agl = pos[1] - world.GetSurfaceY(pos[0], pos[2]);

			// Confirm the paratrooper actually left the aircraft before watching for touchdown.
			if (agl > 20.0)
			{
				s_HasBeenAirborne.Insert(trooper);
				continue;
			}

			if (!s_HasBeenAirborne.Contains(trooper))
				continue;

			CharacterControllerComponent ctrl = CharacterControllerComponent.Cast(trooper.FindComponent(CharacterControllerComponent));
			if (!ctrl || ctrl.IsFalling())
				continue;

			GMS_FreeFallComponent ff = GMS_FreeFallComponent.Cast(trooper.FindComponent(GMS_FreeFallComponent));
			if (ff && ff.IsFreeFalling())
				continue;

			// Also allow safe completion if landed on a roof/rock/branch slightly above terrain (stopped vertically).
			bool nearGround = (agl <= 3.0);
			if (!nearGround)
			{
				Physics phys = trooper.GetPhysics();
				if (phys && Math.AbsFloat(phys.GetVelocity()[1]) < 0.25 && agl < 18.0)
					nearGround = true;
			}

			if (!nearGround)
				continue;

			// Touchdown complete! Remove parachute pack + heal after brief 600ms grace for GMS recovery.
			s_PendingLandings.Remove(i);
			GetGame().GetCallqueue().CallLater(CleanupParachuteAfterLanding, 600, false, trooper);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CleanupParachuteAfterLanding(IEntity trooper)
	{
		if (!Replication.IsServer() || !trooper || trooper.IsDeleted())
			return;

		EquipedLoadoutStorageComponent loadout = EquipedLoadoutStorageComponent.Cast(trooper.FindComponent(EquipedLoadoutStorageComponent));
		SCR_InventoryStorageManagerComponent inv = SCR_InventoryStorageManagerComponent.Cast(trooper.FindComponent(SCR_InventoryStorageManagerComponent));

		// 1. Delete worn parachute backpack from back slot.
		if (loadout)
		{
			IEntity backItem = loadout.GetClothFromArea(LoadoutBackpackArea);
			if (backItem && (backItem.FindComponent(GMS_StaticLineComponent) || backItem.FindComponent(GMS_ParachuteBagComponent)))
				SCR_EntityHelper.DeleteEntityAndChildren(backItem);
		}

		// 2. Also remove any stray parachute rig item anywhere in inventory.
		if (inv)
		{
			array<IEntity> items = {};
			inv.GetItems(items);
			foreach (IEntity item : items)
			{
				if (!item || item.IsDeleted())
					continue;
				if (item.FindComponent(GMS_StaticLineComponent) || item.FindComponent(GMS_ParachuteBagComponent))
					SCR_EntityHelper.DeleteEntityAndChildren(item);
			}
		}

		// 3. Heal the player completely (health, hitzones, bleeding, unconsciousness, ACE Medical vitals).
		HealParatrooperFully(trooper);

		// 4. RTOs automatically unpack their long-range AN/PRC-77 manpack radio.
		if (inv && IsRTOCharacter(trooper))
		{
			inv.TrySpawnPrefabToStorage(PREFAB_PRC77, null, -1, EStoragePurpose.PURPOSE_LOADOUT_PROXY);
			Print("HUSKA_BTD | 101st RTO landed — parachute removed, healed, and AN/PRC-77 radio equipped");
		}
		else
		{
			Print("HUSKA_BTD | 101st paratrooper landed — parachute backpack removed and player healed");
		}

		// 5. Keep brief 1.5s post-landing stability buffer, run one final heal check, then restore normal damage.
		GetGame().GetCallqueue().CallLater(FinalizeLandingProtection, 1500, false, trooper);
	}

	//------------------------------------------------------------------------------------------------
	protected static void FinalizeLandingProtection(IEntity trooper)
	{
		if (!Replication.IsServer() || !trooper || trooper.IsDeleted())
			return;

		HealParatrooperFully(trooper);
		SetParachuteLandingProtection(trooper, false);
	}

	//------------------------------------------------------------------------------------------------
	protected static void TickMissionWatch()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager != s_Manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			Stop();
			return;
		}

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return;

		s_fMatchElapsed += 1.0;
		ApplyDropWindGusts(world);

		// Prune any departed/crashed C-47 Skytrains.
		for (int i = s_ActivePlanes.Count() - 1; i >= 0; i--)
		{
			if (!s_ActivePlanes[i] || s_ActivePlanes[i].IsDeleted())
				s_ActivePlanes.Remove(i);
		}

		// Once all C-47s have departed or crashed, stop AA flak 30-60 seconds afterward.
		if (s_bHadActivePlanes && s_ActivePlanes.IsEmpty() && !s_bFlakTailScheduled)
		{
			s_bFlakTailScheduled = true;
			float tailSec = Math.RandomFloat(30.0, 60.0);
			s_fFlakUntil = s_fMatchElapsed + tailSec;
			PrintFormat("HUSKA_BTD | All C-47s gone — AA flak will cease in %1s", Math.Round(tailSec));
		}

		// German illumination flares when US paratroopers close in on Fort Douay / Buire / Epaux-Bezu.
		if (s_fMatchElapsed >= s_fNextGermanFlareTime && s_iGermanFlaresFired < 14)
			CheckGermanIlluminationFlares(world);
	}

	//------------------------------------------------------------------------------------------------
	//! Smoothly shifts pre-dawn wind speed and direction during active parachute drops so GMS static-line
	//! canopies visibly drift and weave with Normandy gusts (~2.4-5.3 m/s canopy drift, safely under landing tumble threshold).
	protected static void ApplyDropWindGusts(BaseWorld world)
	{
		if (!Replication.IsServer() || !world)
			return;

		ChimeraWorld chWorld = ChimeraWorld.CastFrom(world);
		if (!chWorld)
			return;

		TimeAndWeatherManagerEntity weather = chWorld.GetTimeAndWeatherManager();
		if (!weather)
			return;

		if (s_fMatchElapsed <= s_fWindGustUntil)
		{
			s_bWindSettled = false;
			float t = s_fMatchElapsed;

			// Multi-wave pre-dawn gusts: 4.8 to 10.6 m/s weather wind (GMS static-line applies m_fWindScale=0.5 -> 2.4-5.3 m/s drift).
			float gustSpeed = 7.8
				+ Math.Sin(t * 0.22) * 2.0
				+ Math.Sin(t * 0.49 + 1.3) * 0.9;
			gustSpeed = Math.Clamp(gustSpeed, 4.8, 10.6);

			// Slowly shifting crosswind (+/- 72 deg arc) so floating paratroopers get blown around in sweeping curves.
			float gustDir = s_fBaseWindDirDeg
				+ Math.Sin(t * 0.14 + 0.4) * 52.0
				+ Math.Sin(t * 0.31 + 1.9) * 20.0;
			while (gustDir < 0.0)
				gustDir += 360.0;
			while (gustDir >= 360.0)
				gustDir -= 360.0;

			weather.SetWindSpeedOverride(true, gustSpeed);
			weather.SetWindDirectionOverride(true, gustDir);
		}
		else if (!s_bWindSettled)
		{
			s_bWindSettled = true;
			weather.SetWindSpeedOverride(true, 5.0);
			weather.SetWindDirectionOverride(true, s_fBaseWindDirDeg);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Wide, spread-out AA flak across the entire NE sky (all 4 drop areas, objective corridor & around C-47s).
	protected static void SpawnAmbientFlakBurst(BaseWorld world)
	{
		vector burstPos;
		float roll = Math.RandomFloat01();

		// 1. ~35% bracketing the C-47 Skytrain armada at and above flight altitude (never down among chutes).
		if (!s_ActivePlanes.IsEmpty() && roll < 0.35)
		{
			int idx = Math.RandomInt(0, s_ActivePlanes.Count());
			IEntity plane = s_ActivePlanes[idx];
			if (plane && !plane.IsDeleted())
			{
				vector pPos = plane.GetOrigin();
				float ang = Math.RandomFloat(0, Math.PI2);
				float dist = Math.RandomFloat(85.0, 340.0);
				burstPos = Vector(
					pPos[0] + Math.Cos(ang) * dist,
					pPos[1] + Math.RandomFloat(15.0, 150.0),
					pPos[2] + Math.Sin(ang) * dist
				);
			}
		}
		// 2. ~30% wide across the upper Fort Douay / Buire sky (high altitude 560-860m AGL).
		else if (roll < 0.65)
		{
			float fx = Math.RandomFloat(6850.0, 10250.0);
			float fz = Math.RandomFloat(6400.0, 10500.0);
			float fy = world.GetSurfaceY(fx, fz) + Math.RandomFloat(560.0, 860.0);
			burstPos = Vector(fx, fy, fz);
		}

		// 3. ~35% spread high above all 4 open-field drop zones (620-880m AGL, well above descending chutes).
		if (burstPos == vector.Zero)
		{
			int side = Math.RandomInt(0, 4);
			vector center, radii;
			float rotDeg;
			GetDropZoneSpec(side, center, radii, rotDeg);

			float angle = Math.RandomFloat(0, Math.PI2);
			float r = Math.RandomFloat(0.10, 1.05);
			float lx = Math.Cos(angle) * radii[0] * r;
			float lz = Math.Sin(angle) * radii[2] * r;
			float rotRad = rotDeg * Math.DEG2RAD;
			float x = center[0] + lx * Math.Cos(rotRad) - lz * Math.Sin(rotRad);
			float z = center[2] + lx * Math.Sin(rotRad) + lz * Math.Cos(rotRad);
			float y = world.GetSurfaceY(x, z) + Math.RandomFloat(620.0, 880.0);
			burstPos = Vector(x, y, z);
		}

		// Safety bubble: keep flak bursts well above any descending paratrooper.
		foreach (IEntity trooper : s_PendingLandings)
		{
			if (!trooper || trooper.IsDeleted())
				continue;
			if (vector.Distance(burstPos, trooper.GetOrigin()) < 120.0)
			{
				burstPos[1] = burstPos[1] + 140.0;
				break;
			}
		}

		ResourceName prefab = PREFAB_FLAK_SMALL;
		if (Math.RandomFloat01() < 0.45)
			prefab = PREFAB_FLAK_LARGE;

		SpawnAndTriggerWarhead(world, burstPos, prefab);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CheckGermanIlluminationFlares(BaseWorld world)
	{
		PlayerManager players = GetGame().GetPlayerManager();
		if (!players)
			return;

		array<int> ids = {};
		players.GetPlayers(ids);
		array<vector> usPositions = {};
		foreach (int id : ids)
		{
			SCR_ChimeraCharacter ch = GC_LobbyPlayerController.ResolvePlayingCharacter(players, id);
			if (ch && ch.GetFactionKey() == "US")
				usPositions.Insert(ch.GetOrigin());
		}

		if (usPositions.IsEmpty())
			return;

		foreach (vector p : usPositions)
		{
			if (p[0] < 7950.0 || p[0] > 9250.0 || p[2] < 7350.0 || p[2] > 9600.0)
				continue;

			float fx = p[0] + Math.RandomFloat(-55.0, 55.0);
			float fz = p[2] + Math.RandomFloat(-55.0, 55.0);
			float fy = world.GetSurfaceY(fx, fz) + 135.0;
			SpawnIllumFlare(world, Vector(fx, fy, fz), PREFAB_ILLUM_WHITE);

			s_iGermanFlaresFired++;
			s_fNextGermanFlareTime = s_fMatchElapsed + Math.RandomFloat(45.0, 75.0);
			PrintFormat("HUSKA_BTD | German illumination flare fired above %1 (%2/14)", Vector(fx, fy, fz), s_iGermanFlaresFired);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	static void SpawnAndTriggerWarhead(BaseWorld world, vector worldPos, ResourceName prefab)
	{
		if (!world || prefab.IsEmpty())
			return;

		Resource res = Resource.Load(prefab);
		if (!res || !res.IsValid())
			return;

		EntitySpawnParams sp = new EntitySpawnParams();
		sp.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(sp.Transform);
		sp.Transform[3] = worldPos;

		IEntity blast = GetGame().SpawnEntityPrefab(res, world, sp);
		if (!blast)
			return;

		GetGame().GetCallqueue().CallLater(TriggerWarheadNow, 50, false, blast);
	}

	//------------------------------------------------------------------------------------------------
	protected static void TriggerWarheadNow(IEntity blast)
	{
		if (!blast || blast.IsDeleted())
			return;

		BaseTriggerComponent trigger = BaseTriggerComponent.Cast(blast.FindComponent(BaseTriggerComponent));
		if (trigger)
			trigger.OnUserTrigger(blast);
	}

	//------------------------------------------------------------------------------------------------
	static void SpawnIllumFlare(BaseWorld world, vector worldPos, ResourceName flarePrefab)
	{
		if (!world || flarePrefab.IsEmpty())
			return;

		Resource res = Resource.Load(flarePrefab);
		if (!res || !res.IsValid())
			return;

		EntitySpawnParams sp = new EntitySpawnParams();
		sp.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(sp.Transform);
		sp.Transform[3] = worldPos;

		IEntity flare = GetGame().SpawnEntityPrefab(res, world, sp);
		if (!flare)
			return;

		GetGame().GetCallqueue().CallLater(TriggerWarheadNow, 60, false, flare);
	}
}

//------------------------------------------------------------------------------------------------
//! Mission script action: starts the 4-sided random Stick 1 airdrop, C-47 armada, flak, and flares at GAME start.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Before the Dawn: Start 101st Airborne Drop")]
class HUSKA_BTD_StartMissionScript : GC_MissionScript
{
	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!manager || !Replication.IsServer())
			return false;

		HUSKA_BTD_MissionController.Start(manager);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! Mission script action: drops all newly respawned 2nd Stick reinforcement paratroopers randomly across all 4 sides.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Before the Dawn: Drop 2nd Stick")]
class HUSKA_BTD_SecondStickDropScript : GC_MissionScript
{
	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!manager || !Replication.IsServer())
			return false;

		HUSKA_BTD_MissionController.TriggerSecondStick(manager);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! Mission script action: flips a seized objective's map circle from RED to BLUE.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Before the Dawn: Mark Objective Seized")]
class HUSKA_BTD_MarkObjectiveSeizedScript : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "Exact world entity name of the objective GC_MapShapeComponent polyline.")]
	protected string m_sShapeEntityName;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return !m_sShapeEntityName.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!manager || !Replication.IsServer() || !IsValid())
			return false;

		BaseWorld world = GetGame().GetWorld();
		if (!world)
			return false;

		IEntity ent = world.FindEntityByName(m_sShapeEntityName);
		if (!ent)
			return false;

		GC_MapShapeComponent shape = GC_MapShapeComponent.Cast(ent.FindComponent(GC_MapShapeComponent));
		if (!shape)
			return false;

		int lineBlue = Color(0.12, 0.55, 0.96, 0.92).PackToInt();
		int fillBlue = Color(0.12, 0.55, 0.96, 0.20).PackToInt();
		shape.SetStyle(lineBlue, 3.0, false, true, fillBlue);
		PrintFormat("HUSKA_BTD | Objective '%1' seized — map shape flipped to BLUE", m_sShapeEntityName);
		return true;
	}
}
