[ComponentEditorProps(category: "GC Missions/ToySoldiers")]
class TLP_CTFComponentClass : SCR_BaseGameModeComponentClass
{
}

class TLP_CTFComponent : SCR_BaseGameModeComponent
{
	[Attribute("RHS_AFRF")]
	protected string m_sRedFaction;
	[Attribute("US")]
	protected string m_sBlueFaction;

	// Carrier is 0 at home, -1 on the ground, or the controlling player ID.
	[RplProp()]
	protected int m_iRedCarrier;
	[RplProp()]
	protected int m_iBlueCarrier;
	[RplProp()]
	protected vector m_vRedDrop;
	[RplProp()]
	protected vector m_vBlueDrop;
	[RplProp()]
	protected int m_iRedScore;
	[RplProp()]
	protected int m_iBlueScore;

	protected IEntity m_Stands[2];
	protected IEntity m_Flags[2];
	protected static const float PICKUP_RADIUS = 1.25;
	protected ref array<int> m_PlayerIds = {};
	protected IEntity m_Bodies[2];
	protected vector m_LastPosition[2];
	protected float m_ReturnTime[2];
	protected bool m_bReady;
	protected bool m_bFinished;
	protected Widget m_Hud;
	protected ref TLP_FlagIndicator m_RedStand;
	protected ref TLP_FlagIndicator m_BlueStand;
	protected int m_iSeenRed;
	protected int m_iSeenBlue;
	protected float m_fNoticeUntil;
	protected static const int START_SECONDS = 15;
	protected int m_iLastCountdown = START_SECONDS + 1;
	protected static const int TARGET = 3;
	protected static const int RETURN_MS = 20000;

	//------------------------------------------------------------------------------------------------
	//! Negative outside GAME. All peers use the same phase start, including late joins.
	protected int StartSeconds()
	{
		GC_LobbyManager lobby = GC_LobbyManager.GetManager();
		if (!lobby || lobby.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return -1;

		float elapsed = lobby.GetPhaseElapsedTime();
		if (elapsed < 0)
			return START_SECONDS;

		return Math.Max(0, Math.Ceil(START_SECONDS - elapsed));
	}

	//------------------------------------------------------------------------------------------------
	protected ResourceName CountdownSample(int seconds)
	{
		switch (seconds)
		{
			case 10: return "{7D10B164CFAC0110}worlds/TheLocalPub/ToySoldiers/Audio/announcer_begins_10sec.wav";
			case 5: return "{7D10B164CFAC0105}worlds/TheLocalPub/ToySoldiers/Audio/announcer_begins_5sec.wav";
			case 4: return "{7D10B164CFAC0104}worlds/TheLocalPub/ToySoldiers/Audio/announcer_begins_4sec.wav";
			case 3: return "{7D10B164CFAC0103}worlds/TheLocalPub/ToySoldiers/Audio/announcer_begins_3sec.wav";
			case 2: return "{7D10B164CFAC0102}worlds/TheLocalPub/ToySoldiers/Audio/announcer_begins_2sec.wav";
			case 0: return "{7D10B164CFAC0302}worlds/TheLocalPub/ToySoldiers/Audio/coach_go_here.wav";
			case 1: return "{7D10B164CFAC0101}worlds/TheLocalPub/ToySoldiers/Audio/announcer_begins_1sec.wav";
		}
		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! Movement is a per-frame context. GC can hand off a slotted character
	//! during the countdown with general controls active but movement missing.
	protected void EnableFootMovement()
	{
		InputManager input = GetGame().GetInputManager();
		if (!input || input.IsContextActive("CharacterMovementContext") || !input.IsActionActive("CharacterFire") || GetGame().GetMenuManager().GetTopMenu())
			return;

		PlayerController pc = GetGame().GetPlayerController();
		if (!pc)
			return;
		ChimeraCharacter body = ChimeraCharacter.Cast(pc.GetControlledEntity());
		if (!body)
			return;
		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(body.GetCharacterController());
		if (!controller || controller.IsDead() || controller.IsUnconscious() || controller.SCR_GetDisableMovementControls())
			return;
		CompartmentAccessComponent access = CompartmentAccessComponent.Cast(body.FindComponent(CompartmentAccessComponent));
		if (access && access.IsInCompartment())
			return;
		input.ActivateContext("CharacterMovementContext");
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateStart(int seconds)
	{
		if (seconds > 0)
		{
			// One frame only. Never overwrite the player's bindings or other GC locks.
			InputManager input = GetGame().GetInputManager();
			if (input)
				input.ActivateContext("TLP_ToySoldiersCountdown");
		}

		else
			EnableFootMovement();

		if (seconds >= m_iLastCountdown)
			return;
		// Joining a match already in progress must not replay the whistle.
		bool lateJoin = seconds == 0 && m_iLastCountdown > START_SECONDS;
		m_iLastCountdown = seconds;
		if (lateJoin)
			return;
		ResourceName sample = CountdownSample(seconds);
		if (!sample.IsEmpty())
			GC_AdminMessagePopupComponent.PlayNotificationSound(sample, 1.0);
	}

	//------------------------------------------------------------------------------------------------
	protected int Carrier(int index)
	{
		if (index == 0)
			return m_iRedCarrier;
		return m_iBlueCarrier;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetCarrier(int index, int playerId)
	{
		if (index == 0)
			m_iRedCarrier = playerId;
		else
			m_iBlueCarrier = playerId;
		if (playerId <= 0)
			m_Bodies[index] = null;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	protected vector Position(int index)
	{
		if (Carrier(index) == 0)
			return m_Stands[index].GetOrigin();
		if (index == 0)
			return m_vRedDrop;
		return m_vBlueDrop;
	}

	//------------------------------------------------------------------------------------------------
	protected int Side(IEntity user)
	{
		ChimeraCharacter body = ChimeraCharacter.Cast(user);
		if (!body || !body.GetCharacterController() || body.GetCharacterController().IsDead())
			return -1;
		FactionAffiliationComponent affiliation = FactionAffiliationComponent.Cast(user.FindComponent(FactionAffiliationComponent));
		if (!affiliation || !affiliation.GetAffiliatedFaction())
			return -1;
		string key = affiliation.GetAffiliatedFaction().GetFactionKey();
		if (key == m_sRedFaction)
			return 0;
		if (key == m_sBlueFaction)
			return 1;
		return -1;
	}

	//------------------------------------------------------------------------------------------------
	protected void NotifyCarrier(int playerId, bool pickup)
	{
		if (playerId <= 0)
			return;

		GC_LobbyPlayerController controller = GC_LobbyPlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (controller)
			controller.TLP_SendFlagSound(pickup);
	}

	//------------------------------------------------------------------------------------------------
	protected void Drop(int index, float now)
	{
		int previousCarrier = Carrier(index);
		if (index == 0)
			m_vRedDrop = m_LastPosition[index];
		else
			m_vBlueDrop = m_LastPosition[index];
		m_ReturnTime[index] = now + RETURN_MS;
		SetCarrier(index, -1);
		NotifyCarrier(previousCarrier, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void PlayScoreSound()
	{
		if (!System.IsConsoleApp())
			GC_AdminMessagePopupComponent.PlayNotificationSound("{7D10B164CFAC0301}worlds/TheLocalPub/ToySoldiers/Audio/scored.wav", 1.0);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_TLPScoreSound()
	{
		if (!Replication.IsServer())
			PlayScoreSound();
	}

	//------------------------------------------------------------------------------------------------
	protected void Score(int index)
	{
		// A dropped flag (-1) is away just like one carried by an opponent.
		if (Carrier(1 - index) != 0 || Carrier(index) <= 0 || m_bFinished)
			return;

		string winner = "RED";
		string key = m_sRedFaction;
		if (index == 0)
		{
			m_iBlueScore++;
			winner = "BLU";
			key = m_sBlueFaction;
		}
		else
			m_iRedScore++;
		SetCarrier(index, 0);
		// Send the winning point before GC switches to postgame and removes the HUD.
		PlayScoreSound();
		Rpc(RpcDo_TLPScoreSound);
		if (m_iBlueScore < TARGET && m_iRedScore < TARGET)
			return;
		m_bFinished = true;
		SetCarrier(1 - index, 0);
		array<string> winners = {key};
		SCR_GameModeEndData result = GC_MissionResult.Build(1, winners);
		if (result)
			GC_LobbyManager.GetManager().EnterPostGame(result, winner + " wins!", false, winner + " wins!");
	}

	//------------------------------------------------------------------------------------------------
	//! Server only. Use the same touch radius at home and after a drop.
	protected void CheckPickups()
	{
		if (m_bFinished || (m_iRedCarrier > 0 && m_iBlueCarrier > 0))
			return;

		PlayerManager players = GetGame().GetPlayerManager();
		m_PlayerIds.Clear();
		players.GetPlayers(m_PlayerIds);
		foreach (int id : m_PlayerIds)
		{
			if (id <= 0)
				continue;
			ChimeraCharacter body = ChimeraCharacter.Cast(players.GetPlayerControlledEntity(id));
			if (!body)
				continue;

			for (int index = 0; index < 2; index++)
			{
				if (Carrier(index) > 0 || vector.Distance(body.GetOrigin(), Position(index)) > PICKUP_RADIUS)
					continue;
				if (Side(body) != 1 - index || body.GetCharacterController().IsUnconscious())
					continue;

				m_Bodies[index] = body;
				m_LastPosition[index] = body.GetOrigin();
				m_ReturnTime[index] = 0;
				SetCarrier(index, id);
				NotifyCarrier(id, true);
				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void TickFlag(int index, float now)
	{
		int playerId = Carrier(index);
		if (playerId == 0 || m_bFinished)
			return;
		if (playerId == -1)
		{
			if (now >= m_ReturnTime[index])
				SetCarrier(index, 0);
			return;
		}
		IEntity body = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
		if (!body || body != m_Bodies[index])
		{
			// A disconnect may delete the entity before the next game-mode frame.
			if (m_Bodies[index])
				m_LastPosition[index] = m_Bodies[index].GetOrigin();
			Drop(index, now);
			return;
		}
		m_LastPosition[index] = body.GetOrigin();
		if (Side(body) != 1 - index)
		{
			Drop(index, now);
			return;
		}
		ChimeraCharacter character = ChimeraCharacter.Cast(body);
		if (character.GetCharacterController().IsUnconscious())
			return;
		vector delta = body.GetOrigin() - m_Stands[1 - index].GetOrigin();
		if (Math.AbsFloat(delta[1]) < 1.25 && delta[0]*delta[0] + delta[2]*delta[2] <= 6.25)
			Score(index);
	}

	// The game mode replicates possession, never a client-provided score or position.
	protected void PresentFlag(int index)
	{
		IEntity flag = m_Flags[index];
		if (!flag)
			return;
		vector transform[4];
		Math3D.MatrixIdentity4(transform);
		int playerId = Carrier(index);
		if (playerId > 0)
		{
			IEntity body = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
			if (!body)
			{
				flag.SetOrigin(m_Stands[index].GetOrigin() - "0 50 0");
				return;
			}
			body.GetWorldTransform(transform);
			transform[3] = body.CoordToParent("0.23 0.62 -0.28");
		}
		else
		{
			transform[3] = Position(index);
			if (flag.GetOrigin() == transform[3] && flag.GetAngles() == "0 0 0")
				return;
		}
		flag.SetTransform(transform);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateHud(float now, int seconds)
	{
		if (!m_Hud)
		{
			m_Hud = GetGame().GetWorkspace().CreateWidgets("{F0DA2613D5428921}UI/TheLocalPub/ToySoldiers/Capture.layout");
			if (!m_Hud)
				return;
			m_RedStand = new TLP_FlagIndicator(m_Hud.FindAnyWidget("RedStand"), 0xffff6253, 0xffae322a);
			m_BlueStand = new TLP_FlagIndicator(m_Hud.FindAnyWidget("BlueStand"), 0xff49b2ff, 0xff1863ab);
			m_iSeenRed = m_iRedScore;
			m_iSeenBlue = m_iBlueScore;
			TextWidget.Cast(m_Hud.FindAnyWidget("RedScore")).SetText(m_iRedScore.ToString());
			TextWidget.Cast(m_Hud.FindAnyWidget("BlueScore")).SetText(m_iBlueScore.ToString());
		}
		m_RedStand.Update(m_iRedCarrier == 0);
		m_BlueStand.Update(m_iBlueCarrier == 0);
		if (m_iSeenRed != m_iRedScore || m_iSeenBlue != m_iBlueScore)
		{
			string team = "BLU";
			if (m_iSeenRed != m_iRedScore)
				team = "RED";
			string notice = team + " captured the flag!";
			if (m_iSeenRed != m_iRedScore && m_iSeenBlue != m_iBlueScore)
				notice = "RED and BLU captured the flags!";
			m_iSeenRed = m_iRedScore;
			m_iSeenBlue = m_iBlueScore;
			TextWidget.Cast(m_Hud.FindAnyWidget("RedScore")).SetText(m_iRedScore.ToString());
			TextWidget.Cast(m_Hud.FindAnyWidget("BlueScore")).SetText(m_iBlueScore.ToString());
			if (m_iRedScore == TARGET || m_iBlueScore == TARGET)
				notice = team + " captured the flag and wins!";
			TextWidget.Cast(m_Hud.FindAnyWidget("Notice")).SetText(notice);
			m_fNoticeUntil = now + 3400;
		}
		TextWidget noticeText = TextWidget.Cast(m_Hud.FindAnyWidget("Notice"));
		if (seconds > 0)
			noticeText.SetText("Mission begins in " + seconds.ToString());
		bool showBanner = seconds > 0 || now < m_fNoticeUntil;
		m_Hud.FindAnyWidget("Banner").SetVisible(showBanner);
		noticeText.SetVisible(showBanner);
	}

	//------------------------------------------------------------------------------------------------
	protected bool Resolve()
	{
		BaseWorld world = GetGame().GetWorld();
		m_Stands[0] = world.FindEntityByName("Red_Flagstand");
		m_Stands[1] = world.FindEntityByName("Blue_Flagstand");
		m_Flags[0] = world.FindEntityByName("TS_RED_Flag");
		m_Flags[1] = world.FindEntityByName("TS_BLU_Flag");
		return m_Stands[0] && m_Stands[1] && m_Flags[0] && m_Flags[1];
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnFrame(IEntity owner, float timeSlice)
	{
		int seconds = StartSeconds();
		if (seconds < 0)
		{
			m_iLastCountdown = START_SECONDS + 1;
			if (m_Hud)
			{
				m_Hud.RemoveFromHierarchy();
				m_Hud = null;
				m_RedStand = null;
				m_BlueStand = null;
			}
			return;
		}

		float now = GetGame().GetWorld().GetWorldTime();
		// Presentation and input must not depend on flag entities streaming in.
		if (!System.IsConsoleApp())
		{
			UpdateStart(seconds);
			UpdateHud(now, seconds);
		}

		if (!m_bReady)
		{
			m_bReady = Resolve();
			if (!m_bReady)
				return;
		}
		if (seconds == 0 && Replication.IsServer())
		{
			TickFlag(0, now);
			TickFlag(1, now);
			CheckPickups();
		}
		PresentFlag(0);
		PresentFlag(1);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (!SCR_Global.IsEditMode())
			SetEventMask(owner, EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (m_Hud)
			m_Hud.RemoveFromHierarchy();
		super.OnDelete(owner);
	}
}

//! Use the player's controller so death can still deliver the drop cue after body handoff.
modded class GC_LobbyPlayerController
{
	void TLP_SendFlagSound(bool pickup)
	{
		if (Replication.IsServer())
			Rpc(TLP_RpcDoFlagSound, pickup);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void TLP_RpcDoFlagSound(bool pickup)
	{
		if (System.IsConsoleApp() || GetGame().GetPlayerController() != this)
			return;

		ResourceName sample = "{7D10B164CFAC0202}worlds/TheLocalPub/ToySoldiers/Audio/item_default_drop.wav";
		if (pickup)
			sample = "{7D10B164CFAC0201}worlds/TheLocalPub/ToySoldiers/Audio/item_default_pickup.wav";
		GC_AdminMessagePopupComponent.PlayNotificationSound(sample, 1.0);
	}
}

//! Draw once per state or size change. The stand is always present.
class TLP_FlagIndicator
{
	protected CanvasWidget m_Canvas;
	protected ref array<ref CanvasWidgetCommand> m_Shapes = {};
	protected float m_Size;
	protected bool m_Home;
	protected int m_Light;
	protected int m_Shade;

	void TLP_FlagIndicator(Widget canvas, int light, int shade)
	{
		m_Canvas = CanvasWidget.Cast(canvas);
		m_Light = light;
		m_Shade = shade;
	}

	//------------------------------------------------------------------------------------------------
	protected void Fill(int color, array<float> points)
	{
		PolygonDrawCommand shape = new PolygonDrawCommand();
		shape.m_iColor = color;
		shape.m_Vertices = points;
		m_Shapes.Insert(shape);
	}

	//------------------------------------------------------------------------------------------------
	protected void Disc(float y, float radius, float depth, int color)
	{
		array<float> points = {};
		for (int i = 0; i < 40; i++)
		{
			float angle = i * Math.PI2 / 40;
			points.Insert((38 + radius * Math.Cos(angle)) * m_Size);
			points.Insert((y + depth * Math.Sin(angle)) * m_Size);
		}
		Fill(color, points);
	}

	//------------------------------------------------------------------------------------------------
	void Update(bool home)
	{
		if (!m_Canvas)
			return;
		float width, height;
		m_Canvas.GetScreenSize(width, height);
		float s = Math.Min(width, height) / 76.0;
		if (s <= 0 || (s == m_Size && home == m_Home))
			return;

		m_Size = s;
		m_Home = home;
		m_Shapes = {};
		Disc(59, 25, 8.5, m_Shade);
		Disc(55, 25, 8.5, m_Light);
		Disc(55, 20, 5.5, m_Shade);
		if (home)
		{
			array<float> pole = {36*s, 11*s, 40*s, 11*s, 40*s, 56*s, 36*s, 56*s};
			array<float> cloth = {39*s, 13*s, 55*s, 10*s, 55*s, 30*s, 39*s, 33*s};
			array<float> fold = {55*s, 10*s, 67*s, 14*s, 67*s, 34*s, 55*s, 30*s};
			Fill(0xfffff2de, pole);
			Fill(m_Light, cloth);
			Fill(m_Shade, fold);
		}
		m_Canvas.SetDrawCommands(m_Shapes);
	}
}
