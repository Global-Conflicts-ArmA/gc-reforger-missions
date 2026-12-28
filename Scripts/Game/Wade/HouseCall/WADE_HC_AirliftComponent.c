//! What the helicopters are doing, in the order of the mission.
enum WADE_HC_EAirliftState
{
	PARKED,
	BOARDING,
	INBOUND,
	DROPOFF,
	RETURNING,
	ON_CALL,
	PICKUP,
	LOADING,
	HOMEBOUND,
	LANDED,
	GROUNDED
}

//! What a helicopter does on its own, for people who join late, while the others wait for the call.
enum WADE_HC_ELoneFlight
{
	NONE,
	STARTING,
	GOING_IN,
	DROPPING,
	GOING_BACK,
	FOLLOWING
}

//! One helicopter and what the crew chief remembers about it.
class WADE_HC_AirliftBird
{
	int m_iNumber;
	WADE_HC_FlightComponent m_Flight;
	bool m_bLost;
	float m_fLanded;
	float m_fEmpty;
	WADE_HC_ELoneFlight m_eLone;
	//! Seconds it has been waiting for a gap in the traffic.
	float m_fHeld;
	//! Nobody sat in it at some point since it landed at home, so whoever sits in it now wants to go out.
	bool m_bEmptied;

	//------------------------------------------------------------------------------------------------
	bool IsStandingAtLandingZone()
	{
		return !m_bLost && !m_Flight.IsFlying() && m_Flight.IsAtLandingZone();
	}

	//------------------------------------------------------------------------------------------------
	bool IsStandingAtHome()
	{
		return !m_bLost && !m_Flight.IsFlying() && !m_Flight.IsAtLandingZone();
	}
}

//! A passenger who cannot be hurt right now, and how long ago the ride ended.
class WADE_HC_ShieldedPassenger
{
	IEntity m_Person;
	float m_fOut;
}

[ComponentEditorProps(category: "GC Missions/Wade", description: "House Call: the Little Bird crews. They wait for the platoon, fly it in, go home, and come back when the JTAC calls.")]
class WADE_HC_AirliftComponentClass : GC_MissionRadioCallComponentClass
{
}

//! Add to the mission's GC_LobbyGameMode. The server runs the crews; clients only know the state, which
//! decides what the button in the JTAC's radio menu does.
class WADE_HC_AirliftComponent : GC_MissionRadioCallComponent
{
	[Attribute("", UIWidgets.EditBox, "Names of the helicopters, in the order they lift off.")]
	protected ref array<string> m_aBirdNames;

	[Attribute("RHS_USAF", UIWidgets.EditBox, "Faction whose players ride along.")]
	protected FactionKey m_sFaction;

	[Attribute("Sparrow", UIWidgets.EditBox, "Callsign of the crews.")]
	protected string m_sCallsign;

	[Attribute("40", UIWidgets.EditBox, "Distance in meters at which a waiting crew notices the platoon and starts the engine.", params: "5 200")]
	protected float m_fNoticeRadius;

	[Attribute("3", UIWidgets.EditBox, "Seconds everyone must sit still before lift-off.", params: "0 30")]
	protected float m_fSeatedSeconds;

	[Attribute("60", UIWidgets.EditBox, "Seconds on the landing zone after which a passenger still in the seat is put out.", params: "10 600")]
	protected float m_fDropoffSeconds;

	[Attribute("10", UIWidgets.EditBox, "Seconds after getting out during which a passenger still cannot be hurt.", params: "0 60")]
	protected float m_fShieldSeconds;

	[Attribute("120", UIWidgets.EditBox, "Seconds after the match starts before the first lift-off. Use the length of the setup zone.", params: "0 3600")]
	protected float m_fSetupSeconds;

	[Attribute("7", UIWidgets.EditBox, "Seconds the attack helicopters lift off ahead of the transports on the way in.", params: "0 60")]
	protected float m_fHeadStart;

	[Attribute("insertion", UIWidgets.EditBox, "Key of the briefing parameter with the landing zone for the way in.")]
	protected string m_sInsertionKey;

	[Attribute("", UIWidgets.EditBox, "Landing zones a player can choose from when calling for the pickup.")]
	protected ref array<string> m_aExtractionZones;

	[Attribute("HC_Extraction_", UIWidgets.EditBox, "Start of the names of the map markers that show the chosen landing zone for the pickup.")]
	protected string m_sExtractionMarker;

	[RplProp()]
	protected int m_iState;

	protected ref array<ref WADE_HC_AirliftBird> m_aBirds = {};
	protected bool m_bClock;
	protected float m_fTouchdown;
	protected float m_fDeparture;
	protected ref array<WADE_HC_AirCoverComponent> m_aCovers = {};
	protected ref array<IEntity> m_aGuests = {};
	protected ref array<IEntity> m_aBystanders = {};
	protected ref array<ref WADE_HC_ShieldedPassenger> m_aShielded = {};
	protected float m_fStateTime;
	protected float m_fSeated;
	protected float m_fCountdown;
	protected float m_fReminder;
	protected int m_iAboard;
	protected int m_iMissing;
	protected bool m_bCalled;
	protected bool m_bWarned;
	protected bool m_bGuestLost;
	protected string m_sExtraction;
	protected Widget m_wHint;
	protected string m_sHint;

	protected static const ResourceName HINT_LAYOUT = "{7D21C5E08B93F4A6}UI/layouts/Wade/WADE_HC_RadioHint.layout";
	//! GC Lobby's own key for calling something from the radio menu.
	protected static const string RADIO_BUTTON = "GC_OffMapArtilleryMenu";
	protected static const int UPDATE_MS = 200;
	protected static const float UPDATE_SECONDS = 0.2;
	//! Passengers this close to the helipads are home already and are not waited for at the landing zone.
	protected static const float HOME_RADIUS = 300;
	//! Seconds an empty helicopter waits so that nobody is under the skids.
	protected static const float CLEAR_SECONDS = 2;
	//! Seconds after which an engine that will not start counts as broken.
	protected static const float START_LIMIT = 90;
	protected static const float SHUTDOWN_SECONDS = 4;
	protected static const float LEAVE_SECONDS = 5;
	//! Seconds a parked helicopter needs from the start of the engine to the lift-off.
	protected static const float SPOOL_SECONDS = 20;
	protected static const float REMINDER_SECONDS = 30;
	protected static const float APPROACH_CALL_SECONDS = 30;
	protected static const int NAMES_LIMIT = 4;
	//! Helicopters that may be away for late joiners at the same time. The others stay ready for the call.
	protected static const int LONE_LIMIT = 2;
	//! Flights of every transport: to its insertion landing zone, and back from there.
	protected static const int LEG_IN = 0;
	protected static const int LEG_OUT = 1;
	//! Meters a flight outside the common schedule keeps from every other helicopter in the air.
	protected static const float SEPARATION = 30;
	//! Longest wait for such a gap, in seconds.
	protected static const float TRAFFIC_LIMIT = 90;
	protected static const float TRAFFIC_STEP = 0.5;
	//! Meters behind an impact in which a stray round of the attack helicopter could still hit someone.
	protected static const float OVERSHOOT = 150;
	//! Closest a line of fire may pass to someone of the platoon, in the air or on the ground, in meters.
	protected static const float LINE_CLEARANCE = 20;

	//------------------------------------------------------------------------------------------------
	static WADE_HC_AirliftComponent GetInstance()
	{
		BaseGameMode mode = GetGame().GetGameMode();
		if (!mode)
			return null;

		return WADE_HC_AirliftComponent.Cast(mode.FindComponent(WADE_HC_AirliftComponent));
	}

	//------------------------------------------------------------------------------------------------
	WADE_HC_EAirliftState GetState()
	{
		return m_iState;
	}

	//------------------------------------------------------------------------------------------------
	int GetAboard()
	{
		return m_iAboard;
	}

	//------------------------------------------------------------------------------------------------
	int GetMissing()
	{
		return m_iMissing;
	}

	//------------------------------------------------------------------------------------------------
	//! Adds someone other than a player whom the crews wait for, such as the rescued doctor.
	void AddGuest(IEntity guest)
	{
		if (guest && !m_aGuests.Contains(guest))
			m_aGuests.Insert(guest);
	}

	//------------------------------------------------------------------------------------------------
	void RemoveGuest(IEntity guest)
	{
		m_aGuests.RemoveItem(guest);
	}

	//------------------------------------------------------------------------------------------------
	//! Remembers that the person the platoon came for is dead, also after the body is gone.
	void ReportGuestLost()
	{
		m_bGuestLost = true;
	}

	//------------------------------------------------------------------------------------------------
	bool IsGuestLost()
	{
		return m_bGuestLost;
	}

	//------------------------------------------------------------------------------------------------
	//! True once a rescued person is back at the helipads and the flight is down.
	bool IsGuestHome()
	{
		if (m_iState == WADE_HC_EAirliftState.HOMEBOUND)
			return false;

		foreach (IEntity guest : m_aGuests)
		{
			if (guest && guest.FindComponent(WADE_HC_CaptiveComponent) && IsAlive(guest) && IsHome(guest))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! True once the extraction is in the air with a rescued person and everyone of the platoon who still lives.
	bool IsEveryoneOut()
	{
		if (m_iState != WADE_HC_EAirliftState.HOMEBOUND || CountStanding(true) > 0)
			return false;

		bool rescued;
		array<IEntity> passengers = {};
		FindPassengers(passengers);
		foreach (IEntity passenger : passengers)
		{
			WADE_HC_AirliftBird ride = GetRide(passenger);
			bool home = IsHome(passenger);
			if (ride && !home && (ride.m_eLone != WADE_HC_ELoneFlight.NONE || !ride.m_Flight.HasLiftedOff()))
				return false;

			if (!ride && !home)
				return false;

			if (ride && passenger.FindComponent(WADE_HC_CaptiveComponent))
				rescued = true;
		}

		return rescued;
	}

	//------------------------------------------------------------------------------------------------
	//! Adds someone the attack helicopters must not hit, but whom the crews do not wait for.
	void AddBystander(IEntity person)
	{
		if (person && !m_aBystanders.Contains(person))
			m_aBystanders.Insert(person);
	}

	//------------------------------------------------------------------------------------------------
	void RemoveBystander(IEntity person)
	{
		m_aBystanders.RemoveItem(person);
	}

	//------------------------------------------------------------------------------------------------
	void AddCover(WADE_HC_AirCoverComponent cover)
	{
		if (!m_aCovers.Contains(cover))
			m_aCovers.Insert(cover);
	}

	//------------------------------------------------------------------------------------------------
	//! True once the transports are on their way in, which is when the common clock starts to count.
	bool HasClock()
	{
		return m_bClock;
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds since the first transport touched down on the insertion, negative before it.
	float GetClock()
	{
		return GetGame().GetWorld().GetWorldTime() * 0.001 - m_fTouchdown;
	}

	//------------------------------------------------------------------------------------------------
	bool IsPlatoonWithin(vector place, float distance)
	{
		array<IEntity> passengers = {};
		FindPassengers(passengers);
		foreach (IEntity passenger : passengers)
		{
			if (vector.Distance(passenger.GetOrigin(), place) <= distance)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! True when nobody of the platoon and no bystander is near the impacts, behind them, or close to the line of fire.
	bool IsClearToFire(vector gun, vector aim, float radius)
	{
		vector fire = aim - gun;
		float range = fire.Length();
		fire.Normalize();
		vector line = aim - gun;
		line[1] = 0;
		line.Normalize();
		array<IEntity> people = {};
		FindPassengers(people);
		foreach (IEntity bystander : m_aBystanders)
		{
			if (bystander && !people.Contains(bystander))
				people.Insert(bystander);
		}

		foreach (IEntity person : people)
		{
			vector fromGun = person.GetOrigin() - gun;
			float along = vector.Dot(fromGun, fire);
			if (along > 0 && along < range && (fromGun - fire * along).Length() < LINE_CLEARANCE)
				return false;

			vector offset = person.GetOrigin() - aim;
			offset[1] = 0;
			if (offset.Length() < radius)
				return false;

			float behind = vector.Dot(offset, line);
			if (behind > 0 && behind < OVERSHOOT && (offset - line * behind).Length() < radius)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	// Counting heads
	//------------------------------------------------------------------------------------------------
	protected bool IsAlive(IEntity character)
	{
		ChimeraCharacter person = ChimeraCharacter.Cast(character);
		return person && person.GetCharacterController() && !person.GetCharacterController().IsDead();
	}

	//------------------------------------------------------------------------------------------------
	//! Every living member of the platoon, plus the guests.
	protected void FindPassengers(notnull array<IEntity> passengers)
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		array<int> players = {};
		playerManager.GetPlayers(players);
		foreach (int playerId : players)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(playerManager.GetPlayerControlledEntity(playerId));
			if (character && IsAlive(character) && character.GetFactionKey() == m_sFaction)
				passengers.Insert(character);
		}

		foreach (IEntity guest : m_aGuests)
		{
			if (IsAlive(guest) && !passengers.Contains(guest))
				passengers.Insert(guest);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The helicopter this person sits in, or null while climbing in or out.
	protected WADE_HC_AirliftBird GetRide(IEntity passenger)
	{
		CompartmentAccessComponent access = ChimeraCharacter.Cast(passenger).GetCompartmentAccessComponent();
		if (!access || !access.IsInCompartment() || access.IsGettingIn() || access.IsGettingOut())
			return null;

		IEntity vehicle = CompartmentAccessComponent.GetVehicleIn(passenger);
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (!bird.m_bLost && bird.m_Flight.GetOwner() == vehicle)
				return bird;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Sits in a helicopter of the common flight. At the landing zone, one that is out on its own does not count.
	protected bool IsAboard(IEntity passenger, bool atLandingZone)
	{
		WADE_HC_AirliftBird ride = GetRide(passenger);
		return ride && (!atLandingZone || ride.m_eLone == WADE_HC_ELoneFlight.NONE);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsHome(IEntity passenger)
	{
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (bird.m_Flight)
				return vector.DistanceXZ(passenger.GetOrigin(), bird.m_Flight.GetHome()) < HOME_RADIUS;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Seats for passengers that nobody uses yet, also on a helicopter that is still to follow.
	protected int CountFreeSeats()
	{
		int seats;
		array<BaseCompartmentSlot> compartments = {};
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (bird.m_bLost)
				continue;

			BaseCompartmentManagerComponent manager = BaseCompartmentManagerComponent.Cast(bird.m_Flight.GetOwner().FindComponent(BaseCompartmentManagerComponent));
			if (!manager)
				continue;

			compartments.Clear();
			manager.GetCompartments(compartments);
			foreach (BaseCompartmentSlot compartment : compartments)
			{
				if (!PilotCompartmentSlot.Cast(compartment) && !compartment.IsOccupied())
					seats++;
			}
		}

		return seats;
	}

	//------------------------------------------------------------------------------------------------
	//! Counts who sits and who is missing. True when everyone sits, or when every seat is taken.
	protected bool IsLoaded(bool atLandingZone)
	{
		array<IEntity> passengers = {};
		FindPassengers(passengers);
		m_iAboard = 0;
		m_iMissing = 0;
		foreach (IEntity passenger : passengers)
		{
			if (IsAboard(passenger, atLandingZone))
				m_iAboard++;
			else if (!atLandingZone || !IsHome(passenger))
				m_iMissing++;
		}

		if (m_iAboard == 0)
			return false;

		return m_iMissing == 0 || CountFreeSeats() == 0;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsPlatoonNear()
	{
		array<IEntity> passengers = {};
		FindPassengers(passengers);
		foreach (IEntity passenger : passengers)
		{
			foreach (WADE_HC_AirliftBird bird : m_aBirds)
			{
				if (!bird.m_bLost && vector.Distance(passenger.GetOrigin(), bird.m_Flight.GetOwner().GetOrigin()) < m_fNoticeRadius)
					return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Anyone aboard except the pilot, whoever they are.
	protected void GetRiders(WADE_HC_AirliftBird bird, notnull array<IEntity> riders)
	{
		BaseCompartmentManagerComponent manager = BaseCompartmentManagerComponent.Cast(bird.m_Flight.GetOwner().FindComponent(BaseCompartmentManagerComponent));
		if (!manager)
			return;

		array<BaseCompartmentSlot> compartments = {};
		manager.GetCompartments(compartments);
		foreach (BaseCompartmentSlot compartment : compartments)
		{
			if (!PilotCompartmentSlot.Cast(compartment) && compartment.GetOccupant() && IsAlive(compartment.GetOccupant()))
				riders.Insert(compartment.GetOccupant());
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void PutOut(notnull array<IEntity> riders)
	{
		foreach (IEntity rider : riders)
		{
			CompartmentAccessComponent access = ChimeraCharacter.Cast(rider).GetCompartmentAccessComponent();
			if (access && !access.IsGettingOut())
				access.GetOutVehicle(EGetOutType.TELEPORT, -1, ECloseDoorAfterActions.INVALID, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Sits in one of the helicopters, or is just climbing in or out.
	bool IsRiding(IEntity person)
	{
		CompartmentAccessComponent access = ChimeraCharacter.Cast(person).GetCompartmentAccessComponent();
		if (!access || !access.IsInCompartment())
			return false;

		IEntity vehicle = CompartmentAccessComponent.GetVehicleIn(person);
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (bird.m_Flight && bird.m_Flight.GetOwner() == vehicle)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody can be hurt during the ride and for a moment after getting out.
	protected void UpdateShields()
	{
		array<IEntity> passengers = {};
		FindPassengers(passengers);
		foreach (IEntity passenger : passengers)
		{
			if (!IsRiding(passenger) || IsShielded(passenger))
				continue;

			// Whoever is protected by something else already stays with that.
			SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(passenger);
			if (!damage || !damage.IsDamageHandlingEnabled())
				continue;

			damage.EnableDamageHandling(false);
			WADE_HC_ShieldedPassenger shielded = new WADE_HC_ShieldedPassenger();
			shielded.m_Person = passenger;
			m_aShielded.Insert(shielded);
		}

		for (int i = m_aShielded.Count() - 1; i >= 0; i--)
		{
			WADE_HC_ShieldedPassenger entry = m_aShielded[i];
			if (entry.m_Person && IsRiding(entry.m_Person))
			{
				entry.m_fOut = 0;
				continue;
			}

			entry.m_fOut += UPDATE_SECONDS;
			if (entry.m_Person && entry.m_fOut < m_fShieldSeconds)
				continue;

			if (entry.m_Person)
				SCR_DamageManagerComponent.GetDamageManager(entry.m_Person).EnableDamageHandling(true);

			m_aShielded.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsShielded(IEntity person)
	{
		foreach (WADE_HC_ShieldedPassenger entry : m_aShielded)
		{
			if (entry.m_Person == person)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	// Talking to the platoon
	//------------------------------------------------------------------------------------------------
	//! What the crews say on the radio. Only those on the air net hear it.
	protected void Announce(string text)
	{
		PrintFormat("WADE_HC | %1: %2", m_sCallsign, text);
		GC_AdminSession session = GC_AdminSession.GetManager();
		if (!session)
			return;

		PlayerManager playerManager = GetGame().GetPlayerManager();
		int messageId = session.NextMessageId();
		array<int> players = {};
		playerManager.GetPlayers(players);
		foreach (int playerId : players)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(playerManager.GetPlayerControlledEntity(playerId));
			GC_LobbyPlayerController controller = GC_LobbyPlayerController.Cast(playerManager.GetPlayerController(playerId));
			if (controller && IsOnAirNet(character))
				controller.DeliverAdminMessage(messageId, 0, "Mission", GC_EAdminMessageAudience.FACTION, text, true, false, true, m_sCallsign);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Answers one caller only, so that a repeated call does not reach the whole net.
	protected void Reply(IEntity caller, string text)
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		int playerId = playerManager.GetPlayerIdFromControlledEntity(caller);
		PrintFormat("WADE_HC | %1 to player %2: %3", m_sCallsign, playerId, text);
		GC_AdminSession session = GC_AdminSession.GetManager();
		GC_LobbyPlayerController controller = GC_LobbyPlayerController.Cast(playerManager.GetPlayerController(playerId));
		if (session && controller)
			controller.DeliverAdminMessage(session.NextMessageId(), 0, "Mission", GC_EAdminMessageAudience.FACTION, text, true, false, true, m_sCallsign);
	}

	//------------------------------------------------------------------------------------------------
	//! Says whom the crews are waiting for.
	protected void RemindMissing(bool atLandingZone)
	{
		if (m_iAboard < m_iMissing || m_iMissing == 0)
			return;

		if (m_iMissing > NAMES_LIMIT)
		{
			Announce(string.Format("Waiting on %1 more.", m_iMissing));
			return;
		}

		string names;
		array<IEntity> passengers = {};
		FindPassengers(passengers);
		PlayerManager playerManager = GetGame().GetPlayerManager();
		foreach (IEntity passenger : passengers)
		{
			if (IsAboard(passenger, atLandingZone) || (atLandingZone && IsHome(passenger)))
				continue;

			string name = playerManager.GetPlayerName(playerManager.GetPlayerIdFromControlledEntity(passenger));
			if (name.IsEmpty())
				continue;

			if (!names.IsEmpty())
				names += ", ";

			names += name;
		}

		if (names.IsEmpty())
			Announce(string.Format("Waiting on %1 more.", m_iMissing));
		else
			Announce(string.Format("Waiting on %1.", names));
	}

	//------------------------------------------------------------------------------------------------
	// Flying
	//------------------------------------------------------------------------------------------------
	protected void SetState(WADE_HC_EAirliftState state)
	{
		PrintFormat("WADE_HC | Little Birds: %1 -> %2", typename.EnumToString(WADE_HC_EAirliftState, m_iState), typename.EnumToString(WADE_HC_EAirliftState, state));
		m_iState = state;
		m_fStateTime = 0;
		m_fSeated = 0;
		m_fCountdown = 0;
		m_fReminder = REMINDER_SECONDS;
		m_bWarned = false;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! True while the setup time still holds the platoon at the base.
	protected bool IsSetup()
	{
		SCR_BaseGameMode mode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		return mode && mode.GetElapsedTime() < m_fSetupSeconds;
	}

	//------------------------------------------------------------------------------------------------
	protected void StartEngines()
	{
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (IsStanding(bird, false))
				bird.m_Flight.StartEngine();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Starts the clock of the attack helicopters: zero is when the first transport will touch down. The transports
	//! themselves wait until the head start is over.
	protected void StartClock()
	{
		float first = float.MAX;
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (IsStanding(bird, false))
				first = Math.Min(first, bird.m_Flight.GetNextDuration());
		}

		if (first == float.MAX)
			return;

		m_bClock = true;
		m_fDeparture = GetGame().GetWorld().GetWorldTime() * 0.001 + m_fHeadStart;
		m_fTouchdown = m_fDeparture + first;
	}

	//------------------------------------------------------------------------------------------------
	//! For helicopters of the common flight only.
	protected bool IsStanding(WADE_HC_AirliftBird bird, bool atLandingZone)
	{
		if (bird.m_eLone != WADE_HC_ELoneFlight.NONE)
			return false;

		if (atLandingZone)
			return bird.IsStandingAtLandingZone();

		return bird.IsStandingAtHome();
	}

	//------------------------------------------------------------------------------------------------
	//! True when no usable helicopter of the common flight is in the air.
	protected bool IsEveryoneDown()
	{
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (!bird.m_bLost && bird.m_eLone == WADE_HC_ELoneFlight.NONE && bird.m_Flight.IsFlying())
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Usable helicopters that stand at one end of the route.
	protected int CountStanding(bool atLandingZone)
	{
		int standing;
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (IsStanding(bird, atLandingZone))
				standing++;
		}

		return standing;
	}

	//------------------------------------------------------------------------------------------------
	//! Sends the whole flight off on one clock. Who lifts first and who follows is part of the recorded tracks, and so is
	//! the distance between the helicopters, so nobody goes before all of them can.
	protected void SendOffAll(bool fromLandingZone)
	{
		bool ready = true;
		foreach (WADE_HC_AirliftBird waiting : m_aBirds)
		{
			if (!IsStanding(waiting, fromLandingZone) || waiting.m_Flight.IsRotorReady() || m_fStateTime >= START_LIMIT)
				continue;

			// A start asked for in the moment the engine shuts down is lost, so it is asked for until it takes.
			waiting.m_Flight.StartEngine();
			ready = false;
		}

		if (!ready)
			return;

		if (!m_bClock)
			StartClock();

		if (GetGame().GetWorld().GetWorldTime() * 0.001 < m_fDeparture)
			return;

		if (CountLone() > 0 && m_fStateTime < TRAFFIC_LIMIT && !IsClearOfLone(fromLandingZone))
			return;

		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (!IsStanding(bird, fromLandingZone) || !bird.m_Flight.IsRotorReady() || !bird.m_Flight.FlyNextLeg())
				continue;

			bird.m_fLanded = 0;
			bird.m_fEmpty = 0;
			bird.m_bEmptied = false;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Announces the approach once, half a minute before the first landing.
	protected void CallApproach(string text)
	{
		if (m_bWarned)
			return;

		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (bird.m_bLost || bird.m_eLone != WADE_HC_ELoneFlight.NONE || !bird.m_Flight.IsFlying() || bird.m_Flight.GetSecondsLeft() > APPROACH_CALL_SECONDS)
				continue;

			m_bWarned = true;
			Announce(text);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps the helicopters' own clocks and writes off the ones that cannot fly any more.
	protected void UpdateBirds()
	{
		int usable;
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (bird.m_bLost)
				continue;

			bool leaving = m_iState == WADE_HC_EAirliftState.INBOUND || m_iState == WADE_HC_EAirliftState.PICKUP;
			if (!bird.m_Flight || !bird.m_Flight.CanFly() || (leaving && m_fStateTime > START_LIMIT && IsStanding(bird, false) && !bird.m_Flight.IsRotorReady()))
			{
				bird.m_bLost = true;
				PrintFormat("WADE_HC | %1 %2 is out of action", m_sCallsign, bird.m_iNumber, level: LogLevel.WARNING);
				continue;
			}

			usable++;
			if (!bird.m_Flight.IsFlying())
				bird.m_fLanded += UPDATE_SECONDS;
		}

		if (usable == 0 && m_iState != WADE_HC_EAirliftState.GROUNDED && m_iState != WADE_HC_EAirliftState.LANDED)
			SetState(WADE_HC_EAirliftState.GROUNDED);
	}

	//------------------------------------------------------------------------------------------------
	//! Waits for the last passenger. True when it is time to lift off.
	protected bool IsTimeToLeave(bool atLandingZone)
	{
		bool loaded = IsLoaded(atLandingZone);
		if (m_fCountdown > 0)
		{
			// The order holds even if nobody got in.
			m_fCountdown -= UPDATE_SECONDS;
			return m_fCountdown <= 0;
		}

		if (loaded)
		{
			m_fSeated += UPDATE_SECONDS;
			return m_fSeated >= m_fSeatedSeconds;
		}

		m_fSeated = 0;
		m_fReminder -= UPDATE_SECONDS;
		if (m_fReminder <= 0)
		{
			m_fReminder = REMINDER_SECONDS;
			RemindMissing(atLandingZone);
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! True once this helicopter has been empty for a moment. Puts out whoever stays in the seat too long.
	protected bool IsUnloaded(WADE_HC_AirliftBird bird)
	{
		array<IEntity> riders = {};
		GetRiders(bird, riders);
		if (riders.IsEmpty())
		{
			bird.m_fEmpty += UPDATE_SECONDS;
			return bird.m_fEmpty >= CLEAR_SECONDS;
		}

		bird.m_fEmpty = 0;
		if (bird.m_fLanded > m_fDropoffSeconds)
			PutOut(riders);

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Once the whole flight is down, it leaves together as soon as all benches are empty.
	protected void UpdateDropoff()
	{
		if (CountStanding(true) == 0)
		{
			if (!IsEveryoneDown())
				SetState(WADE_HC_EAirliftState.RETURNING);

			return;
		}

		bool clear = true;
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (IsStanding(bird, true) && !IsUnloaded(bird))
				clear = false;
		}

		if (clear)
			SendOffAll(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Shuts down whatever stands on the helipads. True when all of them do.
	protected bool ParkAtHome()
	{
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (IsStanding(bird, false) && bird.m_fLanded > SHUTDOWN_SECONDS && !m_bCalled)
				bird.m_Flight.StopEngine();
		}

		return IsEveryoneDown() && CountStanding(true) == 0;
	}

	//------------------------------------------------------------------------------------------------
	// Late joiners
	//------------------------------------------------------------------------------------------------
	protected int CountLone()
	{
		int count;
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (!bird.m_bLost && bird.m_eLone != WADE_HC_ELoneFlight.NONE)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetLone(WADE_HC_AirliftBird bird, WADE_HC_ELoneFlight lone)
	{
		PrintFormat("WADE_HC | %1 %2 alone: %3 -> %4", m_sCallsign, bird.m_iNumber, typename.EnumToString(WADE_HC_ELoneFlight, bird.m_eLone), typename.EnumToString(WADE_HC_ELoneFlight, lone));
		bird.m_eLone = lone;
		bird.m_fHeld = 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Closest this flight would come to any other helicopter in the air if it started now, in meters.
	protected float GetGap(WADE_HC_AirliftBird bird, WADE_HC_FlightTrack track, bool loneOnly)
	{
		float gap = float.MAX;
		float duration = track.GetDuration();
		vector place;
		vector attitude;
		vector other;
		for (float seconds = 0; seconds <= duration; seconds += TRAFFIC_STEP)
		{
			track.Sample(seconds, place, attitude);
			foreach (WADE_HC_AirliftBird traffic : m_aBirds)
			{
				if (traffic == bird || traffic.m_bLost || (loneOnly && traffic.m_eLone == WADE_HC_ELoneFlight.NONE))
					continue;

				if (traffic.m_Flight.GetPlaceIn(seconds, other))
					gap = Math.Min(gap, vector.Distance(place, other));
			}

			if (!loneOnly)
			{
				foreach (WADE_HC_AirCoverComponent cover : m_aCovers)
				{
					if (cover && cover.GetPlaceIn(this, seconds, other))
						gap = Math.Min(gap, vector.Distance(place, other));
				}
			}

			if (gap < SEPARATION)
				break;
		}

		return gap;
	}

	//------------------------------------------------------------------------------------------------
	//! The common flight has its own places in the schedule and only looks out for helicopters that are away on their own.
	protected bool IsClearOfLone(bool fromLandingZone)
	{
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (!IsStanding(bird, fromLandingZone))
				continue;

			WADE_HC_FlightTrack track = bird.m_Flight.GetNextLeg();
			if (track && GetGap(bird, track, true) < SEPARATION)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Lifts off as soon as the way is clear. A negative leg is the one that is next in line.
	protected bool FlyAlone(WADE_HC_AirliftBird bird, int leg, WADE_HC_ELoneFlight lone)
	{
		if (!bird.m_Flight.IsRotorReady())
			return false;

		WADE_HC_FlightTrack track = bird.m_Flight.GetNextLeg();
		if (leg >= 0)
			track = bird.m_Flight.GetLeg(leg);

		if (!track)
			return false;

		if (bird.m_fHeld < TRAFFIC_LIMIT && GetGap(bird, track, false) < SEPARATION)
		{
			bird.m_fHeld += UPDATE_SECONDS;
			return false;
		}

		bool started;
		if (leg >= 0)
			started = bird.m_Flight.FlyLeg(leg);
		else
			started = bird.m_Flight.FlyNextLeg();

		if (!started)
			return false;

		bird.m_fLanded = 0;
		bird.m_fEmpty = 0;
		bird.m_bEmptied = false;
		SetLone(bird, lone);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Someone of the platoon got into this parked helicopter. Nobody who just came home in it, and not the doctor.
	protected bool HasLateJoiner(WADE_HC_AirliftBird bird)
	{
		array<IEntity> riders = {};
		GetRiders(bird, riders);
		if (riders.IsEmpty())
		{
			bird.m_bEmptied = true;
			return false;
		}

		if (!bird.m_bEmptied)
			return false;

		foreach (IEntity rider : riders)
		{
			if (!rider.FindComponent(WADE_HC_CaptiveComponent) && GetRide(rider) == bird)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Someone is climbing in right now.
	protected bool IsAnyoneBoarding(WADE_HC_AirliftBird bird)
	{
		array<IEntity> riders = {};
		GetRiders(bird, riders);
		foreach (IEntity rider : riders)
		{
			if (GetRide(rider) != bird)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! While the flight waits for the call, a parked helicopter takes late joiners to its insertion landing zone and
	//! comes back. If the call comes in the meantime, the others go at once and this one follows.
	protected void UpdateLoneFlights()
	{
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (bird.m_bLost)
				continue;

			switch (bird.m_eLone)
			{
				case WADE_HC_ELoneFlight.NONE:
				{
					if (!bird.IsStandingAtHome() || !HasLateJoiner(bird) || m_iState != WADE_HC_EAirliftState.ON_CALL || CountLone() >= LONE_LIMIT)
						break;

					SetLone(bird, WADE_HC_ELoneFlight.STARTING);
					bird.m_Flight.StartEngine();
					break;
				}

				case WADE_HC_ELoneFlight.STARTING:
				{
					// After a call, the late joiner rides along to the extraction landing zone.
					if (!HasLateJoiner(bird) || m_iState != WADE_HC_EAirliftState.ON_CALL)
					{
						SetLone(bird, WADE_HC_ELoneFlight.NONE);
						break;
					}

					bird.m_Flight.StartEngine();
					if (!IsAnyoneBoarding(bird))
						FlyAlone(bird, LEG_IN, WADE_HC_ELoneFlight.GOING_IN);

					break;
				}

				case WADE_HC_ELoneFlight.GOING_IN:
				{
					if (bird.IsStandingAtLandingZone())
						SetLone(bird, WADE_HC_ELoneFlight.DROPPING);

					break;
				}

				case WADE_HC_ELoneFlight.DROPPING:
				{
					if (IsUnloaded(bird))
						FlyAlone(bird, LEG_OUT, WADE_HC_ELoneFlight.GOING_BACK);

					break;
				}

				case WADE_HC_ELoneFlight.GOING_BACK:
				{
					if (!bird.IsStandingAtHome())
						break;

					bool called = m_iState == WADE_HC_EAirliftState.LOADING || (m_iState == WADE_HC_EAirliftState.PICKUP && CountStanding(false) == 0);
					if (!called)
						SetLone(bird, WADE_HC_ELoneFlight.NONE);
					else if (!IsAnyoneBoarding(bird))
						FlyAlone(bird, -1, WADE_HC_ELoneFlight.FOLLOWING);

					break;
				}

				case WADE_HC_ELoneFlight.FOLLOWING:
				{
					if (bird.IsStandingAtLandingZone())
						SetLone(bird, WADE_HC_ELoneFlight.NONE);

					break;
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAnyoneLeftBehind()
	{
		array<IEntity> passengers = {};
		FindPassengers(passengers);
		foreach (IEntity passenger : passengers)
		{
			if (!IsHome(passenger))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateCrews()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return;

		if (m_aBirds.IsEmpty() && !FindBirds())
			return;

		m_fStateTime += UPDATE_SECONDS;
		UpdateBirds();
		UpdateShields();
		UpdateLoneFlights();
		switch (m_iState)
		{
			case WADE_HC_EAirliftState.PARKED:
			{
				if (!IsPlatoonNear())
					break;

				StartEngines();
				SetState(WADE_HC_EAirliftState.BOARDING);
				Announce("Starting up. Climb in, we go when everyone's on.");
				break;
			}

			case WADE_HC_EAirliftState.BOARDING:
			{
				// An order to lift off without the missing holds until setup is over.
				if (IsSetup() && m_fCountdown > 0)
					break;

				if (IsTimeToLeave(false) && !IsSetup())
					SetState(WADE_HC_EAirliftState.INBOUND);

				break;
			}

			case WADE_HC_EAirliftState.INBOUND:
			{
				SendOffAll(false);
				if (IsEveryoneDown() && CountStanding(false) == 0)
					SetState(WADE_HC_EAirliftState.DROPOFF);

				break;
			}

			case WADE_HC_EAirliftState.DROPOFF:
			{
				UpdateDropoff();
				break;
			}

			case WADE_HC_EAirliftState.RETURNING:
			{
				if (!ParkAtHome())
					break;

				if (m_bCalled)
					SetState(WADE_HC_EAirliftState.PICKUP);
				else
					SetState(WADE_HC_EAirliftState.ON_CALL);

				m_bCalled = false;
				break;
			}

			case WADE_HC_EAirliftState.ON_CALL:
			{
				ParkAtHome();
				break;
			}

			case WADE_HC_EAirliftState.PICKUP:
			{
				SendOffAll(false);
				CallApproach("30 seconds out. Stay clear of the LZ.");
				if (IsEveryoneDown() && CountStanding(false) == 0)
					SetState(WADE_HC_EAirliftState.LOADING);

				break;
			}

			case WADE_HC_EAirliftState.LOADING:
			{
				if (IsTimeToLeave(true))
					SetState(WADE_HC_EAirliftState.HOMEBOUND);

				break;
			}

			case WADE_HC_EAirliftState.HOMEBOUND:
			{
				SendOffAll(true);
				if (!ParkAtHome() || CountLone() > 0)
					break;

				if (!IsAnyoneLeftBehind())
				{
					SetState(WADE_HC_EAirliftState.LANDED);
					break;
				}

				SetState(WADE_HC_EAirliftState.ON_CALL);
				Announce("We still have people out there. Call when you want us back.");
				break;
			}

			case WADE_HC_EAirliftState.LANDED:
			{
				ParkAtHome();
				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! What the CO chose on the briefing screen.
	protected string ReadLandingZone(string key)
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager)
			return "";

		GC_LobbyParameterValue choice = manager.GC_ReadParameter(m_sFaction, key);
		if (!choice)
		{
			PrintFormat("WADE_HC | Briefing parameter %1 not found", key, level: LogLevel.ERROR);
			return "";
		}

		return choice.GetNormalizedValue();
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindBirds()
	{
		if (!m_aBirdNames)
			return false;

		string insertion = ReadLandingZone(m_sInsertionKey);
		foreach (int i, string name : m_aBirdNames)
		{
			IEntity entity = GetGame().GetWorld().FindEntityByName(name);
			if (!entity)
			{
				PrintFormat("WADE_HC | Helicopter %1 not found", name, level: LogLevel.ERROR);
				continue;
			}

			WADE_HC_FlightComponent flight = WADE_HC_FlightComponent.Cast(entity.FindComponent(WADE_HC_FlightComponent));
			// The pilot takes the controls a moment after the world has loaded.
			if (!flight || !flight.CanFly())
			{
				m_aBirds.Clear();
				return false;
			}

			if (!flight.SetLandingZone(insertion, 0))
				continue;

			WADE_HC_AirliftBird bird = new WADE_HC_AirliftBird();
			bird.m_iNumber = i + 1;
			bird.m_Flight = flight;
			m_aBirds.Insert(bird);
		}

		PrintFormat("WADE_HC | Insertion at LZ %1", insertion);
		return !m_aBirds.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	// The air net
	//------------------------------------------------------------------------------------------------
	//! True for a conscious member of the platoon who carries any radio that is on the air net.
	bool IsOnAirNet(IEntity person)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(person);
		if (!character || !IsAlive(character) || character.GetCharacterController().IsUnconscious() || character.GetFactionKey() != m_sFaction)
			return false;

		SCR_GadgetManagerComponent gadgets = SCR_GadgetManagerComponent.GetGadgetManager(character);
		if (!gadgets)
			return false;

		SCR_Faction faction = SCR_Faction.Cast(character.GetFaction());
		if (!faction || faction.GetFactionRadioFrequency() <= 0)
			return false;

		int net = faction.GetFactionRadioFrequency();
		return HasTunedRadio(gadgets, EGadgetType.RADIO_BACKPACK, net) || HasTunedRadio(gadgets, EGadgetType.RADIO, net);
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasTunedRadio(SCR_GadgetManagerComponent gadgets, EGadgetType type, int net)
	{
		array<SCR_GadgetComponent> radios = gadgets.GetGadgetsByType(type);
		if (!radios)
			return false;

		foreach (SCR_GadgetComponent radio : radios)
		{
			if (radio && IsTuned(radio, net))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsTuned(SCR_GadgetComponent radio, int net)
	{
		BaseRadioComponent device = BaseRadioComponent.Cast(radio.GetOwner().FindComponent(BaseRadioComponent));
		if (!device || !device.IsPowered())
			return false;

		for (int i; i < device.TransceiversCount(); i++)
		{
			if (device.GetTransceiver(i).GetFrequency() == net)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Minutes and seconds until the last helicopter stands at the extraction landing zone, to the nearest ten seconds.
	protected string GetPickupTime()
	{
		float longest;
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (bird.m_bLost || bird.m_eLone > WADE_HC_ELoneFlight.STARTING)
				continue;

			float seconds = bird.m_Flight.GetSecondsLeft() + bird.m_Flight.GetNextDuration();
			if (!bird.m_Flight.IsFlying() && !bird.m_Flight.IsRotorReady())
				seconds += SPOOL_SECONDS;

			longest = Math.Max(longest, seconds);
		}

		int rounded = Math.Round(longest / 10) * 10;
		int minutes = rounded / 60;
		return string.Format("%1:%2", minutes, (rounded - minutes * 60).ToString(2));
	}

	//------------------------------------------------------------------------------------------------
	protected void AnswerCall()
	{
		string answer = string.Format("Copy, coming to LZ %1. ETA %2.", m_sExtraction, GetPickupTime());
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (!bird.m_bLost && bird.m_eLone > WADE_HC_ELoneFlight.STARTING)
				answer += string.Format(" %1 %2 will be late.", m_sCallsign, bird.m_iNumber);
		}

		Announce(answer);
	}

	//------------------------------------------------------------------------------------------------
	//! What the radio button does right now, empty while the crews are busy.
	protected string GetButtonText()
	{
		switch (m_iState)
		{
			case WADE_HC_EAirliftState.BOARDING:
			case WADE_HC_EAirliftState.LOADING:
				return "Lift off now";

			case WADE_HC_EAirliftState.RETURNING:
			case WADE_HC_EAirliftState.ON_CALL:
				return "Call for pickup";
		}

		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! Someone on the air net orders the lift-off. During setup the order waits for the end of setup, aboard or not.
	protected void OrderLiftOff(IEntity caller)
	{
		string answer = "Copy, lifting in five.";
		if (IsSetup())
			answer = "Copy, we lift as soon as setup is over.";

		if (m_fCountdown > 0)
		{
			Reply(caller, answer);
			return;
		}

		m_fCountdown = LEAVE_SECONDS;
		Announce(answer);
	}

	//------------------------------------------------------------------------------------------------
	//! Server side of the radio button. Every call gets an answer.
	override void OnRadioCall(IEntity caller)
	{
		if (!Replication.IsServer() || !IsOnAirNet(caller))
			return;

		switch (m_iState)
		{
			case WADE_HC_EAirliftState.BOARDING:
			case WADE_HC_EAirliftState.LOADING:
			{
				OrderLiftOff(caller);
				return;
			}

		}
	}

	//------------------------------------------------------------------------------------------------
	void GetExtractionZones(notnull array<string> names)
	{
		if (m_aExtractionZones)
			names.Copy(m_aExtractionZones);
	}

	//------------------------------------------------------------------------------------------------
	bool CanCallPickup(IEntity caller)
	{
		return (m_iState == WADE_HC_EAirliftState.RETURNING || m_iState == WADE_HC_EAirliftState.ON_CALL) && IsOnAirNet(caller);
	}

	//------------------------------------------------------------------------------------------------
	//! Server side of the landing zone menu. Until the helicopters have turned around, another choice replaces the first.
	void RequestPickup(IEntity caller, int landingZone)
	{
		if (!Replication.IsServer() || !CanCallPickup(caller) || !m_aExtractionZones || !m_aExtractionZones.IsIndexValid(landingZone))
			return;

		string name = m_aExtractionZones[landingZone];
		if (m_bCalled && name == m_sExtraction)
		{
			Reply(caller, "We got your call. We'll turn around at the FOB.");
			return;
		}

		// The first two legs are the way in and back, which late joiners still use.
		foreach (WADE_HC_AirliftBird bird : m_aBirds)
		{
			if (!bird.m_bLost)
				bird.m_Flight.SetLandingZone(name, LEG_OUT + 1);
		}

		m_sExtraction = name;
		ShowExtraction();
		AnswerCall();
		if (m_iState == WADE_HC_EAirliftState.RETURNING)
		{
			m_bCalled = true;
			return;
		}

		StartEngines();
		SetState(WADE_HC_EAirliftState.PICKUP);
	}

	//------------------------------------------------------------------------------------------------
	//! Marks the chosen landing zone on the platoon's map.
	protected void ShowExtraction()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager)
			return;

		foreach (string name : m_aExtractionZones)
		{
			GC_BriefingMarker marker = manager.GetBriefingMarker(m_sExtractionMarker + name);
			if (!marker)
				continue;

			GC_BriefingMarker update = new GC_BriefingMarker();
			update.CopyFrom(marker);
			update.SetFactionVisibility(m_sFaction, name == m_sExtraction);
			manager.UpsertBriefingMarker(update);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Client side of the radio button: only answers to someone on the air net with the radio menu open.
	protected void OnRadioButton()
	{
		GC_LobbyPlayerController controller = GC_LobbyPlayerController.Cast(GetGame().GetPlayerController());
		if (!controller || !IsRadioMenuOpen(controller) || GetButtonText().IsEmpty() || !IsOnAirNet(controller.GetControlledEntity()))
			return;

		if (CanCallPickup(controller.GetControlledEntity()))
			WADE_HC_LandingZoneDialog.Open();
		else
			controller.RequestMissionRadioCall();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsRadioMenuOpen(PlayerController controller)
	{
		SCR_VONController von = SCR_VONController.Cast(controller.FindComponent(SCR_VONController));
		return von && von.GetVONMenu() && von.GetVONMenu().GetRadialMenu() && von.GetVONMenu().GetRadialMenu().IsOpened();
	}

	//------------------------------------------------------------------------------------------------
	//! Shows the button in the radio menu while it does something.
	protected void UpdateHint()
	{
		string text;
		PlayerController controller = GetGame().GetPlayerController();
		if (controller && IsRadioMenuOpen(controller) && IsOnAirNet(controller.GetControlledEntity()))
			text = GetButtonText();

		if (text == m_sHint)
			return;

		m_sHint = text;
		if (m_wHint)
			m_wHint.RemoveFromHierarchy();

		m_wHint = null;
		if (text.IsEmpty())
			return;

		m_wHint = GetGame().GetWorkspace().CreateWidgets(HINT_LAYOUT);
		if (!m_wHint)
			return;

		SCR_InputButtonComponent button = SCR_InputButtonComponent.GetInputButtonComponent("RadioButton", m_wHint);
		if (button)
			button.SetLabel(text);
	}

	//------------------------------------------------------------------------------------------------
	override void OnWorldPostProcess(World world)
	{
		super.OnWorldPostProcess(world);
		if (SCR_Global.IsEditMode())
			return;

		if (Replication.IsServer())
			GetGame().GetCallqueue().CallLater(UpdateCrews, UPDATE_MS, true);

		if (RplSession.Mode() == RplMode.Dedicated)
			return;

		GetGame().GetInputManager().AddActionListener(RADIO_BUTTON, EActionTrigger.DOWN, OnRadioButton);
		GetGame().GetCallqueue().CallLater(UpdateHint, UPDATE_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().Remove(UpdateCrews);
			GetGame().GetCallqueue().Remove(UpdateHint);
		}

		if (GetGame() && GetGame().GetInputManager())
			GetGame().GetInputManager().RemoveActionListener(RADIO_BUTTON, EActionTrigger.DOWN, OnRadioButton);

		if (m_wHint)
			m_wHint.RemoveFromHierarchy();

		super.OnDelete(owner);
	}
}
