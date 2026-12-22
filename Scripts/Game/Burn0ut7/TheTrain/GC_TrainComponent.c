[ComponentEditorProps(category: "GameScripted/GC", description: "Ruha rail shuttle")]
class GC_TrainComponentClass : ScriptComponentClass
{
}

class GC_TrainComponent : ScriptComponent
{
	protected vector m_vPose[4];

	//------------------------------------------------------------------------------------------------
	protected PhysicsGeomDef Box(string name, vector size, vector offset)
	{
		PhysicsGeomDef shape = new PhysicsGeomDef(name, PhysicsGeom.CreateBox(size),
			"{7898C33735EFBBB0}Common/Materials/Game/Core/default.gamemat", EPhysicsLayerDefs.VehicleComplex);
		shape.Frame[3] = offset;
		return shape;
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		// The crew's native TruckCargo linking config resolves the named floor collider.
		ref PhysicsGeomDef shapes[] = {
			Box("Deck", "2.4 0.3 16.5", vector.Zero),
			Box("Left", "0.55 0.75 9.7", "-1.14 0.525 -3.225"),
			Box("Port", "0.55 0.75 3.25", "-1.14 0.525 6.45"),
			Box("GunSill", "0.2 0.35 3.2", "-1.14 0.325 3.225"),
			Box("Right", "0.55 0.75 16.35", "1.14 0.525 0"),
			Box("Rear", "2.4 0.51 0.55", "0 0.405 -7.92"),
			Box("Front", "2.4 0.51 0.55", "0 0.405 7.92"),
			Box("Locomotive", "2.68 3.6 18.8", "0 1.0 18.35")
		};
		Physics body = Physics.CreateDynamicEx(owner, vector.Zero, 80000, shapes);
		if (!body)
		{
			ClearEventMask(owner, EntityEvent.FRAME);
			return;
		}

		body.EnableGravity(false);
		body.SetActive(ActiveState.ACTIVE);
	}

	//------------------------------------------------------------------------------------------------
	protected float GetRunTime(GC_LobbyManager manager)
	{
		if (manager.GetLobbyPhase() != SCR_EGameModeState.GAME)
			return -1;

		return manager.GetPhaseElapsedTime() - 5;
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		GC_LobbyManager manager = GC_LobbyManager.GetManager();
		if (!manager)
			return;

		float elapsed = Math.Max(0, GetRunTime(manager));

		// Use the shared Match clock for smooth reversals and late joiners.
		float distance = 48 * (1 - Math.Cos(elapsed * 0.045));
		vector target[4];
		Math3D.MatrixCopy(m_vPose, target);
		target[3] = m_vPose[3] + m_vPose[2] * distance;
		owner.GetPhysics().SetTargetMatrix(target, Math.Max(0.08, timeSlice));
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		if (!GetGame().InPlayMode())
			return;

		owner.GetWorldTransform(m_vPose);
		owner.SetFlags(EntityFlags.ACTIVE, true);
		SetEventMask(owner, EntityEvent.FRAME | EntityEvent.INIT);
	}
}
