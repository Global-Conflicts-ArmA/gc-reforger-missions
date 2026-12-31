enum GENA_EStage
{
	WAITING,
	BOARDING,
	FLYING,
	CRASHED,
	HOLDING,
	REACHED
}

[EntityEditorProps(category: "GameScripted/Burn0ut7", description: "Gena Is Down: runs the shoot-down, the crew's hideout and the rescue.")]
class GENA_DirectorClass : GenericEntityClass
{
}

//! What the server remembers about one crew member.
class GENA_CrewMember
{
	//! Changes when somebody reconnects. The slot stays the same.
	int m_iPlayer;
	int m_iHind;
	GC_Slot m_Slot;
	//! Still known while the player is disconnected.
	ChimeraCharacter m_Character;
	//! In the house, or for the crew that got away, in control of its helicopter.
	bool m_bHoused;
	bool m_bDead;
	//! The slot has been marked as killed. A later change means that it got a new character.
	bool m_bSlotKilled;
}

//! Runs the story of the two helicopters. If both have a player crew, nobody knows which one gets hit before
//! the match starts. The crew that gets away flies on for the platoon. The server decides everything; each crew member's own machine
//! takes its seat, darkens the screen and leaves the seat again, because it owns that character.
class GENA_Director : GenericEntity
{
	protected static const ResourceName HIND = "{6E1D0A5B7C3F4E21}worlds/Burn0ut7/GenaIsDown/Prefabs/GENA_Mi24V.et";
	protected static const ResourceName PILOT = "{5601772757B7D7FA}Prefabs/Characters/Factions/OPFOR/RHS_AFRF/RHS Inherits/MSV/VKPO_Demiseason/Character_RHS_RF_MSV_VKPO_DS_Pilot_P.et";
	protected static const ResourceName BARRICADE = "{6E1D0A5B7C3F4E51}worlds/Burn0ut7/GenaIsDown/Prefabs/GENA_Barricade.et";
	protected static const ResourceName BEACON = "{6E1D0A5B7C3F4E52}worlds/Burn0ut7/GenaIsDown/Prefabs/GENA_Beacon.et";

	protected static const string FLAG_REACHED = "gena_reached";
	protected static const string FLAG_EMPTY = "gena_nobody_flew";
	protected static const string FLAG_LOST = "gena_lost";

	//! Milliseconds between two looks at the flight. Only while the crews are on their way.
	protected static const int TICK = 250;
	//! How often the own character is looked for after the crash, one minute in all.
	protected static const int MOST_SEAT_TRIES = 240;
	//! Seconds to wait for the character of somebody who took a crew slot.
	protected static const float SETTLE_LIMIT = 60;
	//! The helicopters hang at their start, hidden by the black screen, until everybody sits and the rotors turn.
	protected static const float BOARDING_TIME = 1;
	protected static const float BOARDING_LIMIT = 8;
	protected static const float CRASH_LIMIT = 4;
	//! The story goes on after this long, even if somebody of the crew has not made it into the house.
	protected static const float HOUSE_LIMIT = 12;
	protected static const float WAKE_TIME = 2;
	//! The crew cannot be hurt for this long after waking up, so nobody is shot at a window with a dark screen.
	protected static const float SHIELD_TIME = 45;
	//! Black falls this fast once the helicopter hits the ground.
	protected static const float IMPACT_FADE = 0.08;
	//! Seconds the helicopter that got away stands on the pad, engine off, before its crew gets control.
	protected static const float SHUTDOWN_TIME = 3;
	//! Meters around the outpost place where a late crew member counts as arrived.
	protected static const float OUTPOST_REACH = 20;
	//! It would lift off again if it was let go before the rotor has slowed down.
	protected static const float LONGEST_SHUTDOWN = 20;
	//! The search circle. The house is always inside it, but not in its middle.
	protected static const float CIRCLE_RADIUS = 140;
	protected static const float CIRCLE_OFFSET = 90;

	[Attribute("", UIWidgets.EditBox, "World names of the two playable crew groups, lead helicopter first.", category: "Gena Is Down")]
	protected ref array<string> m_aCrewGroups;

	[Attribute("", UIWidgets.Coords, "Where somebody starts who takes a slot of the crew that got away late: pilot, then operator.", category: "Gena Is Down")]
	protected ref array<vector> m_aOutpostPlaces;

	[Attribute("GENA_BEACON_CIRCLE", UIWidgets.EditBox, "World name of the map shape that shows the beacon's area.", category: "Gena Is Down")]
	protected string m_sBeaconCircle;

	[Attribute("GENA_HOUSE_LIMIT", UIWidgets.EditBox, "World name of the AO limit that keeps the crew in its house.", category: "Gena Is Down")]
	protected string m_sHouseLimit;

	[Attribute("", UIWidgets.EditBox, "World names of the radius areas where the crew can be handed over.", category: "Gena Is Down")]
	protected ref array<string> m_aPickupAreas;

	[Attribute("", UIWidgets.Object, "Houses the crew can wake up in. One is picked at random.", category: "Gena Is Down")]
	protected ref array<ref GENA_Hideout> m_aHideouts;

	[Attribute("", UIWidgets.ResourceNamePicker, "Squads that attack the crew's house. One is picked at random each time.", "et", category: "Gena Is Down")]
	protected ref array<ResourceName> m_aAttackSquads;

	[Attribute("", UIWidgets.Coords, "World positions around town where the attacking squads appear.", category: "Gena Is Down")]
	protected ref array<vector> m_aAttackPlaces;

	[Attribute("55", UIWidgets.EditBox, "Meters per second.", category: "Flight")]
	protected float m_fSpeed;

	[Attribute("", UIWidgets.Coords, "World positions of the lead helicopter up to the place of the hit.", category: "Flight")]
	protected ref array<vector> m_aLeadPath;

	[Attribute("", UIWidgets.Coords, "World positions of the wingman up to the place of the hit.", category: "Flight")]
	protected ref array<vector> m_aWingPath;

	[Attribute("", UIWidgets.Coords, "World positions after the hit. The last one is the crash site.", category: "Flight")]
	protected ref array<vector> m_aFallPath;

	[Attribute("", UIWidgets.Coords, "World positions of the helicopter that gets away. It lands below the last one.", category: "Flight")]
	protected ref array<vector> m_aEscapePath;

	[Attribute("", UIWidgets.Coords, "World positions the ground fire comes from. The first one also fires the missile that hits.", category: "Flight")]
	protected ref array<vector> m_aGuns;

	[Attribute("0 0 0", UIWidgets.Coords, "Middle of the area both helicopters strafe.", category: "Flight")]
	protected vector m_vTown;

	[RplProp(onRplName: "OnStageChanged")]
	protected GENA_EStage m_eStage;
	[RplProp(onRplName: "OnSeatsChanged")]
	//! Player ids: pilot and operator of the lead, then pilot and operator of the wingman.
	protected ref array<int> m_aSeats = {0, 0, 0, 0};
	//! Index of the helicopter that gets hit.
	[RplProp()]
	protected int m_iDowned = -1;
	[RplProp()]
	protected int m_iHideout;
	[RplProp()]
	protected RplId m_LeadId = RplId.Invalid();
	[RplProp()]
	protected RplId m_WingmanId = RplId.Invalid();

	//! The pilot of the helicopter that got away flies it.
	[RplProp(onRplName: "OnHandedOver")]
	protected bool m_bHandedOver;

	protected static GENA_Director s_Instance;

	protected float m_fStageStart;
	protected float m_fSettleStart;
	protected bool m_bStarted;
	protected bool m_bBusy;
	protected bool m_bSeating;
	protected int m_iSeatTries;
	protected bool m_bHouseLimited;
	protected bool m_bExposed;
	//! Somebody was in the helicopter that went down, even if nobody of them is left.
	protected bool m_bHadCrew;
	//! The match started without any crew. Whoever takes a crew slot later is already in the house.
	protected bool m_bNobodyFlew;
	//! The one that is hit and the one that gets away.
	protected IEntity m_Hind;
	protected IEntity m_Spared;
	protected AIGroup m_AICrew;
	protected IEntity m_House;
	protected bool m_bWrecked;
	protected ref array<ref GENA_CrewMember> m_aCrew = {};
	//! Bodies of players who left for good. Whoever takes one over stays where it is.
	protected ref array<IEntity> m_aLeftBodies = {};
	protected ref GENA_CrewScreen m_Screen;
	protected ref GENA_HouseWaves m_Waves;
	//! The local crew member's own access component, watched during the flight.
	protected SCR_CompartmentAccessComponent m_Access;

	//------------------------------------------------------------------------------------------------
	static GENA_Director GetInstance()
	{
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	//! True for the crew that was shot down. The other crew counts as part of the platoon.
	bool IsCrew(IEntity character)
	{
		int player = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(character);
		return m_iDowned >= 0 && GetHindOf(player) == m_iDowned;
	}

	//------------------------------------------------------------------------------------------------
	//! Index of the helicopter a player crews, or -1.
	protected int GetHindOf(int player)
	{
		if (player <= 0)
			return -1;

		int seat = m_aSeats.Find(player);
		if (seat < 0)
			return -1;

		return seat / 2;
	}

	//------------------------------------------------------------------------------------------------
	GENA_EStage GetStage()
	{
		return m_eStage;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetStage(GENA_EStage stage)
	{
		m_eStage = stage;
		m_fStageStart = GetWorld().GetWorldTime();
		PrintFormat("GENA | stage %1", typename.EnumToString(GENA_EStage, stage));
		Replication.BumpMe();
		OnStageChanged();
	}

	//------------------------------------------------------------------------------------------------
	protected float GetStageTime()
	{
		return (GetWorld().GetWorldTime() - m_fStageStart) * 0.001;
	}

	//------------------------------------------------------------------------------------------------
	// Server
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	//! Called by the mission framework when the match starts.
	void StartStory(GC_LobbyManager manager)
	{
		if (m_bStarted || !Replication.IsServer())
			return;

		m_bStarted = true;
		m_fStageStart = GetWorld().GetWorldTime();
		SCR_BaseGameMode mode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		mode.GetOnPlayerSpawned().Insert(OnPlayerSpawned);
		mode.GetOnPlayerKilled().Insert(OnPlayerKilled);
		manager.m_OnSlotPresentationChanged.Insert(OnSlotChanged);
		UpdateCrew(manager);
		StartJob();
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody took or left a slot, also after a reconnect or when joining late.
	protected void OnSlotChanged(GC_Slot slot)
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return;

		UpdateCrew(manager);
		UpdateSiege();
		ReportLoss();
		if (!IsSettled() || IsSomebodyOut())
			StartJob();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPlayerSpawned(int player, IEntity character)
	{
		if (FindMember(player) && (!IsSettled() || IsSomebodyOut()))
			StartJob();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPlayerKilled(notnull SCR_InstigatorContextData data)
	{
		GENA_CrewMember member = FindMember(data.GetVictimPlayerID());
		if (!member || member.m_bDead)
			return;

		member.m_bDead = true;
		UpdateSiege();
		ReportLoss();
	}

	//------------------------------------------------------------------------------------------------
	//! The rotors, the flight and the seats report nothing when they are done, so this looks at them four times a
	//! second. It stops once the flight is over and everybody is where they belong, about two minutes into the match.
	protected void StartJob()
	{
		m_fSettleStart = GetWorld().GetWorldTime();
		if (m_bBusy)
			return;

		m_bBusy = true;
		GetGame().GetCallqueue().CallLater(UpdateFlight, TICK, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateFlight()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager || manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
		{
			StopJob();
			return;
		}

		switch (m_eStage)
		{
			case GENA_EStage.WAITING:
				StartFlight();
				break;

			case GENA_EStage.BOARDING:
				if (GetStageTime() >= BOARDING_LIMIT || (GetStageTime() >= BOARDING_TIME && IsReadyToFly()))
					Depart();
				break;

			case GENA_EStage.FLYING:
				if (IsFlightOver(m_Hind))
					SetStage(GENA_EStage.CRASHED);
				break;

			case GENA_EStage.CRASHED:
				WakeCrew(manager);
				break;
		}

		if (m_eStage >= GENA_EStage.CRASHED)
			PutCrewInside();

		UpdateSpared();
		if (!IsSettled())
			return;

		StopJob();
		Print("GENA | everybody is in place");
	}

	//------------------------------------------------------------------------------------------------
	protected void StopJob()
	{
		m_bBusy = false;
		GetGame().GetCallqueue().Remove(UpdateFlight);
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody of the crews still has to be brought to the house or to the outpost.
	protected bool IsSomebodyOut()
	{
		foreach (GENA_CrewMember member : m_aCrew)
		{
			if (!member.m_bHoused && !member.m_bDead)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Nothing is left to do for the flight or for anybody who holds a crew slot.
	protected bool IsSettled()
	{
		if (m_eStage < GENA_EStage.HOLDING || !m_bHandedOver)
			return false;

		bool isLate = GetWorld().GetWorldTime() - m_fSettleStart > SETTLE_LIMIT * 1000;
		foreach (GENA_CrewMember member : m_aCrew)
		{
			if (!member.m_bHoused && !member.m_bDead && !isLate)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void WakeCrew(GC_LobbyManager manager)
	{
		if (AreCrewOut() || GetStageTime() >= CRASH_LIMIT)
			Wreck();

		if (!m_bWrecked || GetStageTime() < WAKE_TIME || (!AreCrewHoused() && GetStageTime() < HOUSE_LIMIT))
			return;

		m_fSettleStart = GetWorld().GetWorldTime();
		GetGame().GetCallqueue().CallLater(ExposeCrew, SHIELD_TIME * 1000);
		SetStage(GENA_EStage.HOLDING);
		UpdateCrew(manager);
		UpdateSiege();
	}

	//------------------------------------------------------------------------------------------------
	protected void ExposeCrew()
	{
		m_bExposed = true;
		foreach (GENA_CrewMember member : m_aCrew)
		{
			if (member.m_iHind == m_iDowned)
				Protect(member, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected array<ref GC_Slot> GetCrewSlots(GC_LobbyManager manager, string groupName)
	{
		SCR_AIGroup group = SCR_AIGroup.Cast(GetWorld().FindEntityByName(groupName));
		if (!group)
			return {};

		return manager.GetSlotsForGroup(group);
	}

	//------------------------------------------------------------------------------------------------
	//! Notes who holds the crew slots. Somebody who disconnects stays in the crew until Lobby gives the slot away.
	protected void UpdateCrew(GC_LobbyManager manager)
	{
		array<int> seats = {0, 0, 0, 0};
		foreach (int hind, string groupName : m_aCrewGroups)
		{
			foreach (GC_Slot slot : GetCrewSlots(manager, groupName))
			{
				int seat = slot.GetGroupSlotIndex();
				UpdateMember(slot, hind, seat);
				if (slot.GetPlayerId() > 0 && seat >= 0 && seat < 2)
					seats[hind * 2 + seat] = slot.GetPlayerId();
			}

			// The pilot seat must be taken, so an operator flying alone sits there.
			if (seats[hind * 2] == 0)
			{
				seats[hind * 2] = seats[hind * 2 + 1];
				seats[hind * 2 + 1] = 0;
			}
		}

		if (m_bNobodyFlew && m_eStage == GENA_EStage.HOLDING)
			ChooseLateCrew();

		// Nobody changes seats in the air.
		if (m_eStage == GENA_EStage.FLYING || m_eStage == GENA_EStage.CRASHED)
			return;

		bool changed;
		foreach (int i, int player : seats)
		{
			if (m_aSeats[i] != player)
				changed = true;
		}

		if (!changed)
			return;

		m_aSeats.Copy(seats);
		Replication.BumpMe();
		OnSeatsChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody flew, so the first ones to take a crew slot are the ones to rescue, for as long as they stay.
	protected void ChooseLateCrew()
	{
		if (m_iDowned >= 0 && CountCrew(m_iDowned) > 0)
			return;

		int downed = -1;
		if (CountCrew(0) > 0)
			downed = 0;
		else if (CountCrew(1) > 0)
			downed = 1;

		if (downed == m_iDowned)
			return;

		m_iDowned = downed;
		m_bHadCrew = downed >= 0;
		foreach (GENA_CrewMember member : m_aCrew)
			member.m_bHoused = false;

		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateMember(GC_Slot slot, int hind, int seat)
	{
		if (seat < 0 || seat > 1)
			return;

		GENA_CrewMember member;
		foreach (GENA_CrewMember other : m_aCrew)
		{
			if (other.m_Slot == slot)
				member = other;
		}

		bool isKilled = slot.IsKIA();
		if (member && (slot.GetState() == GC_SlotState.FREE || (member.m_bSlotKilled && !isKilled)))
		{
			// Whoever leaves the slot may already control a spectator or a new body, so only the old one counts here.
			SetProtected(member.m_Character, false);
			if (member.m_bHoused && member.m_Character)
				m_aLeftBodies.Insert(member.m_Character);

			// A late crew that died stays the crew, so that the rescue counts as failed.
			if (member.m_bDead)
				m_bNobodyFlew = false;

			m_aCrew.RemoveItem(member);
			member = null;
		}

		int player = slot.GetPlayerId();
		if (!member)
		{
			if (player <= 0 || isKilled)
				return;

			member = new GENA_CrewMember();
			member.m_Slot = slot;
			member.m_iHind = hind;
			member.m_iPlayer = player;
			member.m_Character = ChimeraCharacter.Cast(slot.GetEntity());
			member.m_bHoused = member.m_Character && m_aLeftBodies.Contains(member.m_Character);
			m_aCrew.Insert(member);
			if (hind == m_iDowned)
				m_bHadCrew = true;
		}

		if (isKilled)
		{
			member.m_bSlotKilled = true;
			member.m_bDead = true;
		}

		// An admin gave the player a new body, which has to be placed again.
		if (member.m_bHoused && slot.GetEntity() && slot.GetEntity() != member.m_Character && !IsAlive(member.m_Character))
		{
			member.m_bHoused = false;
			member.m_Character = ChimeraCharacter.Cast(slot.GetEntity());
		}

		if (player <= 0 || player == member.m_iPlayer)
			return;

		// Back after a disconnect: the same seat, also in the air.
		int old = m_aSeats.Find(member.m_iPlayer);
		member.m_iPlayer = player;
		if (old < 0)
			return;

		m_aSeats[old] = player;
		Replication.BumpMe();
		OnSeatsChanged();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsAlive(ChimeraCharacter character)
	{
		if (!character)
			return false;

		return character.GetCharacterController().GetLifeState() != ECharacterLifeState.DEAD;
	}

	//------------------------------------------------------------------------------------------------
	protected GENA_CrewMember FindMember(int player)
	{
		foreach (GENA_CrewMember member : m_aCrew)
		{
			if (member.m_iPlayer == player)
				return member;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static ChimeraCharacter GetCharacter(int player)
	{
		return ChimeraCharacter.Cast(GetGame().GetPlayerManager().GetPlayerControlledEntity(player));
	}

	//------------------------------------------------------------------------------------------------
	//! Players show up in their characters a moment after the match starts, so the flight waits for them.
	protected void StartFlight()
	{
		if (GetStageTime() < 1)
			return;

		if (GetStageTime() < 20)
		{
			foreach (GENA_CrewMember member : m_aCrew)
			{
				if (!GetCharacter(member.m_iPlayer))
					return;
			}
		}

		PlaceBarricades();
		if (m_aCrew.IsEmpty())
		{
			m_bNobodyFlew = true;
			SetStage(GENA_EStage.HOLDING);
			return;
		}

		foreach (GENA_CrewMember member : m_aCrew)
			Protect(member, true);

		m_iDowned = ChooseDowned();
		m_bHadCrew = CountCrew(m_iDowned) > 0;
		array<vector> hitPath = {};
		array<vector> freePath = {};
		if (m_iDowned == 0)
		{
			hitPath.Copy(m_aLeadPath);
			freePath.Copy(m_aWingPath);
		}
		else
		{
			hitPath.Copy(m_aWingPath);
			freePath.Copy(m_aLeadPath);
		}

		vector hitPlace = hitPath[hitPath.Count() - 1];
		vector freePlace = freePath[freePath.Count() - 1];
		hitPath.InsertAll(m_aFallPath);
		freePath.InsertAll(m_aEscapePath);
		m_Hind = SpawnHind(hitPath, hitPlace, true);
		m_Spared = SpawnHind(freePath, freePlace, false);
		if (!m_Hind || !m_Spared)
		{
			Print("GENA | the helicopter did not spawn", LogLevel.ERROR);
			SetStage(GENA_EStage.CRASHED);
			return;
		}

		SeatAICrew(m_Hind, m_iDowned);
		SeatAICrew(m_Spared, 1 - m_iDowned);

		m_LeadId = GetRplId(m_Hind);
		m_WingmanId = GetRplId(m_Spared);
		if (m_iDowned == 1)
		{
			m_LeadId = GetRplId(m_Spared);
			m_WingmanId = GetRplId(m_Hind);
		}

		PrintFormat("GENA | helicopter %1 goes down, crews %2 and %3", m_iDowned, CountCrew(0), CountCrew(1));
		SetStage(GENA_EStage.BOARDING);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsReadyToFly()
	{
		foreach (GENA_CrewMember member : m_aCrew)
		{
			ChimeraCharacter character = GetCharacter(member.m_iPlayer);
			if (character && !character.IsInVehicle())
				return false;
		}

		return IsSpunUp(m_Hind) && IsSpunUp(m_Spared);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsSpunUp(IEntity hind)
	{
		return !hind || GENA_HindComponent.Cast(hind.FindComponent(GENA_HindComponent)).IsSpunUp();
	}

	//------------------------------------------------------------------------------------------------
	protected void Depart()
	{
		PrintFormat("GENA | takes off after %1 s, rotors at speed: %2 %3", GetStageTime(), IsSpunUp(m_Hind), IsSpunUp(m_Spared));
		if (m_Hind)
			GENA_HindComponent.Cast(m_Hind.FindComponent(GENA_HindComponent)).Depart();
		if (m_Spared)
			GENA_HindComponent.Cast(m_Spared.FindComponent(GENA_HindComponent)).Depart();

		SetStage(GENA_EStage.FLYING);
	}

	//------------------------------------------------------------------------------------------------
	//! An even chance if both helicopters have a player crew. Otherwise it is the one that has players, because
	//! there would be nobody to rescue from the other one.
	protected int ChooseDowned()
	{
		if (CountCrew(0) == 0)
			return 1;

		if (CountCrew(1) == 0)
			return 0;

		return Math.RandomInt(0, 2);
	}

	//------------------------------------------------------------------------------------------------
	protected int CountCrew(int hind)
	{
		int count;
		foreach (GENA_CrewMember member : m_aCrew)
		{
			if (member.m_iHind == hind)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected static RplId GetRplId(IEntity entity)
	{
		return RplComponent.Cast(entity.FindComponent(RplComponent)).Id();
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] peakPlace Place on the path where the ground fire is at its worst.
	//! \param[in] isHit A missile hits at that place.
	protected IEntity SpawnHind(array<vector> places, vector peakPlace, bool isHit)
	{
		GENA_FlightPath path = new GENA_FlightPath(places, m_fSpeed, 0, 0, !isHit);
		float peak = FindMoment(path, peakPlace);
		float hit;
		if (isHit)
			hit = peak;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		path.GetTransform(0, params.Transform);
		IEntity hind = GetGame().SpawnEntityPrefab(Resource.Load(HIND), GetWorld(), params);
		if (!hind)
			return null;

		SCR_DamageManagerComponent.GetDamageManager(hind).EnableDamageHandling(false);
		GENA_HindComponent.Cast(hind.FindComponent(GENA_HindComponent)).Fly(places, m_fSpeed, hit, peak, m_aGuns, m_vTown, !isHit);
		return hind;
	}

	//------------------------------------------------------------------------------------------------
	protected float FindMoment(GENA_FlightPath path, vector place)
	{
		float best;
		float closest = float.MAX;
		for (float moment = 0; moment < path.GetDuration(); moment += 0.1)
		{
			float distance = vector.DistanceSq(path.GetPlace(moment), place);
			if (distance >= closest)
				continue;

			closest = distance;
			best = moment;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected void SeatAICrew(IEntity hind, int index)
	{
		if (CountCrew(index) > 0)
			return;

		SeatAI(hind, ECompartmentType.PILOT);
		SeatAI(hind, ECompartmentType.TURRET);
	}

	//------------------------------------------------------------------------------------------------
	protected void SeatAI(IEntity hind, ECompartmentType type)
	{
		if (!hind)
			return;

		BaseCompartmentSlot seat = FindSeat(hind, type);
		if (seat)
			seat.SpawnCharacterInCompartment(PILOT, m_AICrew);
	}

	//------------------------------------------------------------------------------------------------
	//! Makes room for players who took the slots of the helicopter that gets away while it was in the air.
	protected void RemoveAICrew()
	{
		if (!m_AICrew)
			return;

		array<AIAgent> agents = {};
		m_AICrew.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			IEntity character = agent.GetControlledEntity();
			if (character)
				SCR_EntityHelper.DeleteEntityAndChildren(character);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The operator's seat belongs to the gun turret, which is an entity of its own on the helicopter.
	protected static BaseCompartmentSlot FindSeat(IEntity entity, ECompartmentType type)
	{
		SCR_BaseCompartmentManagerComponent seats = SCR_BaseCompartmentManagerComponent.Cast(entity.FindComponent(SCR_BaseCompartmentManagerComponent));
		if (seats)
		{
			array<BaseCompartmentSlot> found = {};
			seats.GetCompartmentsOfType(found, type);
			if (!found.IsEmpty())
				return found[0];
		}

		IEntity child = entity.GetChildren();
		while (child)
		{
			BaseCompartmentSlot seat = FindSeat(child, type);
			if (seat)
				return seat;

			child = child.GetSibling();
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsFlightOver(IEntity hind)
	{
		if (!hind)
			return true;

		GENA_HindComponent flight = GENA_HindComponent.Cast(hind.FindComponent(GENA_HindComponent));
		return flight.GetClock() >= flight.GetDuration();
	}

	//------------------------------------------------------------------------------------------------
	protected void Protect(GENA_CrewMember member, bool protect)
	{
		ChimeraCharacter character = GetCharacter(member.m_iPlayer);
		if (character)
			member.m_Character = character;

		SetProtected(member.m_Character, protect);
	}

	//------------------------------------------------------------------------------------------------
	protected static void SetProtected(ChimeraCharacter character, bool protect)
	{
		if (character)
			SCR_DamageManagerComponent.GetDamageManager(character).EnableDamageHandling(!protect);
	}

	//------------------------------------------------------------------------------------------------
	protected bool AreCrewOut()
	{
		foreach (GENA_CrewMember member : m_aCrew)
		{
			ChimeraCharacter character = GetCharacter(member.m_iPlayer);
			if (member.m_iHind == m_iDowned && character && character.IsInVehicle())
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool AreCrewHoused()
	{
		foreach (GENA_CrewMember member : m_aCrew)
		{
			if (member.m_iHind == m_iDowned && !member.m_bHoused && !member.m_bDead && GetCharacter(member.m_iPlayer))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Wreck()
	{
		if (m_bWrecked)
			return;

		m_bWrecked = true;
		if (!m_Hind)
			return;

		EjectDisconnected();

		GENA_HindComponent.Cast(m_Hind.FindComponent(GENA_HindComponent)).LetGo();
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(m_Hind);
		damage.EnableDamageHandling(true);
		damage.SetHealthScaled(0);
	}

	//------------------------------------------------------------------------------------------------
	//! Players get out on their own machine. The body of somebody who is disconnected belongs to the server.
	protected void EjectDisconnected()
	{
		foreach (GENA_CrewMember member : m_aCrew)
		{
			if (member.m_iHind != m_iDowned || GetCharacter(member.m_iPlayer) || !IsAlive(member.m_Character) || !member.m_Character.IsInVehicle())
				continue;

			vector transform[4];
			Math3D.MatrixIdentity4(transform);
			transform[3] = m_aHideouts[m_iHideout].m_vPilotPlace;
			member.m_Character.GetCompartmentAccessComponent().GetOutVehicle_NoDoor(transform, false, true);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Everybody of the downed crew ends up in the house. From then on the house limit keeps them there.
	protected void PutCrewInside()
	{
		foreach (GENA_CrewMember member : m_aCrew)
		{
			if (member.m_iHind != m_iDowned || member.m_bHoused || member.m_bDead)
				continue;

			ChimeraCharacter character = GetCharacter(member.m_iPlayer);
			if (!character || character.IsInVehicle())
				continue;

			if (IsInHouse(character.GetOrigin()))
			{
				member.m_bHoused = true;
				if (m_bExposed)
					Protect(member, false);

				continue;
			}

			vector place = m_aHideouts[m_iHideout].m_vPilotPlace;
			if (IsOperator(member.m_iPlayer))
				place = m_aHideouts[m_iHideout].m_vOperatorPlace;

			Move(character, place);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A player's own machine decides where the character is, so Lobby asks that machine to move it.
	protected static void Move(ChimeraCharacter character, vector place)
	{
		SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.Cast(character.FindComponent(SCR_EditableEntityComponent));
		if (!editable)
			return;

		vector transform[4];
		character.GetWorldTransform(transform);
		transform[3] = place;
		editable.GC_SetBoundaryTransform(transform);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOperator(int player)
	{
		return player == m_aSeats[1] || player == m_aSeats[3];
	}

	//------------------------------------------------------------------------------------------------
	//! The other helicopter lands at the outpost and shuts down. Then its crew takes over.
	protected void UpdateSpared()
	{
		if (!m_bHandedOver)
		{
			if (m_eStage <= GENA_EStage.BOARDING || !IsFlightOver(m_Spared))
				return;

			if (m_Spared && CountCrew(1 - m_iDowned) > 0)
			{
				GENA_HindComponent flight = GENA_HindComponent.Cast(m_Spared.FindComponent(GENA_HindComponent));
				if (flight.GetClock() < flight.GetDuration() + SHUTDOWN_TIME || (!flight.IsSpunDown() && flight.GetClock() < flight.GetDuration() + LONGEST_SHUTDOWN))
					return;

				RemoveAICrew();
				SCR_DamageManagerComponent.GetDamageManager(m_Spared).EnableDamageHandling(true);
				flight.LetGo();
				Print("GENA | the pilot has control");
			}
			else if (m_Spared)
			{
				SCR_EntityHelper.DeleteEntityAndChildren(m_Spared);
				m_Spared = null;
			}

			m_bHandedOver = true;
			m_fSettleStart = GetWorld().GetWorldTime();
			Replication.BumpMe();
			OnHandedOver();
		}

		foreach (GENA_CrewMember member : m_aCrew)
		{
			if (member.m_iHind == m_iDowned || member.m_bHoused || member.m_bDead)
				continue;

			ChimeraCharacter character = GetCharacter(member.m_iPlayer);
			if (!character)
				continue;

			// Somebody who takes one of these slots late starts at the outpost.
			vector place = GetOutpostPlace(member.m_iPlayer);
			if (!character.IsInVehicle() && vector.DistanceXZ(character.GetOrigin(), place) > OUTPOST_REACH)
			{
				Move(character, place);
				continue;
			}

			member.m_bHoused = true;
			Protect(member, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected vector GetOutpostPlace(int player)
	{
		if (IsOperator(player))
			return m_aOutpostPlaces[1];

		return m_aOutpostPlaces[0];
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsInHouse(vector place)
	{
		if (!m_House)
			return vector.DistanceXZ(place, m_aHideouts[m_iHideout].m_vPilotPlace) < 12;

		vector low;
		vector high;
		m_House.GetBounds(low, high);
		vector local = m_House.CoordToLocal(place);
		return local[0] > low[0] && local[0] < high[0] && local[2] > low[2] && local[2] < high[2] && local[1] > low[1] - 1;
	}

	//------------------------------------------------------------------------------------------------
	//! True once everybody of the downed crew who is still alive stands at a pickup area.
	bool IsCrewAtPickup()
	{
		if (m_eStage != GENA_EStage.REACHED)
			return false;

		int alive;
		foreach (GENA_CrewMember member : m_aCrew)
		{
			ChimeraCharacter character = GetCharacter(member.m_iPlayer);
			if (!character || member.m_bDead || member.m_iHind != m_iDowned)
				continue;

			if (!IsAtPickup(character.GetOrigin()))
				return false;

			alive++;
		}

		return alive > 0;
	}

	//------------------------------------------------------------------------------------------------
	//! The rescue has failed once the platoon knows that the whole crew is dead, or has left the game for good.
	protected void ReportLoss()
	{
		if (m_eStage == GENA_EStage.REACHED && m_bHadCrew && AreCrewDead())
			GC_LobbyManager.GetManager().CallFlag(FLAG_LOST);
	}

	//------------------------------------------------------------------------------------------------
	//! The house is attacked and closed until the platoon arrives, but only while somebody in it is alive.
	protected void UpdateSiege()
	{
		bool isHeld = m_eStage == GENA_EStage.HOLDING && !AreCrewDead();
		if (isHeld && !m_Waves)
			m_Waves = new GENA_HouseWaves(m_aAttackSquads, m_aAttackPlaces, m_aHideouts[m_iHideout].m_vPilotPlace);

		if (m_Waves)
			m_Waves.SetRunning(isHeld);

		if (isHeld != m_bHouseLimited)
			LimitHouse(isHeld);
	}

	//------------------------------------------------------------------------------------------------
	//! Lets Lobby's own AO limit hold the crew. It only applies to what the helicopter crews wear and carry.
	protected void LimitHouse(bool enable)
	{
		GC_AOLimitEntity limit = GC_AOLimitEntity.Cast(GetWorld().FindEntityByName(m_sHouseLimit));
		if (!limit || !m_House)
		{
			Print("GENA | the house has no limit", LogLevel.ERROR);
			return;
		}

		m_bHouseLimited = enable;
		if (enable)
		{
			vector low;
			vector high;
			m_House.GetBounds(low, high);
			array<vector> corners = {};
			corners.Insert(m_House.CoordToParent(low));
			corners.Insert(m_House.CoordToParent(Vector(high[0], low[1], low[2])));
			corners.Insert(m_House.CoordToParent(Vector(high[0], low[1], high[2])));
			corners.Insert(m_House.CoordToParent(Vector(low[0], low[1], high[2])));
			limit.SetPolygon(corners, false, "");
		}

		PrintFormat("GENA | house limit on %1, accepted %2", enable, limit.SetEnabled(enable));
	}

	//------------------------------------------------------------------------------------------------
	//! Also true when nobody of them is left in the game.
	protected bool AreCrewDead()
	{
		foreach (GENA_CrewMember member : m_aCrew)
		{
			if (member.m_iHind == m_iDowned && !member.m_bDead)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAtPickup(vector place)
	{
		foreach (string name : m_aPickupAreas)
		{
			GC_RadiusAreaEntity area = GC_RadiusAreaEntity.Cast(GetWorld().FindEntityByName(name));
			if (area && vector.DistanceXZ(place, area.GetOrigin()) <= area.GetRadius())
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnBeaconUsed()
	{
		if (m_eStage != GENA_EStage.HOLDING)
			return;

		SetStage(GENA_EStage.REACHED);
		UpdateSiege();
		if (!m_bHadCrew)
			GC_LobbyManager.GetManager().CallFlag(FLAG_EMPTY);
		else if (!AreCrewDead())
			GC_LobbyManager.GetManager().CallFlag(FLAG_REACHED);

		ReportLoss();
	}

	//------------------------------------------------------------------------------------------------
	protected void PlaceBarricades()
	{
		GENA_Hideout hideout = m_aHideouts[m_iHideout];
		GetWorld().QueryEntitiesBySphere(hideout.m_vPilotPlace, 12, FindHouse, null, EQueryEntitiesFlags.ALL);
		if (m_House)
			SCR_DamageManagerComponent.GetDamageManager(m_House).EnableDamageHandling(false);
		else
			PrintFormat("GENA | no house found at %1", hideout.m_sName, level: LogLevel.ERROR);

		foreach (GENA_Doorway doorway : hideout.m_aDoorways)
			SpawnProp(BARRICADE, doorway.m_vPlace, doorway.m_fHeading);

		IEntity beacon = SpawnProp(BEACON, hideout.m_vBeaconPlace, 0);
		if (beacon)
			GENA_BeaconComponent.Cast(beacon.FindComponent(GENA_BeaconComponent)).GetOnUsed().Insert(OnBeaconUsed);
	}

	//------------------------------------------------------------------------------------------------
	//! Query callback. Picks the building that has the pilot's place inside its outline.
	protected bool FindHouse(IEntity entity)
	{
		if (entity.GetParent() || !entity.FindComponent(SCR_DestructibleBuildingComponent))
			return true;

		m_House = entity;
		if (IsInHouse(m_aHideouts[m_iHideout].m_vPilotPlace))
			return false;

		m_House = null;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity SpawnProp(ResourceName prefab, vector place, float heading)
	{
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.AnglesToMatrix(Vector(heading, 0, 0), params.Transform);
		params.Transform[3] = place;
		return GetGame().SpawnEntityPrefab(Resource.Load(prefab), GetWorld(), params);
	}

	//------------------------------------------------------------------------------------------------
	//! Done before the briefing, so the circle is on the map from the start.
	protected void ChooseHideout()
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		IEntity circle = GetWorld().FindEntityByName(m_sBeaconCircle);
		if (!manager || !circle)
		{
			Print("GENA | the beacon circle is missing", LogLevel.ERROR);
			return;
		}

		m_iHideout = Math.RandomInt(0, m_aHideouts.Count());
		Replication.BumpMe();
		float side = Math.RandomFloat(0, Math.PI2);
		float offset = Math.RandomFloat(20, CIRCLE_OFFSET);
		vector center = m_aHideouts[m_iHideout].m_vPilotPlace + Vector(Math.Sin(side) * offset, 0, Math.Cos(side) * offset);
		array<vector> points = {};
		for (int i = 0; i < 48; i++)
		{
			float angle = Math.PI2 * i / 48;
			points.Insert(center + Vector(Math.Sin(angle) * CIRCLE_RADIUS, 0, Math.Cos(angle) * CIRCLE_RADIUS));
		}

		bool shown = GC_MapShapeComponent.Cast(circle.FindComponent(GC_MapShapeComponent)).SetPolygon(points);
		PrintFormat("GENA | hideout %1, circle shown %2", m_aHideouts[m_iHideout].m_sName, shown);
	}

	//------------------------------------------------------------------------------------------------
	// Crew member's own machine
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	protected ChimeraCharacter GetLocalCrew()
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());
		if (GetHindOf(SCR_PlayerController.GetLocalPlayerId()) < 0)
			return null;

		return character;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLocalDowned()
	{
		return GetHindOf(SCR_PlayerController.GetLocalPlayerId()) == m_iDowned;
	}

	//------------------------------------------------------------------------------------------------
	//! The helicopter of the local player.
	protected GENA_HindComponent GetFlight()
	{
		RplId id = m_LeadId;
		if (GetHindOf(SCR_PlayerController.GetLocalPlayerId()) == 1)
			id = m_WingmanId;

		RplComponent rpl = RplComponent.Cast(Replication.FindItem(id));
		if (!rpl)
			return null;

		return GENA_HindComponent.Cast(rpl.GetEntity().FindComponent(GENA_HindComponent));
	}

	//------------------------------------------------------------------------------------------------
	protected void OnStageChanged()
	{
		if (System.IsConsoleApp())
			return;

		if (m_eStage >= GENA_EStage.BOARDING)
			StartSeating();

		if (!GetLocalCrew())
		{
			m_Screen = null;
			return;
		}

		switch (m_eStage)
		{
			case GENA_EStage.BOARDING:
				m_Screen = new GENA_CrewScreen();
				m_Screen.FadeTo(1, 0);
				break;

			case GENA_EStage.FLYING:
				if (m_Screen)
					m_Screen.FadeTo(0, 1);
				break;

			case GENA_EStage.CRASHED:
				if (!m_Screen)
					m_Screen = new GENA_CrewScreen();
				if (IsLocalDowned())
					m_Screen.FadeTo(1, IMPACT_FADE);
				else
					m_Screen.ShowText("The other Mi-24 is down in Krasnostav. You are waving off to land at the outpost in Berezino.", 12);
				break;

			case GENA_EStage.HOLDING:
				if (!m_Screen || !IsLocalDowned())
					break;
				m_Screen.FadeTo(0, 2);
				m_Screen.ShowText("You made it into a house in Krasnostav and blocked the doors. The beacon is on. Hold here until the platoon gets to you.", 12);
				GetGame().GetCallqueue().CallLater(CloseScreen, 14000);
				break;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Called by the helicopter on every machine when it hits the ground, which is before the server's word arrives.
	void OnImpact()
	{
		if (m_Screen && IsLocalDowned())
			m_Screen.FadeTo(1, IMPACT_FADE);
	}

	//------------------------------------------------------------------------------------------------
	protected void CloseScreen()
	{
		m_Screen = null;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnHandedOver()
	{
		if (!m_bHandedOver || System.IsConsoleApp() || !GetLocalCrew() || IsLocalDowned())
			return;

		if (!m_Screen)
			m_Screen = new GENA_CrewScreen();

		m_Screen.FadeTo(0, 0);
		m_Screen.ShowText("You have control. The engine is off. Get out to refuel and rearm, then go back and help the platoon.", 16);
		GetGame().GetCallqueue().CallLater(CloseScreen, 18000);
	}

	//------------------------------------------------------------------------------------------------
	//! Also reached by somebody who comes back after a disconnect.
	protected void OnSeatsChanged()
	{
		if (!System.IsConsoleApp() && m_eStage >= GENA_EStage.BOARDING)
			StartSeating();
	}

	//------------------------------------------------------------------------------------------------
	//! Getting in or out can fail while the helicopter is still streaming in, so it is tried until it has worked.
	protected void StartSeating()
	{
		if (m_bSeating || GetHindOf(SCR_PlayerController.GetLocalPlayerId()) < 0)
			return;

		m_bSeating = true;
		m_iSeatTries = 0;
		GetGame().GetCallqueue().CallLater(UpdateSeat, TICK, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void StopSeating()
	{
		m_bSeating = false;
		GetGame().GetCallqueue().Remove(UpdateSeat);
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody gets out in the air.
	protected void OnSeatLeft(IEntity vehicle, BaseCompartmentManagerComponent manager, int managerId, int slotId, bool isMoving)
	{
		StartSeating();
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchSeat(SCR_CompartmentAccessComponent access)
	{
		if (m_Access)
			m_Access.GetOnCompartmentLeft().Remove(OnSeatLeft);

		m_Access = access;
		if (m_Access)
			m_Access.GetOnCompartmentLeft().Insert(OnSeatLeft);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateSeat()
	{
		bool isDowned = IsLocalDowned();
		bool isLanding = isDowned && m_eStage >= GENA_EStage.CRASHED;
		if (GetHindOf(SCR_PlayerController.GetLocalPlayerId()) < 0 || (!isDowned && m_bHandedOver))
		{
			WatchSeat(null);
			StopSeating();
			return;
		}

		ChimeraCharacter character = GetLocalCrew();
		if (!character)
		{
			// Somebody who takes the slot after the flight is placed by the server.
			// After a reconnect the character can arrive a moment later than the seat.
			m_iSeatTries++;
			if (m_eStage >= GENA_EStage.HOLDING && m_iSeatTries > MOST_SEAT_TRIES)
				StopSeating();

			return;
		}

		GENA_HindComponent flight = GetFlight();
		SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(character.GetCompartmentAccessComponent());
		if (isLanding)
			WatchSeat(null);

		if (isLanding)
			LeaveSeat(character, access, flight);
		else if (character.IsInVehicle())
		{
			WatchSeat(access);
			StopSeating();
		}
		else if (flight)
			TakeSeat(access, flight);
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeSeat(SCR_CompartmentAccessComponent access, GENA_HindComponent flight)
	{
		ECompartmentType type = ECompartmentType.PILOT;
		if (IsOperator(SCR_PlayerController.GetLocalPlayerId()))
			type = ECompartmentType.TURRET;

		BaseCompartmentSlot seat = FindSeat(flight.GetOwner(), type);
		if (seat && !access.IsGettingIn())
			access.GetInVehicle(seat.GetOwner(), seat, true, -1, ECloseDoorAfterActions.INVALID, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void LeaveSeat(ChimeraCharacter character, SCR_CompartmentAccessComponent access, GENA_HindComponent flight)
	{
		if (character.IsInVehicle() && !flight)
			return;

		if (!character.IsInVehicle() || character.GetRootParent() != flight.GetOwner())
		{
			StopSeating();
			return;
		}

		vector transform[4];
		Math3D.MatrixIdentity4(transform);
		transform[3] = m_aHideouts[m_iHideout].m_vPilotPlace;
		if (IsOperator(SCR_PlayerController.GetLocalPlayerId()))
			transform[3] = m_aHideouts[m_iHideout].m_vOperatorPlace;

		access.GetOutVehicle_NoDoor(transform, false, true);
	}

	//------------------------------------------------------------------------------------------------
	// Life
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	override protected void EOnInit(IEntity owner)
	{
		if (SCR_Global.IsEditMode())
			return;

		s_Instance = this;
		if (Replication.IsServer())
			GetGame().GetCallqueue().CallLater(ChooseHideout, 500);
	}

	//------------------------------------------------------------------------------------------------
	void GENA_Director(IEntitySource src, IEntity parent)
	{
		SetEventMask(EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	void ~GENA_Director()
	{
		if (s_Instance == this)
			s_Instance = null;

		if (!GetGame())
			return;

		ScriptCallQueue queue = GetGame().GetCallqueue();
		if (queue)
		{
			queue.Remove(ChooseHideout);
			queue.Remove(UpdateFlight);
			queue.Remove(UpdateSeat);
			queue.Remove(ExposeCrew);
			queue.Remove(CloseScreen);
		}

		if (m_Access)
			m_Access.GetOnCompartmentLeft().Remove(OnSeatLeft);

		SCR_BaseGameMode mode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (mode)
		{
			mode.GetOnPlayerSpawned().Remove(OnPlayerSpawned);
			mode.GetOnPlayerKilled().Remove(OnPlayerKilled);
		}

		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (manager)
			manager.m_OnSlotPresentationChanged.Remove(OnSlotChanged);
	}
}
