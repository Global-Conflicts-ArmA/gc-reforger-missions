//! Lists the extraction landing zones. A click sends the pickup call for that one.
class WADE_HC_LandingZoneDialog : SCR_ConfigurableDialogUi
{
	protected ref array<SCR_ButtonTextComponent> m_aLandingZoneButtons = {};

	protected static const ResourceName PRESETS = "{272BAC248318C3EC}worlds/Wade/HouseCall/HC_LandingZoneDialog.conf";
	protected static const string PRESET = "landing_zones";
	protected static const string BUTTON = "LandingZone";

	//------------------------------------------------------------------------------------------------
	static void Open()
	{
		if (!GetCurrentDialog())
			CreateFromPreset(PRESETS, PRESET, new WADE_HC_LandingZoneDialog());
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnMenuOpen(SCR_ConfigurableDialogUiPreset preset)
	{
		super.OnMenuOpen(preset);
		WADE_HC_AirliftComponent airlift = WADE_HC_AirliftComponent.GetInstance();
		if (!airlift)
			return;

		array<string> names = {};
		airlift.GetExtractionZones(names);
		foreach (int i, string name : names)
		{
			SCR_ButtonTextComponent button = SCR_ButtonTextComponent.GetButtonText(BUTTON + i.ToString(), m_wRoot);
			if (!button)
				break;

			button.SetText("LZ " + name);
			button.m_OnClicked.Insert(OnLandingZone);
			m_aLandingZoneButtons.Insert(button);
		}

		if (!m_aLandingZoneButtons.IsEmpty())
			GetGame().GetWorkspace().SetFocusedWidget(m_aLandingZoneButtons[0].GetRootWidget());
	}

	//------------------------------------------------------------------------------------------------
	protected void OnLandingZone(SCR_ButtonTextComponent button)
	{
		if (m_bIsClosing)
			return;

		WADE_HC_PickupRequestComponent request = WADE_HC_PickupRequestComponent.GetLocal();
		int index = m_aLandingZoneButtons.Find(button);
		if (request && index >= 0)
			request.Request(index);

		Close();
	}

	//------------------------------------------------------------------------------------------------
	//! Goes away when the crews are already on their way, or when the player can no longer talk to them.
	override void OnMenuUpdate(float tDelta)
	{
		super.OnMenuUpdate(tDelta);
		if (m_bIsClosing)
			return;

		WADE_HC_AirliftComponent airlift = WADE_HC_AirliftComponent.GetInstance();
		PlayerController controller = GetGame().GetPlayerController();
		if (!airlift || !controller || !airlift.CanCallPickup(controller.GetControlledEntity()))
			Close();
	}
}
