[ComponentEditorProps(category: "GC Missions/Wade", description: "Into the Dust: radio messages, the black screen before the crash, the dusty colors and the smoke.")]
class WADE_ITD_ScreenComponentClass : SCR_BaseGameModeComponentClass
{
}

//! Into the Dust: what each player sees and hears. Add to the mission's GC_LobbyGameMode next to the director.
class WADE_ITD_ScreenComponent : SCR_BaseGameModeComponent
{
	[Attribute("", UIWidgets.ResourceNamePicker, "Color grading for the dust storm.", "emat")]
	protected ResourceName m_sColors;

	[Attribute("", UIWidgets.ResourceNamePicker, "Smoke column over burning tires and the wreck.", "ptc")]
	protected ResourceName m_sSmoke;

	[Attribute("", UIWidgets.ResourceNamePicker, "Dust blowing past the player.", "ptc")]
	protected ResourceName m_sDust;

	[Attribute("ITD_Tires_", UIWidgets.EditBox, "Names of the burning tire heaps without their number.")]
	protected string m_sTireHeaps;

	[RplProp()]
	protected bool m_bBlackout;

	[RplProp()]
	protected bool m_bWreckBurns;

	[RplProp()]
	protected vector m_vWreck;

	protected Widget m_wBlackout;
	protected Widget m_wRadio;
	protected ref array<string> m_aLines = {};
	protected ref array<float> m_aLineTimes = {};
	protected ParticleEffectEntity m_WreckSmoke;
	protected ParticleEffectEntity m_Dust;
	protected int m_iGradedCamera = -1;
	protected bool m_bTiresLit;

	protected static const ResourceName BLACKOUT_LAYOUT = "{C55B5D3E0E3C29EF}UI/layouts/Wade/WADE_ITD_Blackout.layout";
	protected static const ResourceName RADIO_LAYOUT = "{FBB49DDEFB0E418F}UI/layouts/Wade/WADE_ITD_Radio.layout";
	protected static const ResourceName EXPLOSION = "{7406A7D9F088C38D}Particles/Vehicle/Helicopter/Helicopter_Explosion.ptc";
	protected static const ResourceName EXPLOSION_SOUND = "{9D94BEBA8AA8A997}Sounds/Particles/Logistics/Explosion/Fuel/Particles_Explosions_Fuel_Large.acp";
	protected static const ResourceName BEEP = "{65D24AA0B5B47F92}Sounds/UI/Samples/Menu/UI_HUD_Notification.wav";
	protected static const int UPDATE_MS = 250;
	protected static const int COLORS_PRIORITY = 3;
	protected static const float LINE_SECONDS = 25;
	protected static const int LINE_LIMIT = 6;
	protected static const float CRASH_SOUND_RADIUS = 10;

	//------------------------------------------------------------------------------------------------
	void SetBlackout(bool on)
	{
		m_bBlackout = on;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	void SetWreck(vector place)
	{
		m_vWreck = place;
		m_bWreckBurns = true;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! A radio message on the screens of one side.
	void Say(FactionKey faction, string text)
	{
		ShowLine(faction, text);
		Rpc(ShowLine, faction, text);
	}

	//------------------------------------------------------------------------------------------------
	void Explode(vector place)
	{
		ShowExplosion(place);
		Rpc(ShowExplosion, place);
	}

	//------------------------------------------------------------------------------------------------
	void CrashSound(vector place)
	{
		PlayCrashSound(place);
		Rpc(PlayCrashSound, place);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void ShowLine(FactionKey faction, string text)
	{
		IEntity player = SCR_PlayerController.GetLocalControlledEntity();
		if (RplSession.Mode() == RplMode.Dedicated || WADE_ITD_Tools.GetFaction(player) != faction)
			return;

		m_aLines.Insert(text);
		m_aLineTimes.Insert(GetGame().GetWorld().GetWorldTime());
		if (m_aLines.Count() > LINE_LIMIT)
		{
			m_aLines.RemoveOrdered(0);
			m_aLineTimes.RemoveOrdered(0);
		}

		AudioSystem.PlaySound(BEEP);
		DrawLines();
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void ShowExplosion(vector place)
	{
		if (RplSession.Mode() == RplMode.Dedicated)
			return;

		SpawnEffect(EXPLOSION, place);
		PlayExplosionSound(place);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void PlayCrashSound(vector place)
	{
		IEntity player = SCR_PlayerController.GetLocalControlledEntity();
		if (RplSession.Mode() != RplMode.Dedicated && player && vector.Distance(player.GetOrigin(), place) < CRASH_SOUND_RADIUS)
			PlayExplosionSound(place);
	}

	//------------------------------------------------------------------------------------------------
	protected void PlayExplosionSound(vector place)
	{
		vector transform[4];
		Math3D.MatrixIdentity4(transform);
		transform[3] = place;
		AudioSystem.PlayEvent(EXPLOSION_SOUND, "SOUND_EXPLOSION", transform);
	}

	//------------------------------------------------------------------------------------------------
	protected ParticleEffectEntity SpawnEffect(ResourceName effect, vector place, IEntity parent = null)
	{
		if (effect.IsEmpty())
			return null;

		ParticleEffectEntitySpawnParams params = new ParticleEffectEntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = place;
		params.FollowParent = parent;
		return ParticleEffectEntity.SpawnParticleEffect(effect, params);
	}

	//------------------------------------------------------------------------------------------------
	protected void DrawLines()
	{
		if (!m_wRadio)
			m_wRadio = GetGame().GetWorkspace().CreateWidgets(RADIO_LAYOUT);

		if (!m_wRadio)
			return;

		string text;
		foreach (string line : m_aLines)
		{
			if (!text.IsEmpty())
				text += "\n";

			text += line;
		}

		TextWidget widget = TextWidget.Cast(m_wRadio.FindAnyWidget("RadioText"));
		if (widget)
			widget.SetText(text);

		m_wRadio.SetVisible(!text.IsEmpty());
	}

	//------------------------------------------------------------------------------------------------
	protected void DropOldLines()
	{
		float now = GetGame().GetWorld().GetWorldTime();
		bool changed;
		while (!m_aLineTimes.IsEmpty() && now - m_aLineTimes[0] > LINE_SECONDS * 1000)
		{
			m_aLines.RemoveOrdered(0);
			m_aLineTimes.RemoveOrdered(0);
			changed = true;
		}

		if (changed)
			DrawLines();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateBlackout(IEntity player)
	{
		bool wanted = m_bBlackout && WADE_ITD_Passengers.IsOne(player, "ITD_Delta");
		if (wanted == (m_wBlackout != null))
			return;

		if (wanted)
		{
			m_wBlackout = GetGame().GetWorkspace().CreateWidgets(BLACKOUT_LAYOUT);
			return;
		}

		m_wBlackout.RemoveFromHierarchy();
		m_wBlackout = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Every camera has its own effects, and a player changes cameras often.
	protected void UpdateColors()
	{
		int camera = GetGame().GetWorld().GetCurrentCameraId();
		if (camera == m_iGradedCamera || m_sColors.IsEmpty())
			return;

		m_iGradedCamera = camera;
		GetGame().GetWorld().SetCameraPostProcessEffect(camera, COLORS_PRIORITY, PostProcessEffectType.Colors, m_sColors);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateSmoke(IEntity player)
	{
		if (!m_bTiresLit)
		{
			m_bTiresLit = true;
			for (int i = 1; i <= 13; i++)
			{
				IEntity heap = GetGame().GetWorld().FindEntityByName(m_sTireHeaps + i);
				if (heap)
					SpawnEffect(m_sSmoke, heap.GetOrigin());
			}
		}

		if (m_bWreckBurns && !m_WreckSmoke)
			m_WreckSmoke = SpawnEffect(m_sSmoke, m_vWreck);

		if (player && !m_Dust)
			m_Dust = SpawnEffect(m_sDust, player.GetOrigin(), player);
	}

	//------------------------------------------------------------------------------------------------
	protected void Update()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return;

		IEntity player = SCR_PlayerController.GetLocalControlledEntity();
		UpdateBlackout(player);
		UpdateColors();
		UpdateSmoke(player);
		DropOldLines();
	}

	//------------------------------------------------------------------------------------------------
	override void OnWorldPostProcess(World world)
	{
		super.OnWorldPostProcess(world);
		if (SCR_Global.IsEditMode() || RplSession.Mode() == RplMode.Dedicated)
			return;

		GetGame().GetCallqueue().CallLater(Update, UPDATE_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		GetGame().GetCallqueue().Remove(Update);
		if (m_wBlackout)
			m_wBlackout.RemoveFromHierarchy();

		if (m_wRadio)
			m_wRadio.RemoveFromHierarchy();

		super.OnDelete(owner);
	}
}
