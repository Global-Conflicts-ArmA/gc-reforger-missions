//! Insurgency: one red square of a town. A few insurgents live in it. It turns green once the platoon has cleared it.
class WADE_INS_Square
{
	protected static const float WAKE = 420;
	protected static const float SLEEP = 650;
	protected static const float SLEEP_AFTER = 45;
	protected static const float LEFT_ALONE = 300; // Insurgents only come back this far from players
	protected static const float CLEAR_AFTER = 12;

	protected WADE_INS_DirectorComponent m_Director;
	protected WADE_INS_Town m_Town;
	protected GC_MapShapeComponent m_Shape;
	protected vector m_vCenter;
	protected float m_fHalf; // Half the side of the square
	protected ref WADE_INS_Squad m_Squad;
	protected int m_iMen = -1; // Not decided yet
	protected int m_iGuards;
	protected float m_fFar;
	protected float m_fQuiet;
	protected bool m_bClear;

	//------------------------------------------------------------------------------------------------
	void WADE_INS_Square(WADE_INS_DirectorComponent director, WADE_INS_Town town, vector center, GC_MapShapeComponent shape)
	{
		m_Director = director;
		m_Town = town;
		m_vCenter = center;
		m_Shape = shape;
		m_fHalf = director.GetSettings().m_fSquare * 0.5;
		Paint(WADE_INS_Map.HOSTILE);
	}

	//------------------------------------------------------------------------------------------------
	//! One flat color, no outline.
	protected void Paint(int color)
	{
		if (m_Shape)
			m_Shape.SetStyle(0, 1, false, true, color);
	}

	//------------------------------------------------------------------------------------------------
	vector GetCenter()
	{
		return m_vCenter;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Town GetTown()
	{
		return m_Town;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Squad GetSquad()
	{
		return m_Squad;
	}

	//------------------------------------------------------------------------------------------------
	bool IsClear()
	{
		return m_bClear;
	}

	//------------------------------------------------------------------------------------------------
	//! Something in this square is worth guarding.
	void AddGuards(int men)
	{
		m_iGuards += men;
		if (m_iMen >= 0)
			m_iMen += men;
	}

	//------------------------------------------------------------------------------------------------
	bool CanFillAgain()
	{
		return m_bClear && !m_Town.IsGuarded() && m_Director.GetPlayers().GetDistance(m_vCenter) > LEFT_ALONE;
	}

	//------------------------------------------------------------------------------------------------
	//! Insurgents moved back in while nobody was looking.
	void FillAgain()
	{
		m_iGuards = 0;
		m_iMen = Math.Max(DecideMen(), 2);
		m_bClear = false;
		m_fQuiet = 0;
		m_fFar = 0;
		Paint(WADE_INS_Map.HOSTILE);
	}

	//------------------------------------------------------------------------------------------------
	//! The square was already clear when the last session ended.
	void Restore()
	{
		m_bClear = true;
		Paint(WADE_INS_Map.LIBERATED);
	}

	//------------------------------------------------------------------------------------------------
	string GetName()
	{
		if (!m_Shape)
			return "";

		return m_Shape.GetOwner().GetName();
	}

	//------------------------------------------------------------------------------------------------
	//! More insurgents where the people support them and when more players are around.
	protected int DecideMen()
	{
		float hostility = 1.35 - m_Town.m_fFeeling * 0.01;
		if (m_iGuards == 0 && m_Town.m_fFeeling >= 70 && WADE_INS_Tools.Chance(0.5))
			return 0;

		float crowd = Math.Clamp(m_Director.GetPlayers().Count() / 18.0, 0.55, 1.25);
		float men = Math.RandomFloat(1.5, 4) * hostility + m_iGuards;
		return Math.ClampInt(Math.Round(men * crowd * m_Director.GetMorale().GetStrength()), 1, 16);
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second.
	void Update()
	{
		if (m_bClear)
			return;

		float distance = m_Director.GetPlayers().GetDistance(m_vCenter);
		if (!m_Squad)
		{
			if (distance < WAKE)
				Wake();

			return;
		}

		m_Squad.Update();
		if (distance > SLEEP)
			m_fFar += 1;
		else
			m_fFar = 0;

		if (m_fFar > SLEEP_AFTER)
		{
			m_iMen = m_Squad.CountLeft();
			m_Squad.Remove();
			m_Squad = null;
			m_fFar = 0;
			return;
		}

		if (!IsPlayerInside() || m_Squad.CountWaiting() > 0 || m_Squad.CountFitNear(m_vCenter, m_fHalf * 1.4) > 0)
		{
			m_fQuiet = 0;
			return;
		}

		// Men of this square who are still on their feet elsewhere may be on their way back.
		if (m_Squad.CountFit() > 0)
			m_fQuiet += 0.15;
		else
			m_fQuiet += 1;

		if (m_fQuiet >= CLEAR_AFTER)
			SetClear();
	}

	//------------------------------------------------------------------------------------------------
	protected void Wake()
	{
		if (m_iMen < 0)
			m_iMen = DecideMen();

		WADE_INS_EOrder order = WADE_INS_EOrder.HOLD;
		if (WADE_INS_Tools.Chance(0.6))
			order = WADE_INS_EOrder.WALK;

		m_Squad = new WADE_INS_Squad(m_Director, m_iMen, m_vCenter, m_fHalf * 0.85, order, m_vCenter);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsPlayerInside()
	{
		foreach (WADE_INS_Player player : m_Director.GetPlayers().GetAll())
		{
			vector offset = player.m_vPosition - m_vCenter;
			if (Math.AbsFloat(offset[0]) < m_fHalf && Math.AbsFloat(offset[2]) < m_fHalf)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetClear()
	{
		m_bClear = true;
		Paint(WADE_INS_Map.LIBERATED);

		// Men who left the square stay around as long as somebody is near.
		m_Director.AddStray(m_Squad);
		m_Squad = null;
		m_Town.OnSquareCleared();
	}
}

//! Insurgency: a town, its people and how they feel about the platoon.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sName")]
class WADE_INS_Town
{
	[Attribute("", UIWidgets.EditBox, "Name shown on the status page.")]
	string m_sName;

	[Attribute("30", UIWidgets.Slider, "How the people feel about the platoon at the start: 0 hostile, 50 unsure, 100 friendly. Varies a little every time.", params: "0 100 1")]
	float m_fFeeling;

	[Attribute("6", UIWidgets.EditBox, "Civilians on the streets while players are near.", params: "0 20")]
	int m_iPeople;

	[Attribute("", UIWidgets.EditBox, "Names of the map shapes that mark the squares of this town. Each stands in the middle of its square.")]
	ref array<string> m_aSquareNames;

	protected static const float FEELING_PER_TOWN = 25; // Shared among its squares
	protected static const float WAKE = 480;
	protected static const float SLEEP = 800;

	protected WADE_INS_DirectorComponent m_Director;
	protected ref array<ref WADE_INS_Square> m_aSquares = {};
	protected ref array<IEntity> m_aPeople = {};
	protected ref array<SCR_AIGroup> m_aGroups = {};
	protected ref array<AIWaypoint> m_aWaypoints = {};
	protected ref array<IEntity> m_aCars = {};
	protected ref array<vector> m_aCarPlaces = {};
	protected ref WADE_INS_Militia m_Militia;
	protected int m_iMilitia; // Afghan soldiers who guard the town
	protected bool m_bRewarded;
	protected bool m_bVisited;
	protected int m_iStreet;
	protected int m_iWaiting;
	protected bool m_bAwake;
	protected vector m_vCenter;
	protected float m_fReach;

	//------------------------------------------------------------------------------------------------
	void Begin(WADE_INS_DirectorComponent director)
	{
		m_Director = director;
		m_fFeeling = Math.Clamp(m_fFeeling + Math.RandomFloat(-10, 10), 0, 100);
		m_iStreet = m_iPeople;
		foreach (string name : m_aSquareNames)
		{
			GC_MapShapeComponent shape = WADE_INS_Map.FindShape(name);
			if (!shape)
			{
				PrintFormat("WADE_INS | Square missing: %1", name, level: LogLevel.ERROR);
				continue;
			}

			vector center = shape.GetOwner().GetOrigin();
			m_vCenter = m_vCenter + center;
			m_aSquares.Insert(MakeSquare(name, center, shape));
		}

		if (m_aSquares.IsEmpty())
			return;

		m_vCenter = WADE_INS_Tools.Ground(m_vCenter * (1.0 / m_aSquares.Count()));
		foreach (WADE_INS_Square square : m_aSquares)
		{
			m_fReach = Math.Max(m_fReach, vector.DistanceXZ(square.GetCenter(), m_vCenter));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected WADE_INS_Square MakeSquare(string name, vector center, GC_MapShapeComponent shape)
	{
		return new WADE_INS_Square(m_Director, this, center, shape);
	}

	//------------------------------------------------------------------------------------------------
	array<ref WADE_INS_Square> GetSquares()
	{
		return m_aSquares;
	}

	//------------------------------------------------------------------------------------------------
	vector GetCenter()
	{
		return m_vCenter;
	}

	//------------------------------------------------------------------------------------------------
	int CountClear()
	{
		int count;
		foreach (WADE_INS_Square square : m_aSquares)
		{
			if (square.IsClear())
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody of the platoon has been there, or done something the people talk about.
	bool IsVisited()
	{
		return m_bVisited;
	}

	//------------------------------------------------------------------------------------------------
	//! Insurgents don't come back while Afghan soldiers are here.
	bool IsGuarded()
	{
		return m_iMilitia > 0;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Squad GetMilitia()
	{
		return m_Militia;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateMilitia()
	{
		if (m_iMilitia == 0)
			return;

		if (!m_Militia)
		{
			if (m_bAwake)
				m_Militia = new WADE_INS_Militia(m_Director, m_iMilitia, m_aSquares[0].GetCenter(), 60, WADE_INS_EOrder.WALK, m_aSquares[0].GetCenter());

			return;
		}

		m_Militia.Update();
		m_iMilitia = m_Militia.CountLeft();
		if (m_bAwake && m_iMilitia > 0)
			return;

		if (m_iMilitia == 0)
			m_Director.GetIntel().Log("The Afghan soldiers in " + m_sName + " are dead. The town is open to the insurgents again.");

		m_Militia.Remove();
		m_Militia = null;
	}

	//------------------------------------------------------------------------------------------------
	void ChangeFeeling(float change)
	{
		m_bVisited = true;
		m_fFeeling = Math.Clamp(m_fFeeling + change, 0, 100);
	}

	//------------------------------------------------------------------------------------------------
	//! What the last session left behind.
	void Restore(float feeling, int soldiers, bool rewarded)
	{
		m_fFeeling = feeling;
		m_iMilitia = soldiers;
		m_bRewarded = rewarded;
		m_bVisited = CountClear() > 0;
	}

	//------------------------------------------------------------------------------------------------
	int CountSoldiers()
	{
		return m_iMilitia;
	}

	//------------------------------------------------------------------------------------------------
	bool IsRewarded()
	{
		return m_bRewarded;
	}

	//------------------------------------------------------------------------------------------------
	string DescribeFeeling()
	{
		if (m_fFeeling >= 70)
			return "friendly";

		if (m_fFeeling >= 30)
			return "wary";

		return "hostile";
	}

	//------------------------------------------------------------------------------------------------
	void OnSquareCleared()
	{
		ChangeFeeling(FEELING_PER_TOWN / m_aSquares.Count());
		if (!m_bRewarded && CountClear() == m_aSquares.Count())
		{
			m_bRewarded = true;
			ChangeFeeling(15);
			m_Director.AddScore(20);
			m_Director.GetMorale().ChangeSupport(2);
			m_Director.GetIntel().Log("All of " + m_sName + " is clear.");
		}

		// The better the platoon's name in the country, the more likely that others take over from here.
		if (!IsGuarded() && CountClear() == m_aSquares.Count() && WADE_INS_Tools.Chance(Math.Min(m_Director.GetMorale().GetSupport() * 0.025, 0.8)))
		{
			m_iMilitia = Math.RandomIntInclusive(4, 6);
			m_Director.GetIntel().Log("Afghan soldiers are on their way to guard " + m_sName + ". Hold your fire.");
		}

		m_Director.ShowPage();
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second.
	void Update()
	{
		foreach (WADE_INS_Square square : m_aSquares)
		{
			square.Update();
		}

		for (int i = m_aPeople.Count() - 1; i >= 0; i--)
		{
			IEntity person = m_aPeople[i];
			if (!WADE_INS_Tools.IsAlive(person))
			{
				m_aPeople.Remove(i);
				continue;
			}

			if (!WADE_INS_Cuffs.IsTied(person) && !m_Director.TryTurn(this, person))
				continue;

			// No longer one of the villagers. Somebody in cuffs stays where the platoon takes them.
			m_aPeople.Remove(i);
			if (WADE_INS_Cuffs.IsTied(person))
				m_Director.OnInnocentArrested(this, person);
		}

		float distance = m_Director.GetPlayers().GetDistance(m_vCenter) - m_fReach;
		if (!m_bAwake && distance < WAKE)
		{
			m_bAwake = true;
			m_iWaiting = m_iStreet;
			MakeStreets();
			ParkCars();
		}
		else if (m_bAwake && distance > SLEEP)
		{
			SendHome();
		}

		UpdateMilitia();
	}

	//------------------------------------------------------------------------------------------------
	//! People
	//------------------------------------------------------------------------------------------------
	int CountPeople()
	{
		return m_aPeople.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Points the people walk between, shared by everybody in town.
	protected void MakeStreets()
	{
		for (int i = 0; i < 8; i++)
		{
			WADE_INS_Square square = m_aSquares.GetRandomElement();
			vector place = WADE_INS_Tools.Scatter(square.GetCenter(), 45);
			vector free;
			if (SCR_WorldTools.FindEmptyTerrainPosition(free, place, 15, 1, 2))
				place = free;

			AIWaypoint waypoint = AIWaypoint.Cast(WADE_INS_Tools.SpawnAt(WADE_INS_Prefabs.PATROL, place, 0));
			if (!waypoint)
				continue;

			waypoint.SetCompletionRadius(5);
			m_aWaypoints.Insert(waypoint);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A few cars of the people who live here.
	protected void ParkCars()
	{
		int wanted = Math.RandomIntInclusive(1, 3);
		for (int i = 0; i < 12 && m_aCars.Count() < wanted; i++)
		{
			vector place;
			float heading;
			if (!m_Director.FindRoadside(m_aSquares.GetRandomElement().GetCenter(), 0, 90, place, heading))
				continue;

			vector spot;
			if (!SCR_WorldTools.FindEmptyTerrainPosition(spot, place, 6, 2.5, 2.5) || !m_Director.GetPlayers().IsHidden(spot))
				continue;

			IEntity car = WADE_INS_Tools.SpawnOnGround(WADE_INS_Prefabs.CARS.GetRandomElement(), spot, heading);
			if (!car)
				continue;

			m_aCars.Insert(car);
			m_aCarPlaces.Insert(spot);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Cars somebody drove away stay where they are.
	protected void RemoveCars()
	{
		foreach (int i, IEntity car : m_aCars)
		{
			if (car && vector.DistanceXZ(car.GetOrigin(), m_aCarPlaces[i]) < 10)
				WADE_INS_Tools.Remove(car);
		}

		m_aCars.Clear();
		m_aCarPlaces.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! Adds one civilian where nobody looks. The director calls this for one town at a time.
	bool SpawnNext()
	{
		if (!m_bAwake || m_iWaiting <= 0 || m_aWaypoints.IsEmpty())
			return false;

		// Big towns reach farther than anybody can see.
		WADE_INS_Square square = m_aSquares.GetRandomElement();
		if (m_Director.GetPlayers().GetDistance(square.GetCenter()) > WAKE)
			return false;

		vector place = WADE_INS_Tools.Scatter(square.GetCenter(), 45);
		vector spot;
		if (!SCR_WorldTools.FindEmptyTerrainPosition(spot, place, 12, 0.6, 2) || !m_Director.GetPlayers().IsHidden(spot))
			return false;

		m_iWaiting--;
		SCR_AIGroup.IgnoreSpawning(true);
		SCR_AIGroup group = SCR_AIGroup.Cast(WADE_INS_Tools.SpawnAt(WADE_INS_Prefabs.CIVILIAN_GROUP, spot, 0));
		SCR_AIGroup.IgnoreSpawning(false);
		IEntity person = WADE_INS_Tools.SpawnAt(m_Director.GetCivilian(), spot, Math.RandomFloat(0, 360));
		if (!group || !person)
		{
			WADE_INS_Tools.Remove(group);
			WADE_INS_Tools.Remove(person);
			return false;
		}

		group.SetDeleteWhenEmpty(false);
		group.AddAIEntityToGroup(person);
		m_aPeople.Insert(person);
		m_aGroups.Insert(group);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! People who arrived somewhere pick another place to go. Call now and then.
	void Stroll()
	{
		if (!m_bAwake || m_aWaypoints.IsEmpty())
			return;

		foreach (SCR_AIGroup group : m_aGroups)
		{
			if (group && group.GetAgentsCount() > 0 && !group.GetCurrentWaypoint() && WADE_INS_Tools.Chance(0.5))
				group.AddWaypoint(m_aWaypoints.GetRandomElement());
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SendHome()
	{
		m_bAwake = false;
		m_iStreet = Math.Min(m_iPeople, m_aPeople.Count() + m_iWaiting + 1);
		m_iWaiting = 0;
		foreach (IEntity person : m_aPeople)
		{
			WADE_INS_Tools.Remove(person);
		}

		foreach (SCR_AIGroup group : m_aGroups)
		{
			WADE_INS_Tools.Remove(group);
		}

		foreach (AIWaypoint waypoint : m_aWaypoints)
		{
			if (waypoint)
				SCR_EntityHelper.DeleteEntityAndChildren(waypoint);
		}

		RemoveCars();
		m_aPeople.Clear();
		m_aGroups.Clear();
		m_aWaypoints.Clear();
	}
}
