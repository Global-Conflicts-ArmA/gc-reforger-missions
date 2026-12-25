class TLP_GunGameControls
{
	protected CharacterStaminaComponent m_Stamina;
	protected IEntity m_Controlled;
	protected int m_iAppliedPhase = -1;

	//------------------------------------------------------------------------------------------------
	bool Apply(PlayerController controller, int phase)
	{
		// Cache the controls actually applied. The guide can stay open across round start.
		bool enteredLive;
		int controlPhase = phase;
		if (GetGame().GetMenuManager().FindMenuByPreset(ChimeraMenuPreset.TLP_GunGameWelcome))
			controlPhase = TLP_GunGamePhase.WAITING;

		bool waiting = controlPhase == TLP_GunGamePhase.WAITING;
		bool locked = waiting || controlPhase == TLP_GunGamePhase.COUNTDOWN;
		IEntity actor = controller.GetControlledEntity();
		// Only the owning client can refund other costs such as jumping or vaulting.
		if (actor && actor != m_Controlled)
			m_Stamina = CharacterStaminaComponent.Cast(actor.FindComponent(CharacterStaminaComponent));
		if (actor && m_Stamina && m_Stamina.GetStamina() < 1)
			m_Stamina.AddStamina(1 - m_Stamina.GetStamina());

		if (actor && (locked || actor != m_Controlled || m_iAppliedPhase != controlPhase))
		{
			CharacterControllerComponent ctrl = CharacterControllerComponent.Cast(actor.FindComponent(CharacterControllerComponent));
			if (ctrl)
			{
				ctrl.SetDisableMovementControls(locked);
				ctrl.SetDisableWeaponControls(locked);
				ctrl.SetDisableViewControls(waiting);
				m_Controlled = actor;
				enteredLive = controlPhase == TLP_GunGamePhase.LIVE && m_iAppliedPhase != controlPhase;
				m_iAppliedPhase = controlPhase;
			}
		}

		if (!locked || GetGame().GetMenuManager().IsAnyMenuOpen() || SCR_EditorManagerEntity.IsOpenedInstance(false))
			return enteredLive;

		InputManager input = GetGame().GetInputManager();
		SCR_EditorManagerEntity editor = SCR_EditorManagerEntity.GetInstance();
		if (editor && !editor.IsLimited())
			input.ActivateContext("TLP_GunGameEditor");

		if (waiting)
			input.ActivateContext("TLP_GunGameWaiting");
		else
			input.ActivateContext("TLP_GunGameCountdown");

		return enteredLive;
	}

	//------------------------------------------------------------------------------------------------
	bool BlockInventory(InputManager input)
	{
		if (GetGame().GetMenuManager().FindMenuByPreset(ChimeraMenuPreset.Inventory20Menu))
			GetGame().GetMenuManager().CloseMenuByPreset(ChimeraMenuPreset.Inventory20Menu);

		bool menu = GetGame().GetMenuManager().IsAnyMenuOpen();
		if (!menu)
		{
			input.ResetAction("Inventory");
			input.ResetAction("CharacterDropItem");
			input.ResetAction("CharacterAction");
		}
		return menu;
	}

	//------------------------------------------------------------------------------------------------
	void HideStockHUD()
	{
		SCR_HUDManagerComponent hud = SCR_HUDManagerComponent.GetHUDManager();
		if (hud)
		{
			HideDisplay(hud.FindInfoDisplay(SCR_WeaponSwitchingBaseUI));
			#ifdef CSI_CoalitionSquadInterface
			HideDisplay(hud.FindInfoDisplay(CSI_HUD));
			#endif
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void HideDisplay(SCR_InfoDisplay display)
	{
		if (!display)
			return;

		Widget root = display.GetRootWidget();
		if (root)
		{
			root.SetOpacity(0);
			root.SetVisible(false);
		}
	}
}

//! Skip quick-slot initialization so TAB never opens the stock bar, even for one frame.
modded class SCR_WeaponSwitchingBaseUI
{
	//------------------------------------------------------------------------------------------------
	override event void OnStartDraw(IEntity owner)
	{
		if (GetGame().GetGameMode() && GetGame().GetGameMode().FindComponent(TLP_GunGameDisplayComponent))
		{
			Show(false, 0);
			return;
		}

		super.OnStartDraw(owner);
	}
}

//! Input contexts last one frame. Apply after the controller updates normal input and pause state.
modded class SCR_PlayerController
{
	protected float m_fTLPGuideEnd;
	protected bool m_bTLPGuideStarted;

	//------------------------------------------------------------------------------------------------
	void TLP_BeginGuide()
	{
		if (!Replication.IsServer() || m_bTLPGuideStarted)
			return;

		m_bTLPGuideStarted = true;
		m_fTLPGuideEnd = GetGame().GetWorld().GetWorldTime() + TLP_GunGameRound.GUIDE_MS;
	}

	//------------------------------------------------------------------------------------------------
	bool TLP_ReadingGuide()
	{
		return m_fTLPGuideEnd > GetGame().GetWorld().GetWorldTime();
	}

	//------------------------------------------------------------------------------------------------
	void TLP_CloseGuide()
	{
		Rpc(RpcAsk_TLP_CloseGuide);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_TLP_CloseGuide()
	{
		m_fTLPGuideEnd = 0;
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float timeSlice)
	{
		super.OnUpdate(timeSlice);
		if (GetGame().GetPlayerController() != this || !GetGame().GetGameMode())
			return;

		TLP_GunGameDisplayComponent game = TLP_GunGameDisplayComponent.Cast(GetGame().GetGameMode().FindComponent(TLP_GunGameDisplayComponent));
		if (game)
			game.ApplyPhaseControls(this);
	}
}
