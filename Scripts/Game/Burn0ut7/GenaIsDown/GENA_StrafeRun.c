//! What one helicopter fires at the town on its way in: ripples of rockets and bursts from the nose gun.
class GENA_StrafeRun : GENA_Shots
{
	protected static const ResourceName ROCKET = "{B24900689B7B5E2D}Assets/Weapons/Ammo/Rockets/S8/S8_Rocket.xob";
	protected static const ResourceName ROCKET_TRAIL = "{DAEA514B4F15B5C4}Particles/Weapon/Trail_M229.ptc";
	protected static const ResourceName ROCKET_BLAST = "{CC619A96F5A4F94D}Particles/Weapon/Explosion_HydraM229.ptc";
	protected static const ResourceName ROCKET_DIRT = "{8105B9A5EA395C54}Particles/Weapon/Explosion_M15_AT_Mine.ptc";
	protected static const ResourceName ROCKET_SOUND = "{95AA0243F9DEAB1D}Sounds/Weapons/AircraftWeapons/RocketPods/FFAR/WCS_Weapons_AircraftWeapons_FFAR_Shot.acp";
	protected static const ResourceName TRACER = "{D807332FCA58B894}Assets/Weapons/Ammo/Tracers/Tracer_red.xob";
	protected static const ResourceName ROUND_HIT = "{BE8CB9E52630B352}Particles/Weapon/Explosion_UPK23.ptc";
	protected static const ResourceName ROUND_SOUND = "{6C3FE0111A840CD8}Sounds/Weapons/HeavyWeapons/YakB/Weapons_HeavyWeapons_YakB_Shot.acp";

	//! Seconds before the peak at which the run starts and ends.
	protected static const float LEAD_IN = 13;
	protected static const float LEAD_OUT = 1.5;
	protected static const float ROCKET_SPEED = 380;
	protected static const float ROCKET_GAP = 0.12;
	protected static const float ROCKET_PAUSE = 0.9;
	protected static const int ROCKETS = 8;
	protected static const float ROUND_SPEED = 800;
	protected static const float ROUND_GAP = 0.05;
	protected static const float ROUND_PAUSE = 0.9;
	protected static const int ROUNDS = 18;
	//! Meters around the middle of the town that get hit.
	protected static const float SPREAD = 120;
	protected static const vector GUN_PLACE = "0 0.9 6.5";
	protected static const vector POD_PLACE = "2.6 1.3 1.5";

	protected vector m_vTown;
	protected float m_fNextRocket;
	protected float m_fNextRound;
	protected int m_iRockets;
	protected int m_iRounds;
	//! Place the nose gun walks its burst away from.
	protected vector m_vBurst;
	protected ref Resource m_Rocket;
	protected ref Resource m_Tracer;

	//------------------------------------------------------------------------------------------------
	//! \param[in] town Middle of the area that gets hit.
	//! \param[in] peak Moment of the flight at which the run is broken off.
	void GENA_StrafeRun(IEntity hind, GENA_FlightPath path, vector town, float peak)
	{
		m_vTown = town;
		m_fUntil = peak - LEAD_OUT;
		m_fNextRocket = peak - LEAD_IN;
		m_fNextRound = m_fNextRocket + 0.8;
		m_Rocket = Resource.Load(ROCKET);
		m_Tracer = Resource.Load(TRACER);
	}

	//------------------------------------------------------------------------------------------------
	override protected void Fire(float clock)
	{
		if (clock > m_fUntil)
			return;

		if (clock >= m_fNextRocket)
			FireRocket(clock);

		if (clock >= m_fNextRound)
			FireRound(clock);
	}

	//------------------------------------------------------------------------------------------------
	protected void FireRocket(float clock)
	{
		vector pod = POD_PLACE;
		if (m_iRockets % 2 == 1)
			pod[0] = -pod[0];

		m_iRockets++;
		m_fNextRocket = clock + ROCKET_GAP;
		if (m_iRockets % ROCKETS == 0)
			m_fNextRocket = clock + ROCKET_PAUSE;

		vector from = m_Hind.CoordToParent(pod);
		GENA_Shot shot = Aim(from, PickTarget(m_vTown, SPREAD), clock, ROCKET_SPEED);
		shot.m_bBursts = true;
		Launch(shot, m_Rocket);
		AddTrail(shot.m_Entity, ROCKET_TRAIL);
		Play(ROCKET_SOUND, "SOUND_SHOT", from);
		Shake(m_Hind, 0.15, 0.15);
	}

	//------------------------------------------------------------------------------------------------
	protected void FireRound(float clock)
	{
		if (m_iRounds % ROUNDS == 0)
			m_vBurst = PickTarget(m_vTown, SPREAD);

		m_iRounds++;
		m_fNextRound = clock + ROUND_GAP;
		if (m_iRounds % ROUNDS == 0)
			m_fNextRound = clock + ROUND_PAUSE;

		vector from = m_Hind.CoordToParent(GUN_PLACE);
		Launch(Aim(from, PickTarget(m_vBurst, 12), clock, ROUND_SPEED), m_Tracer);
		if (m_iRounds % 2 == 0)
			Play(ROUND_SOUND, "SOUND_SHOT", from);
	}

	//------------------------------------------------------------------------------------------------
	protected vector PickTarget(vector center, float spread)
	{
		float angle = Math.RandomFloat(0, Math.PI2);
		float distance = Math.RandomFloat(0, spread);
		vector place = center + Vector(Math.Sin(angle) * distance, 0, Math.Cos(angle) * distance);
		place[1] = m_Hind.GetWorld().GetSurfaceY(place[0], place[2]);
		return place;
	}

	//------------------------------------------------------------------------------------------------
	//! Ends the shot at the first roof, tree or slope on its way.
	protected GENA_Shot Aim(vector from, vector target, float clock, float speed)
	{
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = target + (target - from).Normalized() * 5;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		trace.Exclude = m_Hind;
		float part = m_Hind.GetWorld().TraceMove(trace, null);

		GENA_Shot shot = new GENA_Shot();
		shot.m_vFrom = from;
		shot.m_vTo = vector.Lerp(trace.Start, trace.End, part);
		shot.m_fStart = clock;
		shot.m_fTime = Math.Max(vector.Distance(from, shot.m_vTo) / speed, 0.05);
		return shot;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPass(GENA_Shot shot, vector place)
	{
		if (!shot.m_bBursts)
		{
			ShowEffect(ROUND_HIT, place);
			return false;
		}

		ShowEffect(ROCKET_BLAST, place);
		ShowEffect(ROCKET_DIRT, place);
		Play(BLAST_SOUND, "SOUND_EXPLOSION", place);
		return false;
	}
}
