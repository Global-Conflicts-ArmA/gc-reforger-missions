//! One round, rocket or missile in the air.
class GENA_Shot
{
	IEntity m_Entity;
	vector m_vFrom;
	vector m_vTo;
	//! Moment of the flight at which it was fired, and seconds until it is at its end.
	float m_fStart;
	float m_fTime;
	//! Height of the arc a missile climbs on its way.
	float m_fArc;
	//! Share of the way at which it reaches what it was aimed at. Rounds that miss fly on.
	float m_fPass = 1;
	bool m_bPassed;
	bool m_bBursts;
	bool m_bMissile;
}

//! Gunfire, rockets and missiles for show only. Every machine draws its own, nothing here can hurt anybody,
//! and the flight itself never depends on it.
class GENA_Shots
{
	protected static const ResourceName BLAST_SOUND = "{6FC67D2C9BF229AB}Sounds/Weapons/Ammo/RPG7/Explosion/Weapons_Ammo_Rocket_RPG7.acp";

	protected IEntity m_Hind;
	protected GENA_FlightPath m_Path;
	protected ref array<ref GENA_Shot> m_aShots = {};
	//! Moment of the flight after which nothing gets fired.
	protected float m_fUntil;

	//------------------------------------------------------------------------------------------------
	void GENA_Shots(IEntity hind, GENA_FlightPath path)
	{
		m_Hind = hind;
		m_Path = path;
	}

	//------------------------------------------------------------------------------------------------
	void ~GENA_Shots()
	{
		foreach (GENA_Shot shot : m_aShots)
			Remove(shot);
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] clock Seconds into the flight.
	void Update(float clock)
	{
		Fire(clock);
		for (int i = m_aShots.Count() - 1; i >= 0; i--)
		{
			GENA_Shot shot = m_aShots[i];
			if (Move(shot, clock))
				continue;

			Remove(shot);
			m_aShots.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Nothing is in the air and nothing more gets fired.
	bool IsOver(float clock)
	{
		return clock > m_fUntil && m_aShots.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	protected void Fire(float clock);

	//------------------------------------------------------------------------------------------------
	//! The shot is at the place it was aimed at.
	//! \return False if it ends there.
	protected bool OnPass(GENA_Shot shot, vector place)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void Launch(GENA_Shot shot, Resource model)
	{
		shot.m_Entity = Spawn(model, shot);
		m_aShots.Insert(shot);
	}

	//------------------------------------------------------------------------------------------------
	//! \return False once the shot has reached its end.
	protected bool Move(GENA_Shot shot, float clock)
	{
		float part = (clock - shot.m_fStart) / shot.m_fTime;
		if (!shot.m_bPassed && part >= shot.m_fPass)
		{
			shot.m_bPassed = true;
			if (!OnPass(shot, GetPlace(shot, shot.m_fPass)))
				return false;
		}

		if (part >= 1)
			return false;

		if (!shot.m_Entity)
			return true;

		vector transform[4];
		GetTransform(shot, part, transform);
		shot.m_Entity.SetWorldTransform(transform);
		shot.m_Entity.Update();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected vector GetPlace(GENA_Shot shot, float part)
	{
		if (!shot.m_bMissile)
			return vector.Lerp(shot.m_vFrom, shot.m_vTo, part);

		// It speeds up on the way, so the first half of the time covers less than half of the distance.
		float way = part * part * 0.4 + part * 0.6;
		return vector.Lerp(shot.m_vFrom, shot.m_vTo, way) + Vector(0, shot.m_fArc * way * (1 - way), 0);
	}

	//------------------------------------------------------------------------------------------------
	protected void GetTransform(GENA_Shot shot, float part, out vector transform[4])
	{
		vector place = GetPlace(shot, part);
		Math3D.DirectionAndUpMatrix(GetPlace(shot, part + 0.01) - place, vector.Up, transform);
		transform[3] = place;
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity Spawn(Resource model, GENA_Shot shot)
	{
		if (!model || !model.IsValid())
			return null;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		GetTransform(shot, 0, params.Transform);
		IEntity entity = GetGame().SpawnEntity(GenericEntity, m_Hind.GetWorld(), params);
		if (!entity)
			return null;

		entity.SetObject(model.GetResource().ToVObject(), "");
		entity.SetFlags(EntityFlags.VISIBLE | EntityFlags.ACTIVE, false);
		return entity;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddTrail(IEntity shot, ResourceName trail)
	{
		if (!shot)
			return;

		ParticleEffectEntitySpawnParams params = new ParticleEffectEntitySpawnParams();
		params.Parent = shot;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = "0 0 -0.4";
		ParticleEffectEntity.SpawnParticleEffect(trail, params);
	}

	//------------------------------------------------------------------------------------------------
	static void ShowEffect(ResourceName effect, vector place)
	{
		ParticleEffectEntitySpawnParams params = new ParticleEffectEntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = place;
		ParticleEffectEntity.SpawnParticleEffect(effect, params);
	}

	//------------------------------------------------------------------------------------------------
	static void Play(ResourceName sound, string eventName, vector place)
	{
		vector transform[4];
		Math3D.MatrixIdentity4(transform);
		transform[3] = place;
		AudioSystem.PlayEvent(sound, eventName, transform);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsLocalAboard(IEntity hind)
	{
		IEntity character = SCR_PlayerController.GetLocalControlledEntity();
		return character && hind && character.GetRootParent() == hind;
	}

	//------------------------------------------------------------------------------------------------
	//! Shakes the view of a player who sits in this helicopter.
	static void Shake(IEntity hind, float strength, float seconds)
	{
		if (IsLocalAboard(hind))
			SCR_CameraShakeManagerComponent.AddCameraShake(strength, strength, 0.03, seconds * 0.3, seconds);
	}

	//------------------------------------------------------------------------------------------------
	protected void Remove(GENA_Shot shot)
	{
		if (shot.m_Entity)
			SCR_EntityHelper.DeleteEntityAndChildren(shot.m_Entity);
	}
}
