//! What the crews find at a checkpoint of their patrol.
enum WADE_OS_EScene
{
	QUIET,
	POST,
	VILLAGE,
	WALKERS,
	TRUCKS,
	WRECK
}

//! On Station: one point of the routine patrol. The crews fly past, somebody down there has a word for them, and the
//! next point comes over the radio. Nothing here shoots at them.
class WADE_OS_Checkpoint : WADE_OS_Task
{
	protected static const float PASS_RANGE = 450;

	//! Where the crews come from.
	vector m_vFrom;
	protected WADE_OS_EScene m_eScene;
	protected int m_iNumber;
	protected string m_sLetter;
	protected ref WADE_OS_Column m_Trucks;

	//------------------------------------------------------------------------------------------------
	void WADE_OS_Checkpoint()
	{
		m_sTitle = "Routine patrol";
		m_fLimit = 36000;
		m_eWant = WADE_OS_EWant.PASS;
	}

	//------------------------------------------------------------------------------------------------
	//! Which checkpoint of the patrol this is. It decides the name.
	void SetNumber(int number)
	{
		m_iNumber = number;
		m_sKey = "patrol" + number;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnPlan()
	{
		array<WADE_OS_ESite> kinds = {WADE_OS_ESite.VILLAGE, WADE_OS_ESite.CROSSING, WADE_OS_ESite.OUTPOST, WADE_OS_ESite.COAST, WADE_OS_ESite.CROSSING};
		WADE_OS_ESite kind = kinds.GetRandomElement();
		WADE_OS_Site site = GetSites().Pick(kind, m_vFrom, 1500, 3400);
		if (!site)
			return false;

		m_vFocus = site.m_vPlace;
		m_eScene = WADE_OS_EScene.QUIET;
		if (kind == WADE_OS_ESite.VILLAGE)
			m_eScene = WADE_OS_EScene.VILLAGE;
		else if (kind == WADE_OS_ESite.CROSSING)
			m_eScene = PickRoadScene();
		else if (kind == WADE_OS_ESite.OUTPOST)
			m_eScene = WADE_OS_EScene.WALKERS;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_OS_EScene PickRoadScene()
	{
		array<WADE_OS_EScene> scenes = {WADE_OS_EScene.POST, WADE_OS_EScene.TRUCKS, WADE_OS_EScene.WRECK};
		return scenes.GetRandomElement();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnStart()
	{
		array<string> names = {"Anvil", "Badger", "Cobalt", "Dagger", "Ember", "Falcon", "Granite", "Hammer", "Iron", "Jackal", "Kodiak", "Lancer", "Mustang", "Nickel", "Onyx", "Puma"};
		m_sLetter = names[m_iNumber % names.Count()];
		m_sTitle = "Patrol: checkpoint " + m_sLetter;
		Note("point", m_vFocus, "Checkpoint " + m_sLetter);
		Brief("No requests at the moment. The patrol keeps an eye on the roads and villages around the airfield.",
			"Fly past " + Link("point", "Checkpoint " + m_sLetter) + ". The next one comes up once you have been there. A call for help always goes first.",
			"The pads on the airfield have fuel, ammunition and repairs for as long as you need them.");
		SetScene();
		string way = WADE_OS_Tools.Compass(m_vFrom, m_vFocus) + ", " + WADE_OS_Tools.ExactRange(vector.DistanceXZ(m_vFrom, m_vFocus));
		Main(Any({"Next checkpoint is " + m_sLetter + ", " + Describe(m_vFocus) + ". From you: " + way + ".",
			"Saber flight, fly to checkpoint " + m_sLetter + " at " + Describe(m_vFocus) + ". Head " + way + "."}));
	}

	//------------------------------------------------------------------------------------------------
	protected void SetScene()
	{
		if (m_eScene == WADE_OS_EScene.VILLAGE)
		{
			AddCivilians("people", 5, m_vFocus, 30).Roam(m_vFocus, 45);
			return;
		}

		if (m_eScene == WADE_OS_EScene.WALKERS)
		{
			WADE_OS_Squad walkers = AddFriends(m_sCaller, m_US.Squad(6), m_vFocus, Math.RandomFloat(0, 360), WADE_OS_ELayout.FILE, 6);
			walkers.SetPace(EMovementType.WALK);
			walkers.Roam(m_vFocus, 60);
			return;
		}

		vector point;
		float heading;
		if (!GetSites().FindRoad(m_vFocus, 150, point, heading))
			return;

		if (m_eScene == WADE_OS_EScene.POST)
		{
			vector side = WADE_OS_Tools.Offset(point, heading + 90, 6);
			AddRide(m_US, "post truck", m_US.m_aCars.GetRandomElement(), side, heading, false);
			AddRide(m_US, "post gun truck", WADE_OS_Prefabs.US_HUMVEE_ARMED, WADE_OS_Tools.Offset(point, heading - 90, 6), heading + 180, false, true);
			AddFriends(m_sCaller, m_US.Squad(5), WADE_OS_Tools.Offset(point, heading, 9), heading, WADE_OS_ELayout.RING, 6);
		}
		else if (m_eScene == WADE_OS_EScene.WRECK)
		{
			AddProp(WADE_OS_Prefabs.WRECK_TRUCK, WADE_OS_Tools.Offset(point, heading + 90, 5), heading + 25);
			Smoke(WADE_OS_Prefabs.FIRE_SMALL, WADE_OS_Tools.Offset(point, heading + 90, 5), 900);
		}
		else if (m_eScene == WADE_OS_EScene.TRUCKS)
		{
			SendTrucks();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SendTrucks()
	{
		WADE_OS_Road road = GetSites().PickRoad(m_vFocus, 2200, 200);
		if (!road)
			return;

		m_Trucks = new WADE_OS_Column();
		for (int i = 0; i < 3; i++)
		{
			float heading;
			vector place = WADE_OS_Tools.PointAlong(road.m_aPoints, 60 - i * 22, heading);
			m_Trucks.m_aRides.Insert(AddRide(m_US, "supply truck", m_US.m_aTrucks.GetRandomElement(), place, heading));
		}

		m_aColumns.Insert(m_Trucks);
		m_Trucks.Drive(road.m_aPoints, 40);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnUpdate(float seconds)
	{
		if (!IsCrewNear(m_vFocus, PASS_RANGE))
			return;

		string point = "Checkpoint " + m_sLetter;
		if (m_eScene == WADE_OS_EScene.POST)
			Win(m_sCaller, Any({"Saber, " + m_sCaller + " at " + point + ". Good to have you up there. Roads are open, nothing to report.", "Morning, Saber. " + point + " is quiet. Coffee's cold, but it's quiet."}));
		else if (m_eScene == WADE_OS_EScene.WALKERS)
			Win(m_sCaller, Any({"Saber, that's us on foot below you. " + m_sCaller + " has nothing to report.", m_sCaller + " here. We see you, Saber. All clear on the ground, we're moving on."}));
		else if (m_eScene == WADE_OS_EScene.TRUCKS)
			Win(WADE_OS_RadioComponent.BASE, Any({"Saber, those trucks on the road are ours. Regular supply run, no escort needed.", "Main copies " + point + ". The trucks down there belong to Packmule. Let them roll."}));
		else if (m_eScene == WADE_OS_EScene.WRECK)
			Win(WADE_OS_RadioComponent.BASE, Any({"Saber, we know about the burned-out truck at " + point + ". Recovery picks it up tonight.", "Copy the wreck at " + point + ". That one is from last night. Engineers have it on their list."}));
		else if (m_eScene == WADE_OS_EScene.VILLAGE)
			Win(WADE_OS_RadioComponent.BASE, Any({"Main copies " + point + ". People out on the street is a good sign. Continue your patrol.", "Copy, Saber, village looks normal. Continue the loop."}));
		else
			Win(WADE_OS_RadioComponent.BASE, Any({"Main copies " + point + ", nothing seen. Carry on.", "Copy " + point + " clear. Continue the loop, Saber."}));
	}
}
