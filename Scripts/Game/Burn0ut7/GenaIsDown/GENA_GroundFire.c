//! What one helicopter gets shot at with: 23 mm tracers and shoulder-fired missiles. It starts late in the
//! strafing run. The helicopter that goes down gets nearly all of it, the other one a few bursts and one missile.
class GENA_GroundFire : GENA_Shots
{
	protected static const ResourceName TRACER = "{59A6D3C1A73FFF3E}Assets/Weapons/Ammo/Tracers/Tracer_Green_D213mm_L5047mm.xob";
	protected static const ResourceName MISSILE = "{91892E472C9B9567}Assets/Weapons/Ammo/Missiles/9K39/9K39_IGLA_Missile.xob";
	protected static const ResourceName MISSILE_TRAIL = "{62B3776AD715328B}Particles/Weapon/Trail_IGLA.ptc";
	protected static const ResourceName SMOKE_TRAIL = "{DEC251C9AC594341}Particles/Logistics/Explosion/Trails/Smoke_Trail_Medium.ptc";
	protected static const ResourceName FLAK_PUFF = "{5592BC9B67C60D16}Particles/Weapon/Explosion_RGD5.ptc";
	protected static const ResourceName FLAK = "{BE8CB9E52630B352}Particles/Weapon/Explosion_UPK23.ptc";
	protected static const ResourceName BLAST = "{B6275B6B9E29E9ED}Particles/Weapon/Explosion_RPG7V1.ptc";
	protected static const ResourceName SHOT_SOUND = "{D6A9CB19B0952D78}Sounds/Weapons/AircraftWeapons/MachineGuns/UPK23/WCS_Armaments_UPK23_Shot.acp";
	protected static const ResourceName CRACK_SOUND = "{872291A99EEB61B0}Sounds/Weapons/_SharedData/BulletSonicCracks/HMG/Weapons_BulletSonicCracks_HMG.acp";
	protected static const ResourceName FLAK_SOUND = "{AF11D7C31299666A}Sounds/Weapons/Ammo/UPK23/WCS_Weapons_Ammo_UPK23_23x115_HEIT_Impact_NoShrapnel.acp";
	protected static const ResourceName LAUNCH_SOUND = "{B39A0AD8C1EF2BA8}Sounds/Weapons/_SharedData/ProjectileTravelling/WCS_Weapons_ProjectileTravelling_AA_Missile_Generic.acp";
	protected static const ResourceName WARNING_SOUND = "{90C3FBAEE0842917}Sounds/Vehicles/_SharedData/Warnings/MissileWarningSystem/WCS_Armaments_MissileWarningSystem_Incoming.acp";

	//! Seconds before and after the peak.
	protected static const float LEAD_IN = 6;
	protected static const float LEAD_OUT = 6;
	protected static const float ROUND_SPEED = 700;
	protected static const float ROUND_GAP = 0.05;
	//! Rounds fly on past the helicopter by this share of the distance.
	protected static const float OVERSHOOT = 1.6;
	protected static const float NEAREST_MISS = 7;
	protected static const float WIDEST_MISS = 26;
	//! Part of the fire goes by in front of the cockpit, where the crew sees it.
	protected static const float LEAD = 45;
	protected static const float MISSILE_TIME = 2.5;

	protected ref array<vector> m_aGuns = {};
	protected ref array<float> m_aNextRound = {};
	protected ref array<int> m_aRoundsLeft = {};
	protected ref array<float> m_aArrivals = {};
	protected ref Resource m_Tracer;
	protected ref Resource m_Missile;
	protected bool m_bIsHit;
	protected int m_iMissiles;
	protected float m_fNextWarning;

	//------------------------------------------------------------------------------------------------
	//! \param[in] guns Muzzle positions. The first one also launches the missile that hits.
	//! \param[in] peak Moment of the flight the fire builds up to.
	//! \param[in] isHit A missile hits at the peak. Otherwise they all miss.
	void GENA_GroundFire(IEntity hind, GENA_FlightPath path, array<vector> guns, float peak, bool isHit)
	{
		m_fUntil = peak + LEAD_OUT;
		m_bIsHit = isHit;
		m_aGuns.Copy(guns);
		foreach (int i, vector gun : guns)
		{
			m_aNextRound.Insert(peak - LEAD_IN + i * 0.3);
			m_aRoundsLeft.Insert(PickBurst());
		}

		if (isHit)
			m_aArrivals = {peak - 3.2, peak - 2, peak - 1, peak};
		else
			m_aArrivals = {peak + 1.5};

		m_Tracer = Resource.Load(TRACER);
		m_Missile = Resource.Load(MISSILE);
	}

	//------------------------------------------------------------------------------------------------
	protected int PickBurst()
	{
		if (m_bIsHit)
			return Math.RandomInt(20, 40);

		return Math.RandomInt(6, 13);
	}

	//------------------------------------------------------------------------------------------------
	protected float PickPause()
	{
		if (m_bIsHit)
			return Math.RandomFloat(0.15, 0.5);

		return Math.RandomFloat(2, 4);
	}

	//------------------------------------------------------------------------------------------------
	override protected void Fire(float clock)
	{
		if (m_aGuns.IsEmpty())
			return;

		foreach (int i, vector gun : m_aGuns)
			FireGun(i, clock);

		LaunchMissiles(clock);
		WarnCrew(clock);
	}

	//------------------------------------------------------------------------------------------------
	protected void FireGun(int index, float clock)
	{
		if (clock < m_aNextRound[index] || clock > m_fUntil)
			return;

		if (m_aRoundsLeft[index] <= 0)
		{
			m_aRoundsLeft[index] = PickBurst();
			m_aNextRound[index] = clock + PickPause();
			return;
		}

		m_aRoundsLeft[index] = m_aRoundsLeft[index] - 1;
		m_aNextRound[index] = clock + ROUND_GAP;

		vector gun = m_aGuns[index];
		float time = vector.Distance(gun, m_Path.GetPlace(clock)) / ROUND_SPEED;
		vector target = m_Path.GetPlace(clock + time) + Vector(0, 2, 0);
		vector way = (target - gun).Normalized();
		vector side = (way * vector.Up).Normalized();
		vector up = side * way;
		// All around the aircraft, but never through it.
		float angle = Math.RandomFloat(0, Math.PI2);
		float miss = Math.RandomFloat(NEAREST_MISS, WIDEST_MISS);
		target += side * (Math.Cos(angle) * miss) + up * (Math.Sin(angle) * miss);
		vector ahead = m_Path.GetPlace(clock + time + 0.5) - m_Path.GetPlace(clock + time);
		target += ahead.Normalized() * Math.RandomFloat(0, LEAD);

		GENA_Shot shot = new GENA_Shot();
		shot.m_vFrom = gun;
		shot.m_vTo = gun + (target - gun) * OVERSHOOT;
		shot.m_fStart = clock;
		shot.m_fTime = time * OVERSHOOT;
		shot.m_fPass = 1 / OVERSHOOT;
		shot.m_bBursts = Math.RandomInt(0, 5) == 0;
		Launch(shot, m_Tracer);
		if (m_aRoundsLeft[index] % 3 == 0)
			Play(SHOT_SOUND, "SOUND_SHOT", gun);
	}

	//------------------------------------------------------------------------------------------------
	protected void LaunchMissiles(float clock)
	{
		if (m_iMissiles >= m_aArrivals.Count())
			return;

		float arrival = m_aArrivals[m_iMissiles];
		if (clock < arrival - MISSILE_TIME)
			return;

		bool isHit = m_bIsHit && m_iMissiles == m_aArrivals.Count() - 1;
		vector goal = m_Path.GetPlace(arrival) + Vector(0, 2, 0);
		GENA_Shot shot = new GENA_Shot();
		shot.m_vFrom = m_aGuns[0];
		if (!isHit)
		{
			vector ahead = (m_Path.GetPlace(arrival + 0.5) - m_Path.GetPlace(arrival)).Normalized();
			vector side = ahead * vector.Up;
			float aside = 12;
			if (m_iMissiles == 1)
				aside = -12;

			goal += ahead * 40 + side * aside + Vector(0, 4, 0);
			shot.m_vFrom = m_aGuns[Math.Min(m_iMissiles + 1, m_aGuns.Count() - 1)];
		}

		shot.m_vTo = goal;
		shot.m_fStart = arrival - MISSILE_TIME;
		shot.m_fTime = MISSILE_TIME;
		shot.m_fArc = 40;
		shot.m_bMissile = true;
		// The hit has its own, bigger blast on the aircraft.
		shot.m_bBursts = !isHit;
		Launch(shot, m_Missile);
		AddTrail(shot.m_Entity, MISSILE_TRAIL);
		AddTrail(shot.m_Entity, SMOKE_TRAIL);
		Play(LAUNCH_SOUND, "SOUND_IGNITION", shot.m_vFrom);
		m_iMissiles++;
	}

	//------------------------------------------------------------------------------------------------
	protected void WarnCrew(float clock)
	{
		if (clock < m_fNextWarning || !IsLocalAboard(m_Hind))
			return;

		foreach (GENA_Shot shot : m_aShots)
		{
			if (!shot.m_bMissile)
				continue;

			m_fNextWarning = clock + 1;
			Play(WARNING_SOUND, "MWS_INCOMING_MISSILE", m_Hind.GetOrigin());
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPass(GENA_Shot shot, vector place)
	{
		if (!shot.m_bBursts)
		{
			if (!shot.m_bMissile)
				Play(CRACK_SOUND, "SOUND_SONIC_CRACK", place);

			return true;
		}

		if (shot.m_bMissile)
		{
			ShowEffect(BLAST, place);
			Play(BLAST_SOUND, "SOUND_EXPLOSION", place);
			Shake(m_Hind, 0.9, 0.3);
			return false;
		}

		ShowEffect(FLAK, place);
		ShowEffect(FLAK_PUFF, place);
		Play(FLAK_SOUND, "SOUND_EXPLOSION", place);
		Shake(m_Hind, 0.25, 0.3);
		return false;
	}
}
