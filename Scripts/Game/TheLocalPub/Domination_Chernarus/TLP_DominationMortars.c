//! One virtual battery per AO. Called only by the server while the radio is online.
class TLP_DominationMortars
{
	protected static const ResourceName ROUND = "{98EC9C526AFBA282}Prefabs/Weapons/Ammo/Ammo_Shell_82mm_HE_O832DU.et";
	protected static const float MAX_REPORT_AGE = 5;
	protected static const float CORRECTION_RADIUS = 65;
	protected int m_iNextFire = 240;
	protected int m_iRemaining;
	protected int m_iSalvo;
	protected int m_iFired;
	protected float m_fSpread;
	protected float m_fLastFire;
	protected vector m_vReported;
	protected vector m_vFirstReport;

	//------------------------------------------------------------------------------------------------
	//! Current state can veto a report, but never provides the aim point.
	protected bool IsCoalPlayer(IEntity entity)
	{
		SCR_ChimeraCharacter body = SCR_ChimeraCharacter.Cast(entity);
		return body && EntityUtils.IsPlayer(body) && body.GetFactionKey() == "COAL"
			&& body.GetCharacterController().GetLifeState() == ECharacterLifeState.ALIVE;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsGroundContact(BaseTarget contact, vector centre)
	{
		if (contact.GetUnitType() == EAIUnitType.UnitType_Aircraft)
			return false;

		IEntity entity = contact.GetTargetEntity();
		if (!entity)
			return false;

		vector point = entity.GetOrigin();
		BaseWorld world = entity.GetWorld();
		if (vector.DistanceXZ(point, centre) > 800 || point[1] - world.GetSurfaceY(point[0], point[2]) > 4)
			return false;

		SCR_ChimeraCharacter body = SCR_ChimeraCharacter.Cast(entity);
		if (body)
		{
			if (body.IsInVehicle() || !IsCoalPlayer(body))
				return false;
			CharacterControllerComponent controller = body.GetCharacterController();
			return !controller.IsFalling() && !controller.IsSwimming();
		}

		Vehicle vehicle = Vehicle.Cast(entity);
		if (!vehicle || HelicopterControllerComponent.Cast(vehicle.GetVehicleController()))
			return false;
		SCR_BaseCompartmentManagerComponent seats = SCR_BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(SCR_BaseCompartmentManagerComponent));
		if (!seats)
			return false;
		array<IEntity> occupants = {};
		seats.GetOccupants(occupants);
		foreach (IEntity occupant : occupants)
		{
			if (IsCoalPlayer(occupant))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Allowed(TLP_DominationWave wave, vector point)
	{
		return vector.DistanceXZ(point, wave.m_vCentre) <= 800 && vector.DistanceXZ(point, wave.m_vCore) > 1250
			&& vector.DistanceXZ(point, wave.m_vTower) > 100;
	}

	//------------------------------------------------------------------------------------------------
	//! Read individual sightings so an observer outside the objective cannot call in fire.
	protected bool Report(TLP_DominationWave wave, array<ref TLP_DominationGroup> teams, float now)
	{
		array<BaseTarget> contacts = {};
		int candidates;
		vector selected;
		foreach (TLP_DominationGroup team : teams)
		{
			foreach (TLP_DominationMember member : team.m_aMembers)
			{
				SCR_ChimeraCharacter observer = SCR_ChimeraCharacter.Cast(member.m_Unit);
				if (!observer || observer.GetCharacterController().GetLifeState() != ECharacterLifeState.ALIVE)
					continue;
				if (vector.DistanceXZ(observer.GetOrigin(), wave.m_vCentre) > 800)
					continue;
				PerceptionComponent perception = PerceptionComponent.Cast(observer.FindComponent(PerceptionComponent));
				if (!perception)
					continue;
				contacts.Clear();
				perception.GetTargetsList(contacts, ETargetCategory.ENEMY);
				foreach (BaseTarget contact : contacts)
				{
					if (!contact || contact.GetTimeLastSeen() <= m_fLastFire || now - contact.GetTimeLastSeen() > MAX_REPORT_AGE)
						continue;
					vector sighting = contact.GetLastSeenPosition();
					if (sighting == vector.Zero || !Allowed(wave, sighting))
						continue;
					if (m_iSalvo > 0 && vector.DistanceXZ(sighting, m_vFirstReport) > CORRECTION_RADIUS)
						continue;
					if (!IsGroundContact(contact, wave.m_vCentre))
						continue;

					// Each independent sighting gets a vote. No list of connected players.
					candidates++;
					if (Math.RandomInt(0, candidates) == 0)
						selected = sighting;
				}
			}
		}
		if (!candidates)
			return false;
		m_vReported = selected;
		if (!m_iSalvo)
			m_vFirstReport = selected;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Rest(int age)
	{
		m_iSalvo = 0;
		m_iNextFire = age + Math.RandomInt(150, 271);
	}

	//------------------------------------------------------------------------------------------------
	void Update(TLP_DominationWave wave, array<ref TLP_DominationGroup> teams, int age)
	{
		if (age < m_iNextFire)
			return;
		PerceptionManager manager = GetGame().GetPerceptionManager();
		if (!manager)
			return;

		if (!m_iRemaining)
		{
			if (!Report(wave, teams, manager.GetTime()))
			{
				if (m_iSalvo > 0)
					Rest(age);
				else
					m_iNextFire = age + Math.RandomInt(4, 8);
				return;
			}

			m_iSalvo++;
			m_iFired = 0;
			m_iRemaining = Math.RandomInt(2, 6);
			m_fSpread = 90;
			if (m_iSalvo == 2)
				m_fSpread = 60;
			else if (m_iSalvo == 3)
				m_fSpread = 40;
			m_iNextFire = age + Math.RandomInt(14, 29);
			PrintFormat("Domination | Mortar report at %1 salvo=%2 rounds=%3 spread=%4 delay=%5", m_vReported, m_iSalvo, m_iRemaining, m_fSpread, m_iNextFire - age);
			return;
		}

		// Freeze the report for the entire salvo. Sample the disk uniformly by area.
		float angle = Math.RandomFloat(0, Math.PI2);
		float radius = m_fSpread * Math.Sqrt(Math.RandomFloat(0, 1));
		vector impact = m_vReported + Vector(Math.Cos(angle), 0, Math.Sin(angle)) * radius;
		if (Allowed(wave, impact) && FireRound(impact))
			m_iFired++;
		m_iRemaining--;
		if (m_iRemaining > 0)
		{
			m_iNextFire = age + Math.RandomInt(2, 7);
			return;
		}

		m_fLastFire = manager.GetTime();
		if (m_iFired && m_iSalvo < 3 && Math.RandomFloat(0, 1) < 0.65)
			m_iNextFire = age + Math.RandomInt(35, 76);
		else
			Rest(age);
		PrintFormat("Domination | Mortar rounds launched=%1 next check in %2s", m_iFired, m_iNextFire - age);
	}

	//------------------------------------------------------------------------------------------------
	protected bool FireRound(vector impact)
	{
		impact[1] = GetGame().GetWorld().GetSurfaceY(impact[0], impact[2]);
		Resource projectile = Resource.Load(ROUND);
		if (!projectile || !projectile.IsValid())
			return false;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[3] = impact + vector.Up * 100;
		SCR_Math3D.LookAt(params.Transform[3], impact, "0 0 1", params.Transform);
		IEntity shell = GetGame().SpawnEntityPrefab(projectile, GetGame().GetWorld(), params);
		if (!shell)
			return false;
		ProjectileMoveComponent movement = ProjectileMoveComponent.Cast(shell.FindComponent(ProjectileMoveComponent));
		if (movement)
		{
			movement.Launch(-vector.Up, vector.Zero, 0.25, shell, null, null, null, null);
			return true;
		}
		SCR_EntityHelper.DeleteEntityAndChildren(shell);
		return false;
	}
}
