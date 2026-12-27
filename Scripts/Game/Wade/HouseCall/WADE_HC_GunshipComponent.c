[ComponentEditorProps(category: "GameScripted/Wade", description: "House Call: fires the attack helicopter's miniguns and rockets along its flight tracks.")]
class WADE_HC_GunshipComponentClass : ScriptComponentClass
{
}

//! Sits next to WADE_HC_FlightComponent on the attack helicopter and works through the fire windows of its
//! flight track, on the server only. The crew holds fire while the platoon is close to the impacts.
class WADE_HC_GunshipComponent : ScriptComponent
{
	[Attribute("45", UIWidgets.EditBox, "The miniguns stay silent while someone of the platoon is this close to the impacts, in meters.", params: "10 300")]
	protected float m_fGunSafety;

	[Attribute("110", UIWidgets.EditBox, "The rockets stay in their pods while someone of the platoon is this close to the impacts, in meters.", params: "10 500")]
	protected float m_fRocketSafety;

	[Attribute("0.55", UIWidgets.EditBox, "Seconds between two rockets.", params: "0.05 5")]
	protected float m_fRocketGap;

	protected WADE_HC_FlightComponent m_Flight;
	protected WADE_HC_FireWindow m_Window;
	protected GenericComponent m_Loadout;
	protected ref array<TurretControllerComponent> m_aGunMounts = {};
	protected bool m_bGuns;
	protected float m_fNextRocket;
	protected ref WADE_HC_FireWindow m_Struck;
	protected ref array<IEntity> m_aUnderFire = {};
	protected float m_fNextLook;

	//! The weapon stations belong to a vehicle mod that other missions do not load, so they are only called by name.
	protected static const string LOADOUT_CLASS = "WCS_Armament_LoadoutComponent";
	protected static const int ROCKET_SLOT = 1;
	//! Vehicle slots with the minigun mounts. An AI pilot cannot pull the trigger of a weapon that is built into the
	//! aircraft, but a gun mount fires on command, even without a gunner. A gun fires no more than one round per
	//! frame, far slower than the real one, so several mounts sit in the same place to make up for it.
	protected static const ref array<string> GUN_MOUNT_SLOTS = {"HC_Miniguns", "HC_Miniguns_2", "HC_Miniguns_3"};
	//! Rocket pods of the same vehicle mod.
	protected static const string POD_CLASS = "WCS_Armament_WeaponComponent";
	//! Seconds before a fire window at which the pilot selects the weapon.
	protected static const float SELECT_SECONDS = 1.5;
	//! A run begins with at least this many rounds, or the crew puts in a new belt first.
	protected static const int LOW_ROUNDS = 250;
	//! Milliseconds from the last rocket of a run until all of them have landed.
	protected static const int IMPACT_MS = 1700;
	//! A vehicle this close to the line of impacts does not survive the rockets, in meters.
	protected static const float WRECK_DISTANCE = 9;
	//! An insurgent in the open this close to the bullets or rockets is likely to be hit, in meters.
	protected static const float GUN_SPREAD = 8;
	protected static const float ROCKET_SPREAD = 13;
	protected static const float HIT_CHANCE = 0.7;
	//! Seconds the bullets are on their way, and seconds between two looks at who stands in the burst.
	protected static const float BULLET_SECONDS = 0.6;
	protected static const float LOOK_SECONDS = 0.2;
	//! Whoever has something overhead within this height is indoors, in meters.
	protected static const float ROOF_HEIGHT = 12;

	//------------------------------------------------------------------------------------------------
	void SelectRockets()
	{
		if (m_Loadout)
			GetGame().GetScriptModule().Call(m_Loadout, "SelectWeaponSlotFromController_S", false, null, m_Flight.GetPilot(), ROCKET_SLOT);
	}

	//------------------------------------------------------------------------------------------------
	protected array<TurretControllerComponent> GetGunMounts()
	{
		if (!m_aGunMounts.IsEmpty())
			return m_aGunMounts;

		SlotManagerComponent slots = SlotManagerComponent.Cast(GetOwner().FindComponent(SlotManagerComponent));
		if (!slots)
			return m_aGunMounts;

		foreach (string name : GUN_MOUNT_SLOTS)
		{
			EntitySlotInfo slot = slots.GetSlotByName(name);
			if (!slot || !slot.GetAttachedEntity())
				continue;

			TurretControllerComponent mount = TurretControllerComponent.Cast(slot.GetAttachedEntity().FindComponent(TurretControllerComponent));
			if (mount)
				m_aGunMounts.Insert(mount);
		}

		return m_aGunMounts;
	}

	//------------------------------------------------------------------------------------------------
	//! The first mount stands for all of them; they always fire together.
	TurretControllerComponent GetGunMount()
	{
		if (GetGunMounts().IsEmpty())
			return null;

		return GetGunMounts()[0];
	}

	//------------------------------------------------------------------------------------------------
	void SetGuns(bool fire)
	{
		foreach (TurretControllerComponent mount : GetGunMounts())
		{
			mount.SetFireWeaponWanted(fire);
		}
	}

	//------------------------------------------------------------------------------------------------
	void LaunchRocket()
	{
		if (m_Loadout)
			GetGame().GetScriptModule().Call(m_Loadout, "FireWeaponFromController_S", false, null, m_Flight.GetPilot());
	}

	//------------------------------------------------------------------------------------------------
	protected BaseMagazineComponent GetMagazine(TurretControllerComponent mount)
	{
		if (!mount || !mount.GetWeaponManager() || !mount.GetWeaponManager().GetCurrentWeapon())
			return null;

		return mount.GetWeaponManager().GetCurrentWeapon().GetCurrentMagazine();
	}

	//------------------------------------------------------------------------------------------------
	//! Rounds left for the miniguns.
	int GetRounds()
	{
		BaseMagazineComponent magazine = GetMagazine(GetGunMount());
		if (!magazine)
			return 0;

		return magazine.GetAmmoCount();
	}

	//------------------------------------------------------------------------------------------------
	protected void FillGuns()
	{
		foreach (TurretControllerComponent mount : GetGunMounts())
		{
			BaseMagazineComponent magazine = GetMagazine(mount);
			if (magazine)
				magazine.SetAmmoCount(magazine.GetMaxAmmoCount());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Fills the ammunition boxes and the rocket pods, as a ground crew would between two sorties.
	void Rearm()
	{
		FillGuns();
		typename pod = POD_CLASS.ToType();
		if (pod)
			FillPods(GetOwner(), pod);
	}

	//------------------------------------------------------------------------------------------------
	protected void FillPods(IEntity entity, typename type)
	{
		Managed pod = entity.FindComponent(type);
		if (pod)
		{
			ScriptModule scripts = GetGame().GetScriptModule();
			int loaded;
			int most;
			ResourceName rocket;
			scripts.Call(pod, "GetCurrentProjectileAmount", false, loaded);
			scripts.Call(pod, "GetMaxProjectileAmount", false, most);
			scripts.Call(pod, "GetDefaultProjectile", false, rocket);
			if (loaded < most && !rocket.IsEmpty())
				scripts.Call(pod, "ResupplyProjectiles", false, null, rocket, most - loaded, false);
		}

		IEntity child = entity.GetChildren();
		while (child)
		{
			FillPods(child, type);
			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsClear(WADE_HC_FireWindow window)
	{
		WADE_HC_AirliftComponent airlift = WADE_HC_AirliftComponent.GetInstance();
		if (!airlift)
			return true;

		float radius = m_fGunSafety;
		if (window.m_bRockets)
			radius = m_fRocketSafety;

		return airlift.IsClearToFire(GetOwner().GetOrigin(), window.GetAim(m_Flight.GetClock()), radius);
	}

	//------------------------------------------------------------------------------------------------
	//! Rockets often leave a truck standing with a few holes in it. Whatever stood in the line of impacts burns.
	protected void WreckVehicles()
	{
		if (!m_Struck)
			return;

		vector middle = (m_Struck.m_vFirst + m_Struck.m_vLast) * 0.5;
		float reach = vector.Distance(m_Struck.m_vFirst, m_Struck.m_vLast) * 0.5 + ROCKET_SPREAD;
		GetGame().GetWorld().QueryEntitiesBySphere(middle, reach, WreckVehicle, null, EQueryEntitiesFlags.DYNAMIC);
		m_Struck = null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool WreckVehicle(IEntity entity)
	{
		Vehicle vehicle = Vehicle.Cast(entity);
		ChimeraCharacter soldier = ChimeraCharacter.Cast(entity);
		if (!soldier && (!vehicle || vehicle.FindComponent(WADE_HC_FlightComponent)))
			return true;

		vector line = m_Struck.m_vLast - m_Struck.m_vFirst;
		float length = line.Length();
		line.Normalize();
		vector offset = entity.GetOrigin() - m_Struck.m_vFirst;
		float along = Math.Clamp(vector.Dot(offset, line), 0, length);
		float distance = (offset - line * along).Length();
		if (soldier)
		{
			if (distance < ROCKET_SPREAD)
				HitSoldier(soldier);

			return true;
		}

		if (distance > WRECK_DISTANCE)
			return true;

		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(vehicle);
		if (damage && damage.GetState() != EDamageState.DESTROYED)
			damage.Kill(Instigator.CreateInstigator(m_Flight.GetPilot()));

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The miniguns are too loose at this range to leave anyone lying there, so everyone in the open who is caught
	//! in the burst gets a fixed chance of being hit.
	protected void StrikeSoldiers(WADE_HC_FireWindow window)
	{
		vector aim = window.GetAim(m_Flight.GetClock() - BULLET_SECONDS);
		GetGame().GetWorld().QueryEntitiesBySphere(aim, GUN_SPREAD, StrikeSoldier, null, EQueryEntitiesFlags.DYNAMIC);
	}

	//------------------------------------------------------------------------------------------------
	protected bool StrikeSoldier(IEntity entity)
	{
		ChimeraCharacter soldier = ChimeraCharacter.Cast(entity);
		if (soldier)
			HitSoldier(soldier);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void HitSoldier(ChimeraCharacter soldier)
	{
		if (m_aUnderFire.Contains(soldier) || soldier.GetCharacterController().IsDead() || !IsEnemy(soldier))
			return;

		m_aUnderFire.Insert(soldier);
		if (Math.RandomFloat01() > HIT_CHANCE || IsIndoors(soldier))
			return;

		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.GetDamageManager(soldier);
		if (damage)
			damage.Kill(Instigator.CreateInstigator(m_Flight.GetPilot()));
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsEnemy(ChimeraCharacter soldier)
	{
		SCR_ChimeraCharacter pilot = SCR_ChimeraCharacter.Cast(m_Flight.GetPilot());
		SCR_ChimeraCharacter other = SCR_ChimeraCharacter.Cast(soldier);
		return pilot && other && pilot.GetFaction() && other.GetFaction() && pilot.GetFaction().IsFactionEnemy(other.GetFaction());
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsIndoors(ChimeraCharacter soldier)
	{
		TraceParam trace = new TraceParam();
		trace.Start = soldier.GetOrigin() + vector.Up * 2.2;
		trace.End = trace.Start + vector.Up * ROOF_HEIGHT;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.Exclude = soldier;
		return GetGame().GetWorld().TraceMove(trace, null) < 1;
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnSimulate(IEntity owner, float timeSlice)
	{
		if (timeSlice <= 0 || !m_Flight)
			return;

		WADE_HC_FireWindow window;
		if (m_Flight.CanFly())
			window = m_Flight.GetFireWindow(SELECT_SECONDS);

		if (window != m_Window)
		{
			m_Window = window;
			m_fNextRocket = 0;
			m_aUnderFire.Clear();
			if (window && window.m_bRockets)
				SelectRockets();
			else if (window && GetRounds() < LOW_ROUNDS)
				FillGuns();
		}

		bool fire = window && m_Flight.GetClock() >= window.m_fFrom && IsClear(window);
		if (window && window.m_bRockets)
		{
			m_fNextRocket -= timeSlice;
			if (fire && m_fNextRocket <= 0)
			{
				m_fNextRocket = m_fRocketGap;
				LaunchRocket();
				if (m_Struck != window)
				{
					m_Struck = window;
					GetGame().GetCallqueue().CallLater(WreckVehicles, (window.m_fTo - m_Flight.GetClock()) * 1000 + IMPACT_MS);
				}
			}

			fire = false;
		}

		m_fNextLook -= timeSlice;
		if (fire && m_fNextLook <= 0)
		{
			m_fNextLook = LOOK_SECONDS;
			StrikeSoldiers(window);
		}

		if (fire == m_bGuns)
			return;

		m_bGuns = fire;
		SetGuns(fire);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (!GetGame().InPlayMode() || !Replication.IsServer())
			return;

		m_Flight = WADE_HC_FlightComponent.Cast(owner.FindComponent(WADE_HC_FlightComponent));
		typename loadout = LOADOUT_CLASS.ToType();
		if (loadout)
			m_Loadout = GenericComponent.Cast(owner.FindComponent(loadout));

		if (!m_Flight || !m_Loadout)
			PrintFormat("WADE_HC | %1: the weapons cannot be used", owner.GetName(), level: LogLevel.ERROR);

		SetEventMask(owner, EntityEvent.SIMULATE);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(WreckVehicles);

		super.OnDelete(owner);
	}
}
