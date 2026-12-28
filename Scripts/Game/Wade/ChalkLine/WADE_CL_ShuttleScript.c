enum WADE_CL_EShuttleState
{
	LOADING,
	INBOUND,
	UNLOADING,
	RETURNING,
	LOST
}

//! One helicopter of the shuttle and what its crew chief remembers.
class WADE_CL_ShuttleBird
{
	string m_sName;
	string m_sCallsign;
	ResourceName m_sPrefab;
	vector m_vPad[4];
	WADE_CL_FlightComponent m_Flight;
	WADE_CL_EShuttleState m_eState = WADE_CL_EShuttleState.LOADING;
	float m_fStateTime;
	//! Seconds to lift-off while m_bCounting.
	float m_fCountdown;
	bool m_bCounting;
	//! Everyone aboard sits still.
	bool m_bSettled;
	float m_fEmpty;
	int m_iCall;
	int m_iLastInbound = -1;
	int m_iLastOutbound = -1;
	ref array<IEntity> m_aRiders = {};
	//! Passengers who know when it goes.
	ref array<IEntity> m_aTold = {};
	//! Passengers the enemy does not see while they fly.
	ref array<IEntity> m_aHidden = {};
}

//! Somebody who cannot be hurt because he is aboard, or has just got out.
class WADE_CL_Shield
{
	IEntity m_Person;
	//! Seconds since he left his seat.
	float m_fOut;
}

//! Chalk Line: two helicopters that carry the platoon from the airfield to the landing zone in chalks, over
//! and over. Each waits a minute after its first passenger boards, flies in, waits until everyone is out,
//! flies back and loads again. When both are loading they go as one formation. Late joiners just get on.
//! The commander picks the landing zone on the briefing screen.
[BaseContainerProps(), BaseContainerCustomStringTitleField("Chalk Line helicopter shuttle")]
class WADE_CL_ShuttleScript : GC_MissionScript
{
	[Attribute("", UIWidgets.EditBox, "Names of the helicopters in the world.")]
	protected ref array<string> m_aBirdNames;

	[Attribute("", UIWidgets.EditBox, "Their callsigns, in the same order.")]
	protected ref array<string> m_aCallsigns;

	[Attribute("60", UIWidgets.EditBox, "Seconds between the first passenger and lift-off.", params: "5 600")]
	protected float m_fWaitSeconds;

	[Attribute("20", UIWidgets.EditBox, "A loaded helicopter waits this long for the other one to finish loading, in seconds, so they fly together.", params: "0 120")]
	protected float m_fFormationSeconds;

	[Attribute("120", UIWidgets.EditBox, "Seconds after the start of the match before the first lift-off. Same as the setup zone.", params: "0 3600")]
	protected float m_fSetupSeconds;

	[Attribute("60", UIWidgets.EditBox, "Seconds on the landing zone after which a passenger still in the seat is put out.", params: "10 600")]
	protected float m_fUnloadSeconds;

	[Attribute("180", UIWidgets.EditBox, "Seconds until a lost helicopter is replaced.", params: "10 3600")]
	protected float m_fReplaceSeconds;

	[Attribute("4", UIWidgets.EditBox, "On the first departures from the landing zone the enemy shoots at the empty helicopter. Later ones, and every loaded flight, get through unseen.", params: "0 100")]
	protected int m_iDeparturesUnderFire;

	[Attribute("45", UIWidgets.EditBox, "Closest two helicopters may come to each other in the air, in meters.", params: "20 500")]
	protected float m_fSeparation;

	[Attribute("10", UIWidgets.EditBox, "Seconds after getting out during which a passenger still cannot be hurt. Aboard he never is.", params: "0 120")]
	protected float m_fShieldSeconds;

	[Attribute("UK", UIWidgets.EditBox, "Faction whose players ride along.")]
	protected FactionKey m_sFaction;

	[Attribute("lz", UIWidgets.EditBox, "Key of the mission parameter in which that faction chooses its landing zone.")]
	protected string m_sZoneParameter;

	[Attribute("CIV", UIWidgets.EditBox, "Faction that AI soldiers take the helicopters for while they must not be shot at. The faction manager of the mission has to make it friendly with both sides.")]
	protected FactionKey m_sDisguise;

	protected GC_LobbyManager m_Manager;
	protected ref array<ref WADE_CL_ShuttleBird> m_aBirds = {};
	protected ref array<ref WADE_CL_Shield> m_aShields = {};
	protected string m_sZone;
	protected float m_fTime;
	protected int m_iDepartures;

	protected static ref array<ref WADE_CL_ShuttleScript> s_aRunning;

	protected static const int UPDATE_MS = 250;
	protected static const float UPDATE_SECONDS = 0.25;
	//! Seconds an empty helicopter waits so that nobody is under the wheels.
	protected static const float CLEAR_SECONDS = 2;
	//! Longest wait for someone who is still climbing in, in seconds past the lift-off time.
	protected static const float CLIMB_SECONDS = 8;
	//! Longest wait for a flight that stays clear of the other helicopter.
	protected static const float TRAFFIC_SECONDS = 60;
	protected static const float PAD_RADIUS = 12;

	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return m_aBirdNames && !m_aBirdNames.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool Run(GC_LobbyManager manager)
	{
		if (!Replication.IsServer() || !IsValid())
			return false;

		if (!s_aRunning)
			s_aRunning = {};

		if (s_aRunning.Contains(this))
			return true;

		m_sZone = WADE_CL_Tools.ReadChoice(manager, m_sFaction, m_sZoneParameter);
		foreach (int i, string name : m_aBirdNames)
		{
			IEntity helicopter = GetGame().GetWorld().FindEntityByName(name);
			if (!helicopter)
			{
				PrintFormat("WADE_CL | Helicopter %1 not found", name, level: LogLevel.ERROR);
				continue;
			}

			WADE_CL_ShuttleBird bird = new WADE_CL_ShuttleBird();
			bird.m_sName = name;
			bird.m_sCallsign = name;
			if (m_aCallsigns && i < m_aCallsigns.Count())
				bird.m_sCallsign = m_aCallsigns[i];

			bird.m_sPrefab = helicopter.GetPrefabData().GetPrefabName();
			helicopter.GetWorldTransform(bird.m_vPad);
			bird.m_Flight = WADE_CL_FlightComponent.Cast(helicopter.FindComponent(WADE_CL_FlightComponent));
			if (!bird.m_Flight || !bird.m_Flight.SelectZone(m_sZone))
			{
				PrintFormat("WADE_CL | Helicopter %1 has no flights", name, level: LogLevel.ERROR);
				continue;
			}

			m_aBirds.Insert(bird);
		}

		if (m_aBirds.IsEmpty())
			return false;

		m_Manager = manager;
		s_aRunning.Insert(this);
		GetGame().GetCallqueue().CallLater(Update, UPDATE_MS, true);
		PrintFormat("WADE_CL | Shuttle running with %1 helicopters to landing zone '%2'", m_aBirds.Count(), m_sZone);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Stop()
	{
		GetGame().GetCallqueue().Remove(Update);
		DropShields();
		m_aBirds.Clear();
		if (s_aRunning)
			s_aRunning.RemoveItem(this);
	}

	//------------------------------------------------------------------------------------------------
	protected void Update()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager != m_Manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			Stop();
			return;
		}

		m_fTime += UPDATE_SECONDS;
		FollowChoice();
		foreach (WADE_CL_ShuttleBird bird : m_aBirds)
		{
			bird.m_fStateTime += UPDATE_SECONDS;
			UpdateBird(bird);
		}

		UpdateShields();
	}

	//------------------------------------------------------------------------------------------------
	//! An admin can still move the landing zone during the match. It counts from the next flight in.
	protected void FollowChoice()
	{
		m_sZone = WADE_CL_Tools.ReadChoice(m_Manager, m_sFaction, m_sZoneParameter);
		foreach (WADE_CL_ShuttleBird bird : m_aBirds)
		{
			if (bird.m_eState == WADE_CL_EShuttleState.LOADING && bird.m_Flight)
				bird.m_Flight.SelectZone(m_sZone);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SetState(WADE_CL_ShuttleBird bird, WADE_CL_EShuttleState state)
	{
		PrintFormat("WADE_CL | %1: %2 -> %3 at %4 s", bird.m_sCallsign, typename.EnumToString(WADE_CL_EShuttleState, bird.m_eState), typename.EnumToString(WADE_CL_EShuttleState, state), m_fTime);
		bird.m_eState = state;
		bird.m_fStateTime = 0;
		bird.m_bCounting = false;
		bird.m_fEmpty = 0;
		bird.m_iCall = 0;
		bird.m_aTold.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateBird(WADE_CL_ShuttleBird bird)
	{
		if (bird.m_eState == WADE_CL_EShuttleState.LOST)
		{
			ReplaceBird(bird);
			return;
		}

		// The crew takes its seats a moment after the helicopter has appeared.
		if (bird.m_Flight && !bird.m_Flight.IsReady() && bird.m_fStateTime < 15)
			return;

		if (!bird.m_Flight || !bird.m_Flight.CanFly())
		{
			ShowRiders(bird, true);
			bird.m_aRiders.Clear();
			Announce(string.Format("We lost %1. Another helicopter is on its way to the airfield.", bird.m_sCallsign), bird.m_sCallsign);
			SetState(bird, WADE_CL_EShuttleState.LOST);
			return;
		}

		FindRiders(bird);
		switch (bird.m_eState)
		{
			case WADE_CL_EShuttleState.LOADING:
				UpdateLoading(bird);
				break;

			case WADE_CL_EShuttleState.INBOUND:
				UpdateInbound(bird);
				break;

			case WADE_CL_EShuttleState.UNLOADING:
				UpdateUnloading(bird);
				break;

			case WADE_CL_EShuttleState.RETURNING:
				UpdateReturning(bird);
				break;
		}
	}

	//------------------------------------------------------------------------------------------------
	// At the airfield
	//------------------------------------------------------------------------------------------------
	protected void UpdateLoading(WADE_CL_ShuttleBird bird)
	{
		bird.m_Flight.StartEngine();
		if (!bird.m_Flight.IsDisguised())
			bird.m_Flight.Disguise(GetDisguise());

		if (bird.m_aRiders.IsEmpty())
		{
			bird.m_bCounting = false;
			bird.m_aTold.Clear();
			return;
		}

		if (!bird.m_bCounting)
		{
			bird.m_bCounting = true;
			bird.m_fCountdown = m_fWaitSeconds;
			PrintFormat("WADE_CL | %1: first passenger aboard at %2 s", bird.m_sCallsign, m_fTime);
		}

		bird.m_fCountdown -= UPDATE_SECONDS;
		TellLiftOff(bird);
		if (bird.m_fCountdown > 0 || m_fTime < m_fSetupSeconds || !bird.m_Flight.IsRotorReady())
			return;

		if (!bird.m_bSettled && bird.m_fCountdown > -CLIMB_SECONDS)
			return;

		foreach (WADE_CL_ShuttleBird other : m_aBirds)
		{
			if (other == bird || other.m_eState != WADE_CL_EShuttleState.LOADING || !other.m_bCounting)
				continue;

			bool ready = other.m_fCountdown <= 0 && other.m_bSettled && other.m_Flight.IsRotorReady();
			if (ready && FlyFormation(bird, other))
				return;

			if (!ready && Math.Max(other.m_fCountdown, 0) - bird.m_fCountdown < m_fFormationSeconds)
				return;
		}

		FlyAlone(bird, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Tells everyone who sits down how long it still takes.
	protected void TellLiftOff(WADE_CL_ShuttleBird bird)
	{
		int seconds = Math.Ceil(Math.Max(bird.m_fCountdown, m_fSetupSeconds - m_fTime) / 5) * 5;
		string text = string.Format("Lifting off in %1 seconds.", seconds);
		if (seconds == 60)
			text = "Lifting off in one minute.";
		else if (seconds <= 0)
			text = "Lifting off.";

		array<IEntity> fresh = {};
		foreach (IEntity rider : bird.m_aRiders)
		{
			if (bird.m_aTold.Contains(rider))
				continue;

			bird.m_aTold.Insert(rider);
			fresh.Insert(rider);
		}

		Tell(fresh, bird.m_sCallsign, text);
	}

	//------------------------------------------------------------------------------------------------
	protected bool FlyFormation(WADE_CL_ShuttleBird first, WADE_CL_ShuttleBird second)
	{
		int flights = Math.Min(first.m_Flight.CountFlights(false), second.m_Flight.CountFlights(false));
		int index = PickOther(flights, first.m_iLastInbound);
		if (!second.m_Flight.CanFly() || !first.m_Flight.Fly(false, index))
			return false;

		second.m_Flight.Fly(false, index);
		PrintFormat("WADE_CL | %1 and %2 in formation, flight %3", first.m_sCallsign, second.m_sCallsign, index + 1);
		StartInbound(first, index);
		StartInbound(second, index);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void StartInbound(WADE_CL_ShuttleBird bird, int index)
	{
		bird.m_iLastInbound = index;
		Faction disguise = GetDisguise();
		bird.m_Flight.Disguise(disguise);
		foreach (IEntity rider : bird.m_aRiders)
		{
			bird.m_aHidden.Insert(rider);
			WADE_CL_FlightComponent.SetSeenAs(rider, disguise);
		}

		SetState(bird, WADE_CL_EShuttleState.INBOUND);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateInbound(WADE_CL_ShuttleBird bird)
	{
		float left = bird.m_Flight.GetSecondsLeft();
		if (bird.m_iCall == 0 && left < 60)
		{
			bird.m_iCall = 1;
			Tell(bird.m_aRiders, bird.m_sCallsign, "One minute.");
		}

		if (bird.m_iCall == 1 && left < 15)
		{
			bird.m_iCall = 2;
			Tell(bird.m_aRiders, bird.m_sCallsign, "Fifteen seconds.");
		}

		if (bird.m_Flight.IsFlying())
			return;

		Tell(bird.m_aRiders, bird.m_sCallsign, "We're down. Go, go, go!");
		ShowRiders(bird, true);
		SetState(bird, WADE_CL_EShuttleState.UNLOADING);
	}

	//------------------------------------------------------------------------------------------------
	// At the landing zone
	//------------------------------------------------------------------------------------------------
	protected void UpdateUnloading(WADE_CL_ShuttleBird bird)
	{
		ShowRiders(bird, false);
		if (!bird.m_aRiders.IsEmpty() || !bird.m_bSettled)
		{
			bird.m_fEmpty = 0;
			if (bird.m_fStateTime > m_fUnloadSeconds)
				PutOut(bird);

			return;
		}

		bird.m_fEmpty += UPDATE_SECONDS;
		if (bird.m_fEmpty < CLEAR_SECONDS || !bird.m_Flight.IsRotorReady() || !FlyAlone(bird, true))
			return;

		bool seen = m_iDepartures < m_iDeparturesUnderFire;
		m_iDepartures++;
		if (seen)
			bird.m_Flight.Disguise(null);
		else
			bird.m_Flight.Disguise(GetDisguise());
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateReturning(WADE_CL_ShuttleBird bird)
	{
		if (bird.m_Flight.IsFlying())
			return;

		bird.m_Flight.Refuel();
		bird.m_Flight.Disguise(GetDisguise());
		SetState(bird, WADE_CL_EShuttleState.LOADING);
	}

	//------------------------------------------------------------------------------------------------
	// Choosing a flight
	//------------------------------------------------------------------------------------------------
	//! A random flight that was not the last one.
	protected int PickOther(int count, int last)
	{
		if (count <= 1)
			return 0;

		int index = Math.RandomInt(0, count - 1);
		if (last >= 0 && index >= last)
			index++;

		return index;
	}

	//------------------------------------------------------------------------------------------------
	//! Starts a flight that stays clear of the other helicopter, wherever that one is going. False while there is none.
	protected bool FlyAlone(WADE_CL_ShuttleBird bird, bool outbound)
	{
		int last = bird.m_iLastInbound;
		if (outbound)
			last = bird.m_iLastOutbound;

		int count = bird.m_Flight.CountFlights(outbound);
		int first = PickOther(count, last);
		int best = -1;
		float widest = -1;
		for (int i; i < count; i++)
		{
			int index = (first + i) % count;
			float gap = GetGap(bird, bird.m_Flight.GetFlight(outbound, index));
			if (gap > widest)
			{
				widest = gap;
				best = index;
			}

			if (gap >= m_fSeparation)
				break;
		}

		float waited = bird.m_fStateTime;
		if (!outbound)
			waited = -bird.m_fCountdown;

		if (widest < m_fSeparation && waited < TRAFFIC_SECONDS)
			return false;

		if (best < 0 || !bird.m_Flight.Fly(outbound, best))
			return false;

		PrintFormat("WADE_CL | %1: flight %2, outbound %3, %4 m from other traffic", bird.m_sCallsign, best + 1, outbound, Math.Round(widest));
		if (outbound)
		{
			bird.m_iLastOutbound = best;
			SetState(bird, WADE_CL_EShuttleState.RETURNING);
		}
		else
		{
			StartInbound(bird, best);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Closest this flight would come to any other helicopter if it started now, in meters.
	protected float GetGap(WADE_CL_ShuttleBird bird, WADE_CL_FlightTrack track)
	{
		float gap = 100000;
		foreach (WADE_CL_ShuttleBird other : m_aBirds)
		{
			if (other == bird || !other.m_Flight || other.m_eState == WADE_CL_EShuttleState.LOST)
				continue;

			float duration = track.GetDuration();
			for (float seconds = 0; seconds <= duration; seconds += 0.5)
			{
				gap = Math.Min(gap, vector.Distance(track.GetPlace(seconds), other.m_Flight.GetPlaceIn(seconds)));
			}
		}

		return gap;
	}

	//------------------------------------------------------------------------------------------------
	// Passengers
	//------------------------------------------------------------------------------------------------
	protected bool IsAlive(IEntity person)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(person);
		return character && character.GetCharacterController() && !character.GetCharacterController().IsDead();
	}

	//------------------------------------------------------------------------------------------------
	//! Lists everyone aboard except the crew. Bodies are put out on the ground, so they do not block a seat.
	protected void FindRiders(WADE_CL_ShuttleBird bird)
	{
		bird.m_aRiders.Clear();
		bird.m_bSettled = true;
		array<BaseCompartmentSlot> seats = {};
		WADE_CL_FlightComponent.CollectSeats(bird.m_Flight.GetOwner(), seats);
		foreach (BaseCompartmentSlot seat : seats)
		{
			ChimeraCharacter occupant = ChimeraCharacter.Cast(seat.GetOccupant());
			if (!occupant || bird.m_Flight.IsCrew(occupant))
				continue;

			if (!IsAlive(occupant))
			{
				bool ejected;
				if (!bird.m_Flight.IsFlying())
					seat.EjectOccupant(true, false, ejected);

				continue;
			}

			bird.m_aRiders.Insert(occupant);
			CompartmentAccessComponent access = occupant.GetCompartmentAccessComponent();
			if (access && (access.IsGettingIn() || access.IsGettingOut()))
				bird.m_bSettled = false;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void PutOut(WADE_CL_ShuttleBird bird)
	{
		array<BaseCompartmentSlot> seats = {};
		WADE_CL_FlightComponent.CollectSeats(bird.m_Flight.GetOwner(), seats);
		foreach (BaseCompartmentSlot seat : seats)
		{
			ChimeraCharacter occupant = ChimeraCharacter.Cast(seat.GetOccupant());
			if (!occupant || bird.m_Flight.IsCrew(occupant) || !occupant.GetCompartmentAccessComponent())
				continue;

			if (!occupant.GetCompartmentAccessComponent().IsGettingOut())
				seat.EjectOccupant(true);
		}

		// Ask again in a few seconds, not four times a second.
		bird.m_fStateTime = m_fUnloadSeconds - 5;
	}

	//------------------------------------------------------------------------------------------------
	//! Lets the enemy see passengers again who have left the helicopter, or all of them.
	protected void ShowRiders(WADE_CL_ShuttleBird bird, bool all)
	{
		for (int i = bird.m_aHidden.Count() - 1; i >= 0; i--)
		{
			IEntity rider = bird.m_aHidden[i];
			if (!all && rider && bird.m_aRiders.Contains(rider))
				continue;

			WADE_CL_FlightComponent.SetSeenAs(rider, null);
			bird.m_aHidden.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody gets hurt aboard, nor in the first seconds after he got out.
	protected void UpdateShields()
	{
		array<IEntity> aboard = {};
		foreach (WADE_CL_ShuttleBird bird : m_aBirds)
		{
			foreach (IEntity rider : bird.m_aRiders)
			{
				aboard.Insert(rider);
				SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(rider);
				// Somebody else's protection is not ours to take away later.
				if (!damage || !damage.IsDamageHandlingEnabled())
					continue;

				damage.EnableDamageHandling(false);
				WADE_CL_Shield shield = new WADE_CL_Shield();
				shield.m_Person = rider;
				m_aShields.Insert(shield);
			}
		}

		for (int i = m_aShields.Count() - 1; i >= 0; i--)
		{
			WADE_CL_Shield shield = m_aShields[i];
			if (shield.m_Person && aboard.Contains(shield.m_Person))
			{
				shield.m_fOut = 0;
				continue;
			}

			shield.m_fOut += UPDATE_SECONDS;
			if (shield.m_Person && shield.m_fOut < m_fShieldSeconds)
				continue;

			DropShield(shield);
			m_aShields.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void DropShield(notnull WADE_CL_Shield shield)
	{
		if (!shield.m_Person)
			return;

		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(shield.m_Person);
		if (damage)
			damage.EnableDamageHandling(true);
	}

	//------------------------------------------------------------------------------------------------
	protected void DropShields()
	{
		foreach (WADE_CL_Shield shield : m_aShields)
		{
			DropShield(shield);
		}

		m_aShields.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected Faction GetDisguise()
	{
		FactionManager factions = GetGame().GetFactionManager();
		if (!factions)
			return null;

		return factions.GetFactionByKey(m_sDisguise);
	}

	//------------------------------------------------------------------------------------------------
	// Talking
	//------------------------------------------------------------------------------------------------
	protected void Tell(notnull array<IEntity> people, string callsign, string text)
	{
		GC_AdminSession session = GC_AdminSession.GetManager();
		if (!session || people.IsEmpty())
			return;

		PlayerManager playerManager = GetGame().GetPlayerManager();
		int messageId = session.NextMessageId();
		foreach (IEntity person : people)
		{
			int playerId = playerManager.GetPlayerIdFromControlledEntity(person);
			if (playerId <= 0)
				continue;

			GC_LobbyPlayerController controller = GC_LobbyPlayerController.Cast(playerManager.GetPlayerController(playerId));
			if (controller)
				controller.DeliverAdminMessage(messageId, 0, "Mission", GC_EAdminMessageAudience.SELECTED_PLAYERS, text, true, false, true, callsign);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Announce(string text, string callsign)
	{
		array<IEntity> everyone = {};
		PlayerManager playerManager = GetGame().GetPlayerManager();
		array<int> players = {};
		playerManager.GetPlayers(players);
		foreach (int playerId : players)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(playerManager.GetPlayerControlledEntity(playerId));
			if (character && character.GetFactionKey() == m_sFaction)
				everyone.Insert(character);
		}

		Tell(everyone, callsign, text);
	}

	//------------------------------------------------------------------------------------------------
	// Replacing a lost helicopter
	//------------------------------------------------------------------------------------------------
	protected void ReplaceBird(WADE_CL_ShuttleBird bird)
	{
		if (bird.m_fStateTime < m_fReplaceSeconds)
			return;

		vector pad = bird.m_vPad[3];
		PlayerManager playerManager = GetGame().GetPlayerManager();
		array<int> players = {};
		playerManager.GetPlayers(players);
		foreach (int playerId : players)
		{
			IEntity character = playerManager.GetPlayerControlledEntity(playerId);
			if (character && vector.DistanceXZ(character.GetOrigin(), pad) < PAD_RADIUS)
				return;
		}

		foreach (WADE_CL_ShuttleBird other : m_aBirds)
		{
			if (other != bird && other.m_Flight && vector.DistanceXZ(other.m_Flight.GetOwner().GetOrigin(), pad) < m_fSeparation)
				return;
		}

		if (bird.m_Flight)
		{
			bird.m_Flight.DeleteCrew();
			if (vector.DistanceXZ(bird.m_Flight.GetOwner().GetOrigin(), pad) < m_fSeparation)
				SCR_EntityHelper.DeleteEntityAndChildren(bird.m_Flight.GetOwner());
		}

		Resource resource = Resource.Load(bird.m_sPrefab);
		if (!resource || !resource.IsValid())
			return;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform = bird.m_vPad;
		IEntity helicopter = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
		if (!helicopter)
			return;

		bird.m_Flight = WADE_CL_FlightComponent.Cast(helicopter.FindComponent(WADE_CL_FlightComponent));
		if (bird.m_Flight)
			bird.m_Flight.SelectZone(m_sZone);

		SetState(bird, WADE_CL_EShuttleState.LOADING);
	}
}
