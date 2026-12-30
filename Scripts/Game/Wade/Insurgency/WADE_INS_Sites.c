//! Insurgency: a situation outside the towns with insurgents of its own around it.
class WADE_INS_SiteSituation : WADE_INS_Situation
{
	protected static const float SOON = 900;
	protected static const float LATE = 1400;

	protected ref array<ref WADE_INS_Squad> m_aSquads = {};
	//! Men of every squad, kept while nobody is near.
	protected ref array<int> m_aMen = {};
	protected ref array<vector> m_aPlaces = {};
	protected bool m_bAwake;

	//------------------------------------------------------------------------------------------------
	//! Puts everything there. False if there is no room.
	bool Place()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Station(int men, vector place)
	{
		m_aMen.Insert(Math.Max(Math.Round(men * m_Director.GetMorale().GetStrength()), 1));
		m_aPlaces.Insert(place);
	}

	//------------------------------------------------------------------------------------------------
	override void CollectSquads(notnull array<WADE_INS_Squad> squads)
	{
		foreach (WADE_INS_Squad squad : m_aSquads)
		{
			squads.Insert(squad);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody is left who could still defend the place. Only sure while players are near.
	protected bool IsSilent(float reach)
	{
		if (!m_bAwake)
			return false;

		int count;
		foreach (WADE_INS_Squad squad : m_aSquads)
		{
			if (squad.CountWaiting() > 0)
				return false;

			count += squad.CountFitNear(m_vPlace, reach);
		}

		return count == 0;
	}

	//------------------------------------------------------------------------------------------------
	protected void Wake()
	{
		m_bAwake = true;
		foreach (int i, int men : m_aMen)
		{
			// Every other squad walks around the place.
			WADE_INS_EOrder order = WADE_INS_EOrder.HOLD;
			if (i % 2 == 1)
				order = WADE_INS_EOrder.WALK;

			m_aSquads.Insert(new WADE_INS_Squad(m_Director, men, m_aPlaces[i], 30, order, m_aPlaces[i]));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void FallAsleep()
	{
		m_bAwake = false;
		foreach (int i, WADE_INS_Squad squad : m_aSquads)
		{
			m_aMen[i] = squad.CountLeft();
			squad.Remove();
		}

		m_aSquads.Clear();
	}

	//------------------------------------------------------------------------------------------------
	override void Finish()
	{
		if (m_bOver)
			return;

		super.Finish();
		foreach (WADE_INS_Squad squad : m_aSquads)
		{
			m_Director.AddStray(squad);
		}

		m_aSquads.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! The situation itself. Called every second.
	protected void UpdateSite(float distance)
	{
	}

	//------------------------------------------------------------------------------------------------
	override void Update()
	{
		if (m_bOver)
			return;

		float distance = m_Director.GetPlayers().GetDistance(m_vPlace);
		if (!m_bAwake && distance < SOON)
			Wake();
		else if (m_bAwake && distance > LATE)
			FallAsleep();

		foreach (WADE_INS_Squad squad : m_aSquads)
		{
			squad.Update();
		}

		UpdateSite(distance);
	}
}

//! Insurgency: a mortar in the hills around the airfield. It shells the airfield, and patrols its men have seen, until somebody deals with it.
class WADE_INS_MortarSituation : WADE_INS_SiteSituation
{
	protected static const float DEFENDED = 60;
	protected static const float SPREAD_BASE = 75;
	protected static const float SPREAD_PATROL = 55;
	protected static const float RANGE = 3900;
	protected static const float DROP = 350; // Height the shells come from, so they can be heard
	protected static const float BURST = 170; // Height at which the airfield's guns hit them

	protected IEntity m_Mortar;
	protected float m_fUntilFire;
	protected vector m_vTarget;
	protected float m_fSpread;
	protected bool m_bAtBase;
	protected int m_iRounds;
	protected float m_fUntilRound;

	//------------------------------------------------------------------------------------------------
	override WADE_INS_ESituation GetKind()
	{
		return WADE_INS_ESituation.MORTAR;
	}

	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Insurgent mortar";
	}

	//------------------------------------------------------------------------------------------------
	override protected int GetColor()
	{
		return WADE_INS_Map.STRONGHOLD;
	}

	//------------------------------------------------------------------------------------------------
	override protected string GetIcon()
	{
		return "strong-point";
	}

	//------------------------------------------------------------------------------------------------
	override bool Place()
	{
		m_Mortar = WADE_INS_Tools.SpawnOnGround(WADE_INS_Prefabs.MORTAR, m_vPlace, WADE_INS_Tools.HeadingTo(m_vPlace, m_Director.GetBase()));
		if (!m_Mortar)
			return false;

		Station(Math.RandomIntInclusive(4, 6), m_vPlace);
		Station(3, WADE_INS_Tools.Offset(m_vPlace, Math.RandomFloat(0, 360), 60));
		m_fUntilFire = Math.RandomFloat(30, 90);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void UpdateSite(float distance)
	{
		if (WADE_INS_Tools.IsWrecked(m_Mortar) || (distance < 150 && IsSilent(DEFENDED)))
		{
			Finish();
			m_Director.OnMortarSilenced(this);
			return;
		}

		if (m_iRounds > 0)
		{
			m_fUntilRound -= 1;
			if (m_fUntilRound <= 0)
				DropRound();

			return;
		}

		// The crew has other worries while somebody attacks it.
		if (distance < 350)
			return;

		m_fUntilFire -= 1;
		if (m_fUntilFire <= 0)
			OpenFire();
	}

	//------------------------------------------------------------------------------------------------
	protected void OpenFire()
	{
		m_fUntilFire = Math.RandomFloat(200, 380) * m_Director.GetMorale().GetPause();
		m_vTarget = m_Director.GetBase();
		m_fSpread = SPREAD_BASE;
		m_bAtBase = true;
		WADE_INS_Player prey = FindPrey();
		if (prey && (WADE_INS_Tools.Chance(0.4) || m_Director.GetPlayers().GetDistance(m_vTarget) > 400))
		{
			m_vTarget = prey.m_vPosition;
			m_fSpread = SPREAD_PATROL;
			m_bAtBase = false;
		}

		m_iRounds = Math.RandomIntInclusive(5, 9);
		m_fUntilRound = 10;
		m_Director.OnMortarFire(this, m_vTarget, m_bAtBase);
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody on the ground, in range, whom insurgents can see and pass on.
	protected WADE_INS_Player FindPrey()
	{
		array<ref WADE_INS_Player> seen = {};
		foreach (WADE_INS_Player player : m_Director.GetPlayers().GetAll())
		{
			float distance = vector.DistanceXZ(player.m_vPosition, m_vPlace);
			if (distance < 500 || distance > RANGE || player.m_fSpeed > 6 || vector.DistanceXZ(player.m_vPosition, m_Director.GetBase()) < 600)
				continue;

			if (m_Director.IsEnemyNear(player.m_vPosition, 350) && !m_Director.IsEnemyNear(player.m_vPosition, 90))
				seen.Insert(player);
		}

		if (seen.IsEmpty())
			return null;

		return seen.GetRandomElement();
	}

	//------------------------------------------------------------------------------------------------
	protected void DropRound()
	{
		m_iRounds--;
		m_fUntilRound = Math.RandomFloat(3, 8);
		vector place = WADE_INS_Tools.Scatter(m_vTarget, m_fSpread);
		if (m_bAtBase && WADE_INS_Tools.Chance(m_Director.GetSettings().m_fIntercept))
		{
			WADE_INS_Tools.SpawnAt(WADE_INS_Prefabs.BLAST_AIR, place + Vector(0, BURST * Math.RandomFloat(0.8, 1.3), 0), 0);
			return;
		}

		vector transform[4];
		Math3D.AnglesToMatrix("0 -90 0", transform);
		transform[3] = place + Vector(0, DROP, 0);
		IEntity shell = WADE_INS_Tools.Spawn(WADE_INS_Prefabs.SHELL, transform);
		if (!shell)
			return;

		ProjectileMoveComponent flight = ProjectileMoveComponent.Cast(shell.FindComponent(ProjectileMoveComponent));
		if (flight)
			flight.Launch("0 -1 0", vector.Zero, 1, shell, null, null, null, null);
	}
}

//! Insurgency: mines the insurgents laid beside a road, and a few men who watch them.
class WADE_INS_MinefieldSituation : WADE_INS_SiteSituation
{
	protected static const float RADIUS = 28;
	protected static const int MINES = 26;
	protected static const int FEW = 4;

	protected ref array<IEntity> m_aMines = {};
	protected bool m_bPaid;

	//------------------------------------------------------------------------------------------------
	override WADE_INS_ESituation GetKind()
	{
		return WADE_INS_ESituation.MINEFIELD;
	}

	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Minefield";
	}

	//------------------------------------------------------------------------------------------------
	override protected int GetColor()
	{
		return WADE_INS_Map.BOMB;
	}

	//------------------------------------------------------------------------------------------------
	override protected string GetIcon()
	{
		return "mine-single";
	}

	//------------------------------------------------------------------------------------------------
	override string GetReport()
	{
		return "Insurgents have laid mines beside a road. Clear at least half of them.";
	}

	//------------------------------------------------------------------------------------------------
	override bool Place()
	{
		for (int i = 0; i < MINES * 2 && m_aMines.Count() < MINES; i++)
		{
			vector spot = WADE_INS_Tools.Scatter(m_vPlace, RADIUS);
			if (IsMineNear(spot, 3))
				continue;

			IEntity mine = WADE_INS_Tools.SpawnOnGround(WADE_INS_Prefabs.MINES.GetRandomElement(), spot, Math.RandomFloat(0, 360));
			if (!mine)
				return false;

			SCR_BaseTriggerComponent fuse = SCR_BaseTriggerComponent.Cast(mine.FindComponent(SCR_BaseTriggerComponent));
			if (fuse && !fuse.IsActivated())
				fuse.ActivateTrigger();

			m_aMines.Insert(mine);
		}

		// Far enough away that they don't walk into their own mines.
		Station(Math.RandomIntInclusive(5, 9), WADE_INS_Tools.Offset(m_vPlace, Math.RandomFloat(0, 360), RADIUS + 70));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsMineNear(vector place, float radius)
	{
		foreach (IEntity mine : m_aMines)
		{
			if (mine && vector.DistanceXZ(mine.GetOrigin(), place) < radius)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Mines somebody disarmed, picked up or blew up.
	protected int CountCleared()
	{
		int count;
		foreach (IEntity mine : m_aMines)
		{
			if (!mine)
			{
				count++;
				continue;
			}

			SCR_BaseTriggerComponent fuse = SCR_BaseTriggerComponent.Cast(mine.FindComponent(SCR_BaseTriggerComponent));
			if (!fuse || !fuse.IsActivated())
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	override protected void UpdateSite(float distance)
	{
		if (distance > 400)
			return;

		int cleared = CountCleared();
		if (cleared >= FEW && !m_bPaid)
		{
			m_bPaid = true;
			m_Director.AddScore(20);
			m_Director.GetIntel().Log(string.Format("The first mines are cleared at grid %1.", WADE_INS_Tools.Grid(m_vPlace)));
		}

		if (cleared * 2 < m_aMines.Count())
			return;

		Finish();
		m_Director.OnMinefieldCleared(this);
		// The rest is no danger to anybody any more.
		foreach (IEntity mine : m_aMines)
		{
			SCR_BaseTriggerComponent fuse;
			if (mine)
				fuse = SCR_BaseTriggerComponent.Cast(mine.FindComponent(SCR_BaseTriggerComponent));

			if (fuse && fuse.IsActivated())
				fuse.DisarmTrigger();
		}

		m_aMines.Clear();
	}
}

//! Insurgency: the charge in a parked car. Somebody who watches the car sets it off when the platoon is close.
class WADE_INS_CarCharge : WADE_INS_Bomb
{
	protected static const float CLOSE = 14;

	protected IEntity m_Car;
	protected bool m_bWatched = true;
	protected bool m_bCut;
	protected float m_fNerve;

	//------------------------------------------------------------------------------------------------
	void SetCar(IEntity car)
	{
		m_Car = car;
		m_fNerve = Math.RandomFloat(8, 30);
	}

	//------------------------------------------------------------------------------------------------
	void SetWatched(bool watched)
	{
		m_bWatched = watched;
	}

	//------------------------------------------------------------------------------------------------
	bool IsCut()
	{
		return m_bCut;
	}

	//------------------------------------------------------------------------------------------------
	override void Watch(float seconds)
	{
		if (m_bOver)
			return;

		if (WADE_INS_Tools.IsWrecked(m_Trash) || WADE_INS_Tools.IsWrecked(m_Car))
		{
			Explode();
			return;
		}

		if (!m_bWatched || m_Director.GetPlayers().GetDistance(m_vPlace) > CLOSE)
			return;

		m_fNerve -= seconds;
		if (m_fNerve <= 0)
			Explode();
	}

	//------------------------------------------------------------------------------------------------
	override protected void Explode()
	{
		WADE_INS_Tools.SpawnAt(WADE_INS_Prefabs.BLAST_BOMB, m_vPlace + "0 0.6 0", 0);
		WADE_INS_Tools.SpawnAt(WADE_INS_Prefabs.BLAST_CACHE, m_vPlace + "0 1 0", 0);
		Finish();
		m_Director.Attack(m_vPlace, Math.RandomIntInclusive(4, 7));
	}

	//------------------------------------------------------------------------------------------------
	override void Disarm()
	{
		if (m_bOver)
			return;

		m_bCut = true;
		Finish();
	}
}

//! Insurgency: a suspicious car in a town.
class WADE_INS_CarBombSituation : WADE_INS_SiteSituation
{
	protected ref WADE_INS_CarCharge m_Charge;
	protected IEntity m_Car;

	//------------------------------------------------------------------------------------------------
	override WADE_INS_ESituation GetKind()
	{
		return WADE_INS_ESituation.CARBOMB;
	}

	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Suspicious car";
	}

	//------------------------------------------------------------------------------------------------
	override string GetReport()
	{
		return "People report a car nobody knows. It may be a bomb. Find it, look for whoever watches it, and cut the wires next to it.";
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Bomb GetCharge()
	{
		return m_Charge;
	}

	//------------------------------------------------------------------------------------------------
	override bool Place()
	{
		m_Car = WADE_INS_Tools.SpawnOnGround(WADE_INS_Prefabs.CARS.GetRandomElement(), m_vPlace, m_fHeading);
		if (!m_Car)
			return false;

		m_Charge = new WADE_INS_CarCharge(m_Director, m_sName + "_Charge", WADE_INS_Tools.Offset(m_vPlace, m_fHeading + 90, 1.6));
		if (!m_Charge.Place(m_fHeading))
		{
			WADE_INS_Tools.Remove(m_Car);
			return false;
		}

		m_Charge.SetCar(m_Car);
		Station(3, WADE_INS_Tools.Offset(m_vPlace, Math.RandomFloat(0, 360), Math.RandomFloat(70, 120)));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void UpdateSite(float distance)
	{
		if (!m_Charge.IsOpen())
		{
			Finish();
			m_Director.OnCarBombOver(this, m_Charge.IsCut());
			return;
		}

		m_Charge.SetWatched(!IsSilent(250));
	}
}

//! Insurgency: a helicopter of the Afghan army that went down. The platoon saves the pilot, or at least the radios.
class WADE_INS_CrashSituation : WADE_INS_SiteSituation
{
	protected static const float NEAR = 60;

	protected IEntity m_Radios;
	protected IEntity m_Pilot;
	protected bool m_bPilot;

	//------------------------------------------------------------------------------------------------
	override WADE_INS_ESituation GetKind()
	{
		return WADE_INS_ESituation.CRASH;
	}

	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Helicopter crash";
	}

	//------------------------------------------------------------------------------------------------
	override string GetReport()
	{
		string text = "A helicopter of the Afghan army has gone down. Insurgents are on their way to it. Take the radios and codes from the wreck before they do.";
		if (m_bPilot)
			text += " The pilot is alive. Bring the pilot to the holding point.";

		return text;
	}

	//------------------------------------------------------------------------------------------------
	override bool Place()
	{
		m_bPilot = WADE_INS_Tools.Chance(0.4);
		if (!WADE_INS_Tools.SpawnOnGround("{63E63C44CE453A96}worlds/Wade/Insurgency/Prefabs/INS_Wreck.et", m_vPlace, m_fHeading))
			return false;

		m_Radios = WADE_INS_Tools.SpawnOnGround("{7AA7AAF80C9A8BD7}worlds/Wade/Insurgency/Prefabs/INS_Radios.et", WADE_INS_Tools.Offset(m_vPlace, m_fHeading + 90, 5), m_fHeading);
		if (!m_Radios)
			return false;

		float heading = Math.RandomFloat(0, 360);
		for (int i = 0; i < 3; i++)
		{
			Station(Math.RandomIntInclusive(4, 6), WADE_INS_Tools.Offset(m_vPlace, heading + i * 120, 90 + i * 40));
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool IsAboutRadios(IEntity radios)
	{
		return radios && radios == m_Radios;
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody took the radios.
	void Take()
	{
		if (m_bOver)
			return;

		WADE_INS_Tools.Remove(m_Radios);
		m_Radios = null;
		Finish();
		m_Director.OnWreckSearched(this);
	}

	//------------------------------------------------------------------------------------------------
	override protected void UpdateSite(float distance)
	{
		if (WADE_INS_Tools.IsWrecked(m_Radios))
		{
			Finish();
			m_Director.GetIntel().Log("The radios of the crashed helicopter are destroyed.");
			return;
		}

		if (m_bPilot && !m_Pilot && distance < 420)
		{
			m_Pilot = WADE_INS_Tools.SpawnAt("{B30D0714D476BD8E}worlds/Wade/Insurgency/Prefabs/INS_DownedPilot.et", WADE_INS_Tools.Offset(m_vPlace, m_fHeading - 90, 5), m_fHeading);
			m_bPilot = false;
			m_Director.GetEscort().Add(m_Pilot);
			m_Director.GetCustody().Add(m_Pilot);
		}
	}
}

//! Insurgency: a gun car and an ammunition truck on their way to a town.
class WADE_INS_ConvoySituation : WADE_INS_Situation
{
	protected static const float THERE = 120;
	protected static const int LONGEST = 2400;

	protected ref WADE_INS_Ride m_Gun = new WADE_INS_Ride();
	protected ref WADE_INS_Ride m_Truck = new WADE_INS_Ride();
	protected ref WADE_INS_Squad m_Squad;
	protected string m_sGoal;
	protected int m_iAge;

	//------------------------------------------------------------------------------------------------
	override WADE_INS_ESituation GetKind()
	{
		return WADE_INS_ESituation.CONVOY;
	}

	//------------------------------------------------------------------------------------------------
	override string GetLabel()
	{
		return "Insurgent convoy";
	}

	//------------------------------------------------------------------------------------------------
	override protected int GetColor()
	{
		return WADE_INS_Map.STRONGHOLD;
	}

	//------------------------------------------------------------------------------------------------
	override float GetWeight()
	{
		return 0;
	}

	//------------------------------------------------------------------------------------------------
	override string GetReport()
	{
		return string.Format("Insurgents are driving ammunition to %1. Stop the truck before it gets there.", m_sGoal);
	}

	//------------------------------------------------------------------------------------------------
	override WADE_INS_Squad GetSquad()
	{
		return m_Squad;
	}

	//------------------------------------------------------------------------------------------------
	bool Send(vector goal, string town)
	{
		m_sGoal = town;
		vector lead = WADE_INS_Tools.Offset(m_vPlace, WADE_INS_Tools.HeadingTo(m_vPlace, goal), 18);
		if (!m_Truck.Start(WADE_INS_Prefabs.AMMO_TRUCK, m_vPlace, m_fHeading, goal, WADE_INS_Squad.GetRifleman(), 1, WADE_INS_Prefabs.FIGHTER_GROUP))
			return false;

		m_Squad = new WADE_INS_Squad(m_Director, 0, m_vPlace, 30, WADE_INS_EOrder.HOLD, m_vPlace);
		Track(m_Truck);
		if (m_Gun.Start(WADE_INS_Prefabs.TECHNICAL, lead, m_fHeading, goal, WADE_INS_Squad.GetRifleman(), 2, WADE_INS_Prefabs.FIGHTER_GROUP))
			Track(m_Gun);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Track(WADE_INS_Ride ride)
	{
		foreach (IEntity man : ride.GetCrew())
		{
			m_Squad.Track(man);
		}
	}

	//------------------------------------------------------------------------------------------------
	override void Finish()
	{
		if (m_bOver)
			return;

		super.Finish();
		m_Truck.Release();
		m_Gun.Release();
		m_Director.AddStray(m_Squad);
		m_Squad = null;
	}

	//------------------------------------------------------------------------------------------------
	override void Update()
	{
		if (m_bOver)
			return;

		m_iAge++;
		m_Truck.Update();
		m_Squad.Update();
		m_vPlace = m_Truck.GetPlace();
		if (m_Truck.IsWrecked() || m_Squad.CountFit() == 0)
		{
			Finish();
			m_Director.OnConvoyStopped(this);
			return;
		}

		float distance = m_Director.GetPlayers().GetDistance(m_vPlace);
		bool stuck = distance > 1200 && (m_Truck.GetStill() > 240 || m_iAge > LONGEST);
		if (m_Truck.HasArrived(THERE) || stuck)
		{
			m_bOver = true;
			Forget();
			m_Squad.Remove();
			m_Squad = null;
			if (distance > 500)
			{
				m_Truck.Remove();
				m_Gun.Remove();
			}

			m_Director.OnConvoyArrived(this);
			return;
		}

		// People along the road pass on where they saw it.
		if (m_iAge % 75 == 0)
		{
			m_fKnown = 0;
			Reveal(350, 500);
		}
	}

	//------------------------------------------------------------------------------------------------
	string GetGoal()
	{
		return m_sGoal;
	}
}
