// Wookiee School adaptation of the detective camera and destructible recorder in TTT.
[ComponentEditorProps(category: "GC Missions/Wookiee School")]
class GC_WSLensComponentClass : ScriptComponentClass {}

class GC_WSLensComponent : ScriptComponent
{
	static const ResourceName PREFAB = "{6BF452EB00CA0002}worlds/Burn0ut7/WookieeSchool/WookieeSchool/Camera/WS_Lens.et";

	[RplProp()]
	protected vector m_vForward;
	[RplProp(onRplName: "SignalLost")]
	protected bool m_bBroken;
	protected GC_WSCameraComponent m_LocalViewer;

	void SetLocalViewer(GC_WSCameraComponent monitor)
	{
		m_LocalViewer = monitor;
	}

	protected void SignalLost()
	{
		if (m_LocalViewer)
			m_LocalViewer.CloseFeed();
	}

	vector Forward() { return m_vForward; }
	bool Working() { return !m_bBroken; }

	static GC_WSLensComponent Deploy(IEntity user, vector forward)
	{
		vector point;
		if (!Replication.IsServer() || !Placement(user, forward, point))
			return null;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.AnglesToMatrix(Vector(forward.VectorToAngles()[0], 0, 0), params.Transform);
		params.Transform[3] = point + "0 1.19 0";
		IEntity prop = GetGame().SpawnEntityPrefab(Resource.Load(PREFAB), user.GetWorld(), params);
		if (!prop)
			return null;

		GC_WSLensComponent lens = GC_WSLensComponent.Cast(prop.FindComponent(GC_WSLensComponent));
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.Cast(prop.FindComponent(SCR_DamageManagerComponent));
		if (!lens || !damage)
		{
			SCR_EntityHelper.DeleteEntityAndChildren(prop);
			return null;
		}
		lens.Start(forward, damage);
		return lens;
	}

	protected void Start(vector forward, SCR_DamageManagerComponent damage)
	{
		m_vForward = forward;
		damage.GetOnDamage().Insert(OnHit);
		Replication.BumpMe();
	}

	protected void OnHit(notnull BaseDamageContext context)
	{
		if (m_bBroken || context.damageValue <= 0 || !Replication.IsServer())
			return;
		m_bBroken = true;
		SignalLost();
		Replication.BumpMe();
		GetGame().GetCallqueue().Call(RemoveLens);
	}

	protected void RemoveLens()
	{
		SCR_EntityHelper.DeleteEntityAndChildren(GetOwner());
	}

	override void OnDelete(IEntity owner)
	{
		SignalLost();
		GetGame().GetCallqueue().Remove(RemoveLens);
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.Cast(owner.FindComponent(SCR_DamageManagerComponent));
		if (damage)
			damage.GetOnDamage().Remove(OnHit);
		super.OnDelete(owner);
	}

	static vector GetPoint(IEntity entity, string boneName)
	{
		Animation animation = entity.GetAnimation();
		vector bone[4];
		if (animation)
		{
			int index = animation.GetBoneIndex(boneName);
			if (index >= 0 && animation.GetBoneMatrix(index, bone))
			{
				vector transform[4];
				vector worldBone[4];
				entity.GetWorldTransform(transform);
				Math3D.MatrixMultiply4(transform, bone, worldBone);
				return worldBone[3];
			}
		}
		return entity.GetOrigin();
	}

	static bool Surface(IEntity user, vector start, vector end, out vector point, out vector normal)
	{
		TraceParam trace = new TraceParam();
		trace.Start = start;
		trace.End = end;
		trace.Exclude = user;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		trace.LayerMask = EPhysicsLayerDefs.Projectile;
		float fraction = user.GetWorld().TraceMove(trace, null);
		if (fraction <= 0 || fraction >= 1)
			return false;
		if (trace.TraceEnt)
		{
			IEntity root = trace.TraceEnt.GetRootParent();
			if (ChimeraCharacter.Cast(root) || Vehicle.Cast(root) || (root.GetPhysics() && root.GetPhysics().IsDynamic()))
				return false;
		}
		point = start + (end - start) * fraction;
		normal = trace.TraceNorm;
		return normal.LengthSq() > 0.9 && !ChimeraWorldUtils.TryGetWaterSurfaceSimple(user.GetWorld(), point);
	}

	//! Use the aimed floor within reach, or a short step forward for level and upward views.
	static bool Placement(IEntity user, vector forward, out vector point)
	{
		if (!(forward.LengthSq() > 0.99 && forward.LengthSq() < 1.01))
			return false;
		vector eye = GetPoint(user, "Head");
		vector normal;
		if (!Surface(user, eye, eye + forward * 3.5, point, normal) || normal[1] < 0.85)
		{
			vector flat = Vector(forward[0], 0, forward[2]);
			if (flat.LengthSq() < 0.0001)
				flat = user.GetTransformAxis(2);
			flat.Normalize();
			vector step = user.GetOrigin() + flat * 1.1;
			if (!Surface(user, step + "0 0.65 0", step - "0 0.9 0", point, normal) || normal[1] < 0.85)
				return false;
		}
		point += "0 0.03 0";
		TraceParam check = new TraceParam();
		check.Start = eye;
		check.End = point + "0 0.12 0";
		check.Exclude = user;
		check.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		check.LayerMask = EPhysicsLayerDefs.Projectile;
		if (user.GetWorld().TraceMove(check, null) < 1)
			return false;
		check.Start = point;
		check.End = point + "0 1.4 0";
		return user.GetWorld().TraceMove(check, null) >= 1;
	}
}
