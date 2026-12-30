[ComponentEditorProps(category: "Gun Game")]
class TLP_GunGameDisplayComponentClass : ScriptComponentClass
{
}

class TLP_GunGameDisplayComponent : ScriptComponent
{
	[RplProp()]
	protected string m_sScores;
	[RplProp()]
	protected string m_sWinner;
	[RplProp()]
	protected int m_iRound;
	[RplProp()]
	protected int m_iPhase;
	[RplProp()]
	protected int m_iSeconds;
	[RplProp()]
	protected vector m_vArena;
	[RplProp()]
	protected int m_iRadius = TLP_GunGameArena.BASE_RADIUS;
	protected ref array<ref CanvasWidgetCommand> m_Heart = {};
	protected float m_fHeartWidth;
	protected float m_fHealth = -1;
	[RplProp()]
	protected string m_sFeed;
	[RplProp()]
	protected int m_iSerial;
	[RplProp()]
	protected string m_sPoints;
	[RplProp()]
	protected string m_sRoads;
	static const int RADAR_UPDATE_MS = 2000;
	protected int m_iNextScan;
	protected ref TLP_GunGameRadar m_Radar = new TLP_GunGameRadar();
	protected ref TLP_GunGameBoundaryWall m_Boundary = new TLP_GunGameBoundaryWall();
	protected ref GC_CountdownAudio m_Chime = new GC_CountdownAudio();

	bool TLP_Live()
	{
		return m_iPhase == TLP_GunGamePhase.LIVE;
	}
	[RplProp()]
	protected string m_sAlert;
	[RplProp()]
	protected int m_iConnected;
	protected int m_iTickRound;
	protected int m_iTickSecond;
	protected int m_iGoRound;

	protected ref TLP_GunGameMap m_Map = new TLP_GunGameMap();
	protected Widget m_Root;
	protected Widget m_Banner;
	protected TextWidget m_Caption;
	protected TextWidget m_Value;
	protected Widget m_Notice;
	protected TextWidget m_NoticeText;
	protected Widget m_Vitals;
	protected Widget m_RadarFrame;
	protected CanvasWidget m_HeartIcon;
	protected Widget m_HealthFill;
	protected ref TLP_GunGameArsenal m_Kit = new TLP_GunGameArsenal();
	protected int m_iLastSound;
	protected IEntity m_VisionActor;
	// GG_ArenaColor.emat binds to this value, independently of the medical effect.
	protected static float s_fArenaSaturation = 1;
	protected static const int ARENA_COLOR_SLOT = 17;
	protected int m_iColorCamera = -1;
	protected float m_fGrey;
	protected float m_fDelay;
	protected ref TLP_GunGameLeaderboard m_Leaderboard = new TLP_GunGameLeaderboard();
	protected ref TLP_GunGameFeed m_Feed = new TLP_GunGameFeed();
	protected ref TLP_GunGameGuide m_Guide = new TLP_GunGameGuide();
	protected ref TLP_GunGameControls m_Controls = new TLP_GunGameControls();
	protected IEntity m_LastActor;
	protected int m_iLastStage = -1;
	protected int m_iEquipTicks;

	//------------------------------------------------------------------------------------------------
	void RetryEquip()
	{
		// Allow the inventory update to arrive before checking the hand slot.
		GetGame().GetCallqueue().Remove(RestartEquip);
		GetGame().GetCallqueue().CallLater(RestartEquip, 350);
	}

	//------------------------------------------------------------------------------------------------
	protected void RestartEquip()
	{
		m_iEquipTicks = 60;
	}

	//------------------------------------------------------------------------------------------------
	protected void DrawAssignedWeapon()
	{
		IEntity actor = GetGame().GetPlayerController().GetControlledEntity();
		if (!actor || !m_Kit.m_aStages.IsIndexValid(m_Leaderboard.m_iStage) || m_Leaderboard.m_iRespawn > 0)
			return;

		if (m_LastActor != actor || m_iLastStage != m_Leaderboard.m_iStage)
		{
			m_LastActor = actor;
			m_iLastStage = m_Leaderboard.m_iStage;
			m_iEquipTicks = 60;
		}

		if (m_iEquipTicks <= 0)
			return;

		m_iEquipTicks--;
		CharacterControllerComponent ctrl = CharacterControllerComponent.Cast(actor.FindComponent(CharacterControllerComponent));
		InventoryStorageManagerComponent storage = InventoryStorageManagerComponent.Cast(actor.FindComponent(InventoryStorageManagerComponent));
		if (!ctrl || !storage)
			return;

		TLP_GunGameStage stage = m_Kit.m_aStages[m_Leaderboard.m_iStage];
		IEntity weapon = TLP_GunGameKit.Find(storage, stage.m_sWeapon);
		BaseWeaponManagerComponent manager = ctrl.GetWeaponManagerComponent();
		if (weapon && manager && manager.GetCurrentWeapon() && manager.GetCurrentWeapon().GetOwner() == weapon)
		{
			m_iEquipTicks = 0;
			return;
		}

		if (weapon && m_iEquipTicks % 4 == 3)
			ctrl.TryEquipRightHandItem(weapon, EEquipItemType.EEquipTypeWeapon, true);

		if (!m_iEquipTicks)
			PrintFormat("Gun Game equip timed out %1 in storage %2", stage.m_sLabel, weapon != null, level: LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	void Publish(TLP_GunGameRound state, vector center, int radius, string scores, string winner, int now)
	{
		int seconds = Math.Max(0, Math.Ceil((state.m_iDeadline - now) * 0.001));
		bool changed;
		if (now >= m_iNextScan || m_vArena != center || m_iConnected != state.m_iConnected)
		{
			m_iNextScan = now + RADAR_UPDATE_MS;
			array<int> ids = {};
			array<string> coords = {};
			PlayerManager players = GetGame().GetPlayerManager();
			players.GetPlayers(ids);
			foreach (int id : ids)
			{
				IEntity body = players.GetPlayerControlledEntity(id);
				if (!body || !SCR_AIDamageHandling.IsAlive(body))
					continue;

				vector pos = body.GetOrigin();
				coords.Insert(Math.Round(pos[0]).ToString());
				coords.Insert(Math.Round(pos[2]).ToString());
				coords.Insert(id.ToString());
			}
			string points = string.Join(",", coords, true);
			changed = m_sPoints != points;
			m_sPoints = points;
		}
		string feed = string.Join("\n", state.m_Feed, true);
		if (!changed && m_iRadius == radius && center == m_vArena && m_iSerial == state.m_iFeedSerial && m_sFeed == feed && m_sAlert == state.m_sAlert && m_iConnected == state.m_iConnected
			&& scores == m_sScores && state.m_ePhase == m_iPhase && m_iSeconds == seconds && m_iRound == state.m_iRound && m_sWinner == winner)
			return;

		m_iSerial = state.m_iFeedSerial;
		m_sFeed = feed;
		m_sAlert = state.m_sAlert;
		m_iConnected = state.m_iConnected;
		m_iPhase = state.m_ePhase;
		m_iRound = state.m_iRound;
		m_iSeconds = seconds;
		m_sScores = scores;
		m_sWinner = winner;
		if (m_vArena != center || m_iRadius != radius)
			m_sRoads = TLP_GunGameRoads.Collect(center, radius);

		m_vArena = center;
		m_iRadius = radius;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	static void Write(Widget parent, string field, string value)
	{
		if (!parent)
			return;

		TextWidget label = TextWidget.Cast(parent.FindAnyWidget(field));
		if (label)
			label.SetText(value);
	}

	//------------------------------------------------------------------------------------------------
	protected void BindHUD()
	{
		m_Leaderboard.Bind(m_Root, m_Kit);
		m_Feed.Bind(m_Root);
		m_Banner = m_Root.FindAnyWidget("Banner");
		if (m_Banner)
		{
			m_Caption = TextWidget.Cast(m_Banner.FindAnyWidget("Caption"));
			m_Value = TextWidget.Cast(m_Banner.FindAnyWidget("Value"));
		}
		if (!m_Banner || !m_Caption || !m_Value)
			Print("Gun Game HUD: check Banner, Caption and Value.", LogLevel.WARNING);

		m_Notice = m_Root.FindAnyWidget("Notice");
		if (m_Notice)
			m_NoticeText = TextWidget.Cast(m_Notice.FindAnyWidget("Message"));
		if (!m_Notice || !m_NoticeText)
			Print("Gun Game HUD: check Notice and Message.", LogLevel.WARNING);

		m_RadarFrame = m_Root.FindAnyWidget("Radar");
		m_Vitals = m_Root.FindAnyWidget("Vitals");
		if (m_Vitals)
		{
			m_HeartIcon = CanvasWidget.Cast(m_Vitals.FindAnyWidget("Heart"));
			m_HealthFill = m_Vitals.FindAnyWidget("HealthFill");
		}
		if (!m_Vitals || !m_RadarFrame || !m_HeartIcon || !m_HealthFill)
		{
			Print("Gun Game HUD: check Radar, Vitals, Heart and HealthFill.", LogLevel.WARNING);
			if (m_Vitals)
				m_Vitals.SetVisible(false);
			m_Vitals = null;
		}
		m_fHealth = -1;
		m_fHeartWidth = 0;
	}

	protected void Banner(string caption, string value)
	{
		if (!m_Banner)
			return;

		m_Banner.SetVisible(!caption.IsEmpty());
		if (m_Caption)
			m_Caption.SetText(caption);
		if (m_Value)
			m_Value.SetText(value);
	}

	protected void UpdateMessages()
	{
		if (m_Notice && m_NoticeText)
		{
			m_Notice.SetVisible(m_iPhase == TLP_GunGamePhase.LIVE && !m_sAlert.IsEmpty());
			m_NoticeText.SetText(m_sAlert);
		}

		if (m_iPhase == TLP_GunGamePhase.COUNTDOWN)
		{
			m_iGoRound = m_iRound;
			if (m_iSeconds >= 1 && m_iSeconds <= 5 && (m_iTickRound != m_iRound || m_iTickSecond != m_iSeconds))
			{
				m_iTickRound = m_iRound;
				m_iTickSecond = m_iSeconds;
				AudioSystem.PlaySound("{B2FB4D9367203C12}worlds/TheLocalPub/GunGame_Eden/Audio/GG_Tick.wav");
			}
		}
		else if (m_iPhase == TLP_GunGamePhase.LIVE && m_iGoRound == m_iRound && m_iRound > 0)
		{
			m_iGoRound = 0;
			AudioSystem.PlaySound("{B2FB4D9367203C11}worlds/TheLocalPub/GunGame_Eden/Audio/coach_go_here.wav");
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Refresh()
	{
		if (!m_Root)
		{
			m_Root = GetGame().GetWorkspace().CreateWidgets("{D4E9291A782AEE79}worlds/TheLocalPub/GunGame_Eden/UI/GG_HUD.layout");
			if (!m_Root)
				return;

			BindHUD();
		}

		m_Controls.HideStockHUD();
		if (m_Leaderboard.Refresh(m_sScores, m_iRound))
			m_iLastStage = -1;

		UpdateMessages();
		m_Radar.Update(m_Root, m_vArena, m_sPoints, m_sRoads, m_iRadius);
		UpdateVitals();
		if (TLP_Live() && !m_Leaderboard.m_iRespawn && m_Leaderboard.m_iWarning > 0)
			m_Chime.Update(m_Root, m_Leaderboard.m_iWarning);
		else
			m_Chime.Reset();
		if (m_iPhase == TLP_GunGamePhase.WAITING)
		{
			if (m_iConnected < TLP_GunGameRound.MIN_PLAYERS)
				Banner("WAITING FOR PLAYERS", "2 players are required to play");
			else
				Banner("GUN GAME", "Preparing round");
		}
		else if (m_iPhase == TLP_GunGamePhase.COUNTDOWN)
			Banner("ROUND BEGINS IN", Math.Max(1, m_iSeconds).ToString());
		else if (m_iPhase == TLP_GunGamePhase.RESULT)
		{
			Banner("ROUND OVER", "Winner: " + m_sWinner);
			if (m_iLastSound != m_iRound)
			{
				m_iLastSound = m_iRound;
				AudioSystem.PlaySound("{B2FB4D9367203C13}worlds/TheLocalPub/GunGame_Eden/Audio/hitsound.wav");
			}
		}
		else if (m_Leaderboard.m_iRespawn > 0)
			Banner("RESPAWNING IN", m_Leaderboard.m_iRespawn.ToString());
		else if (m_Leaderboard.m_iWarning > 0)
			Banner("RETURN TO THE PLAY AREA", m_Leaderboard.m_iWarning.ToString());
		else
			Banner("", "");
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateVitals()
	{
		if (!m_Vitals)
			return;

		m_Vitals.SetVisible(m_RadarFrame.IsVisible());
		if (!m_Vitals.IsVisible())
			return;

		CanvasWidget icon = m_HeartIcon;
		float w, h;
		icon.GetScreenSize(w, h);
		if (w > 0 && w != m_fHeartWidth)
		{
			m_fHeartWidth = w;
			m_Heart.Clear();
			// Triangle fan from the heart's centre to its parametric outline.
			TriMeshDrawCommand heart = new TriMeshDrawCommand();
			heart.m_iColor = 0xFFFF4045;
			heart.m_Vertices = {0.5 * w, 0.45 * h};
			heart.m_Indices = {};
			for (int i; i < 40; i++)
			{
				float t = i * 2 * Math.PI / 40;
				float x = Math.Sin(t);
				float y = 13 * Math.Cos(t) - 5 * Math.Cos(2 * t) - 2 * Math.Cos(3 * t) - Math.Cos(4 * t);
				heart.m_Vertices.Insert((0.5 + 0.5 * x * x * x) * w);
				heart.m_Vertices.Insert((0.43 - y / 32) * h);
				heart.m_Indices.Insert(0);
				heart.m_Indices.Insert(1 + (i + 1) % 40);
				heart.m_Indices.Insert(1 + i);
			}
			m_Heart.Insert(heart);
			icon.SetDrawCommands(m_Heart);
		}

		IEntity actor = GetGame().GetPlayerController().GetControlledEntity();
		float fraction;
		if (actor && !m_Leaderboard.m_iRespawn)
		{
			TLP_GunGameDamageManagerComponent pool = TLP_GunGameDamageManagerComponent.Cast(actor.FindComponent(TLP_GunGameDamageManagerComponent));
			if (pool)
				fraction = pool.HealthFraction();
		}

		if (m_fHealth == fraction)
			return;

		m_fHealth = fraction;
		Widget fill = m_HealthFill;
		fill.SetVisible(fraction > 0);
		float height = 221 * fraction;
		FrameSlot.SetSizeY(fill, height);
		FrameSlot.SetPosY(fill, -9 - height);
	}

	protected void ClearArenaColor()
	{
		if (m_iColorCamera < 0)
			return;

		s_fArenaSaturation = 1;
		GetGame().GetWorld().SetCameraPostProcessEffect(m_iColorCamera, ARENA_COLOR_SLOT, PostProcessEffectType.None, "");
		m_iColorCamera = -1;
	}

	protected void UpdateVision(float dt)
	{
		IEntity actor = GetGame().GetPlayerController().GetControlledEntity();
		if (!actor || actor != m_VisionActor || !TLP_Live() || m_Leaderboard.m_iRespawn > 0 || SCR_EditorManagerEntity.IsOpenedInstance(false))
		{
			m_VisionActor = actor;
			m_fGrey = 0;
			ClearArenaColor();
			return;
		}

		if (m_Leaderboard.m_iWarning > 0)
			m_fGrey = Math.Min(1, Math.Max(1 - m_Leaderboard.m_iWarning * (1.0 / TLP_GunGameAO.GRACE_SECONDS), m_fGrey + dt / TLP_GunGameAO.GRACE_SECONDS));
		else
			m_fGrey = Math.Max(0, m_fGrey - dt * 0.4);

		if (m_fGrey <= 0)
		{
			ClearArenaColor();
			return;
		}

		BaseWorld world = actor.GetWorld();
		int camera = world.GetCurrentCameraId();
		if (camera != m_iColorCamera)
		{
			ClearArenaColor();
			if (camera < 0)
				return;

			m_iColorCamera = camera;
			world.SetCameraPostProcessEffect(camera, ARENA_COLOR_SLOT, PostProcessEffectType.Colors, "{BD7734A90DE68FF3}worlds/TheLocalPub/GunGame_Eden/UI/GG_ArenaColor.emat");
		}

		s_fArenaSaturation = 1 - m_fGrey;
	}

	override protected void EOnFrame(IEntity owner, float timeSlice)
	{
		PlayerController controller = GetGame().GetPlayerController();
		if (!controller || !GetGame().GetWorkspace())
			return;

		InputManager input = GetGame().GetInputManager();
		if (m_Controls.Apply(controller, m_iPhase))
			m_iLastStage = -1;

		m_Boundary.Update(timeSlice, controller.GetControlledEntity(), TLP_Live(), m_vArena, m_iRadius);
		m_Map.Update(m_vArena, m_iRadius);
		UpdateVision(timeSlice);
		m_Feed.Update(m_sFeed, m_iSerial, timeSlice);
		bool menu = m_Controls.BlockInventory(input);

		m_fDelay -= timeSlice;
		if (m_fDelay <= 0)
		{
			m_fDelay = 0.1;
			Refresh();
			m_Guide.Update(m_Leaderboard.m_iGuideDeadline);
			DrawAssignedWeapon();
		}

		bool eligible = !menu && m_iPhase == TLP_GunGamePhase.LIVE && !m_Leaderboard.m_iRespawn && !m_Leaderboard.m_iWarning;
		m_Leaderboard.UpdateVisibility(input, eligible, timeSlice);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (GetGame().InPlayMode() && !System.IsConsoleApp())
			SetEventMask(owner, EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnDelete(IEntity owner)
	{
		GetGame().GetCallqueue().Remove(RestartEquip);
		ClearArenaColor();
		m_Boundary.Clear();
		m_Map.Close();
		if (m_Root)
			m_Root.RemoveFromHierarchy();

		super.OnDelete(owner);
	}
}
