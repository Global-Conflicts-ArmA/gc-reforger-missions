[ComponentEditorProps(category: "GameScripted/Wade", description: "House Call: this person waits in a building, gives up when the platoon comes close, and can then be handcuffed and flown out.")]
class WADE_HC_CaptiveComponentClass : ScriptComponentClass
{
}

//! Goes on the character the platoon has to bring home. Runs on the server only. Surrender, handcuffs, escorting and
//! loading into a seat all come from the captives mod.
class WADE_HC_CaptiveComponent : ScriptComponent
{
	[Attribute("10", UIWidgets.EditBox, "Distance in meters at which this person gives up.", params: "1 100")]
	protected float m_fSurrenderDistance;

	[Attribute("", UIWidgets.Auto, "Names of entities at the places where this person can be held. One is picked at random for each game. Empty keeps the authored position.")]
	protected ref array<string> m_aPlaces;

	protected bool m_bSurrendered;
	protected bool m_bInCustody;
	protected int m_iLooseChecks;
	protected SCR_DamageManagerComponent m_VehicleDamage;

	protected static const int UPDATE_MS = 500;
	protected static const int LOOSE_CHECKS = 4;

	//------------------------------------------------------------------------------------------------
	protected CharacterControllerComponent GetController()
	{
		ChimeraCharacter person = ChimeraCharacter.Cast(GetOwner());
		if (!person)
			return null;

		return person.GetCharacterController();
	}

	//------------------------------------------------------------------------------------------------
	bool HasSurrendered()
	{
		return m_bSurrendered;
	}

	//------------------------------------------------------------------------------------------------
	bool IsInCustody()
	{
		return m_bInCustody;
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody is told which place it is.
	protected void MoveToRandomPlace()
	{
		array<IEntity> places = {};
		foreach (string name : m_aPlaces)
		{
			IEntity place = GetGame().GetWorld().FindEntityByName(name);
			if (place)
				places.Insert(place);
		}

		if (places.IsEmpty())
			return;

		vector transform[4];
		places[Math.RandomInt(0, places.Count())].GetWorldTransform(transform);
		ChimeraCharacter.Cast(GetOwner()).Teleport(transform);
	}

	//------------------------------------------------------------------------------------------------
	//! Stays in the room instead of running from the first shot.
	protected void HoldStill()
	{
		AIControlComponent control = AIControlComponent.Cast(GetOwner().FindComponent(AIControlComponent));
		if (control)
			control.DeactivateAI();
	}

	//------------------------------------------------------------------------------------------------
	//! False while unconscious, carried or already on the knees. Someone who was knocked out gives up again after waking up.
	protected bool CanSurrender(CharacterControllerComponent controller)
	{
		if (controller.IsUnconscious())
			return false;

		bool surrendered;
		GetGame().GetScriptModule().Call(controller, "ACE_Captives_HasSurrendered", false, surrendered);
		CompartmentAccessComponent access = ChimeraCharacter.Cast(GetOwner()).GetCompartmentAccessComponent();
		return !surrendered && access && !access.IsInCompartment() && !access.IsGettingIn() && !access.IsGettingOut();
	}

	//------------------------------------------------------------------------------------------------
	//! Someone who surrendered and was then handcuffed while unconscious wakes up without the tied pose, and nobody can
	//! lead him away. Tying him again brings the pose back.
	protected void KeepTied(CharacterControllerComponent controller)
	{
		bool captive;
		GetGame().GetScriptModule().Call(controller, "ACE_Captives_IsCaptive", false, captive);
		CompartmentAccessComponent access = ChimeraCharacter.Cast(GetOwner()).GetCompartmentAccessComponent();
		if (!captive || !access || controller.IsUnconscious() || access.IsInCompartment() || access.IsGettingIn() || access.IsGettingOut())
		{
			m_iLooseChecks = 0;
			return;
		}

		m_iLooseChecks++;
		if (m_iLooseChecks < LOOSE_CHECKS)
			return;

		m_iLooseChecks = 0;
		GetGame().GetScriptModule().Call(controller, "ACE_Captives_SetSurrender", false, null, false);
		GetGame().GetScriptModule().Call(controller, "ACE_Captives_SetCaptive", false, null, true);
	}

	//------------------------------------------------------------------------------------------------
	//! A destroyed vehicle turns into a wreck and deletes everyone inside, so he is put out next to it first.
	protected void WatchVehicle()
	{
		SCR_DamageManagerComponent damage;
		IEntity vehicle = CompartmentAccessComponent.GetVehicleIn(GetOwner());
		if (vehicle)
			damage = SCR_DamageManagerComponent.GetDamageManager(vehicle);

		if (damage == m_VehicleDamage)
			return;

		if (m_VehicleDamage)
			m_VehicleDamage.GetOnDamageStateChanged().Remove(OnVehicleDamaged);

		m_VehicleDamage = damage;
		if (m_VehicleDamage)
			m_VehicleDamage.GetOnDamageStateChanged().Insert(OnVehicleDamaged);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnVehicleDamaged(EDamageState state)
	{
		if (state != EDamageState.DESTROYED)
			return;

		CompartmentAccessComponent access = ChimeraCharacter.Cast(GetOwner()).GetCompartmentAccessComponent();
		if (access && access.GetCompartment())
			access.GetCompartment().EjectOccupant(true, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void Update()
	{
		WADE_HC_AirliftComponent airlift = WADE_HC_AirliftComponent.GetInstance();
		CharacterControllerComponent controller = GetController();
		if (!airlift || !controller)
			return;

		if (controller.IsDead())
		{
			airlift.RemoveGuest(GetOwner());
			airlift.RemoveBystander(GetOwner());
			airlift.ReportGuestLost();
			GetGame().GetCallqueue().Remove(Update);
			return;
		}

		airlift.AddBystander(GetOwner());
		WatchVehicle();
		if (m_bInCustody)
		{
			KeepTied(controller);
			return;
		}

		// The captives mod is not one of this addon's dependencies, so it is only called by name.
		bool captive;
		GetGame().GetScriptModule().Call(controller, "ACE_Captives_IsCaptive", false, captive);
		if (!captive && !airlift.IsRiding(GetOwner()))
		{
			if (CanSurrender(controller) && airlift.IsPlatoonWithin(GetOwner().GetOrigin(), m_fSurrenderDistance))
			{
				m_bSurrendered = true;
				GetGame().GetScriptModule().Call(controller, "ACE_Captives_SetSurrender", false, null, true);
			}

			return;
		}

		m_bInCustody = true;
		airlift.AddGuest(GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (!GetGame().InPlayMode() || !Replication.IsServer())
			return;

		GetGame().GetCallqueue().CallLater(MoveToRandomPlace, 500);
		GetGame().GetCallqueue().CallLater(HoldStill, 1000);
		GetGame().GetCallqueue().CallLater(Update, UPDATE_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().Remove(MoveToRandomPlace);
			GetGame().GetCallqueue().Remove(HoldStill);
			GetGame().GetCallqueue().Remove(Update);
		}

		if (m_VehicleDamage)
			m_VehicleDamage.GetOnDamageStateChanged().Remove(OnVehicleDamaged);

		super.OnDelete(owner);
	}
}
