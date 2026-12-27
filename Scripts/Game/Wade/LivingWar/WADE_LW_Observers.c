//! Living war: somebody who must find real soldiers around them.
class WADE_LW_Observer
{
	int m_iId;
	//! May be empty in tests.
	IEntity m_Entity;
	vector m_vPosition;
	vector m_vEye;
	//! Where the observer will be in a few seconds.
	vector m_vAhead;
	float m_fRange;
}

//! Living war: the living players, and what they can see. Spectators and Game Master cameras don't count.
class WADE_LW_Observers
{
	protected static const float RANGE_FOOT = 1000;
	protected static const float RANGE_VEHICLE = 1500;
	protected static const float LEAD = 15; // Seconds of travel looked ahead
	protected static const float MAX_LEAD = 1500;
	protected static const float CLOSE = 120; // Nothing appears this close, seen or not
	protected static const float SEEN = 700; // Beyond this nobody notices a man appear
	protected static const float MAN = 1.5;

	protected ref array<ref WADE_LW_Observer> m_aObservers = {};
	protected ref map<int, vector> m_mLast = new map<int, vector>();

	//------------------------------------------------------------------------------------------------
	void Update(float seconds)
	{
		m_aObservers.Clear();
		FindAll();

		map<int, vector> last = new map<int, vector>();
		foreach (WADE_LW_Observer observer : m_aObservers)
		{
			observer.m_vAhead = observer.m_vPosition;
			vector before;
			if (m_mLast.Find(observer.m_iId, before))
			{
				vector lead = (observer.m_vPosition - before) * (LEAD / seconds);
				lead[1] = 0;
				float length = lead.Length();
				// a longer jump than any aircraft makes is a teleport, not travel
				if (length <= MAX_LEAD)
					observer.m_vAhead = observer.m_vPosition + lead;
			}

			last.Set(observer.m_iId, observer.m_vPosition);
		}

		m_mLast = last;
	}

	//------------------------------------------------------------------------------------------------
	protected void FindAll()
	{
		PlayerManager manager = GetGame().GetPlayerManager();
		array<int> players = {};
		manager.GetPlayers(players);
		foreach (int player : players)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(manager.GetPlayerControlledEntity(player));
			if (!character || GC_LobbyPlayerController.IsSpectatorEntity(character))
				continue;

			CharacterControllerComponent controller = character.GetCharacterController();
			if (!controller || controller.GetLifeState() == ECharacterLifeState.DEAD)
				continue;

			float range = RANGE_FOOT;
			if (character.IsInVehicle())
				range = RANGE_VEHICLE;

			Add(player, character, character.GetOrigin(), character.EyePosition(), range);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Add(int id, IEntity entity, vector position, vector eye, float range)
	{
		WADE_LW_Observer observer = new WADE_LW_Observer();
		observer.m_iId = id;
		observer.m_Entity = entity;
		observer.m_vPosition = position;
		observer.m_vEye = eye;
		observer.m_fRange = range;
		m_aObservers.Insert(observer);
	}

	//------------------------------------------------------------------------------------------------
	//! How near the nearest observer is, now or in a few seconds, as a share of the range around them. Below 1 is within it.
	float GetNearness(float x, float z)
	{
		float best = 999;
		foreach (WADE_LW_Observer observer : m_aObservers)
		{
			float startX = observer.m_vPosition[0];
			float startZ = observer.m_vPosition[2];
			float dx = observer.m_vAhead[0] - startX;
			float dz = observer.m_vAhead[2] - startZ;
			float share = 0;
			float square = dx * dx + dz * dz;
			if (square > 1)
				share = Math.Clamp(((x - startX) * dx + (z - startZ) * dz) / square, 0, 1);

			float distance = WADE_LW_War.Distance(startX + dx * share, startZ + dz * share, x, z);
			best = Math.Min(best, distance / observer.m_fRange);
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! True if a man can appear on this spot without anybody noticing.
	bool IsHidden(vector spot)
	{
		foreach (WADE_LW_Observer observer : m_aObservers)
		{
			float distance = vector.Distance(observer.m_vPosition, spot);
			if (distance < CLOSE)
				return false;

			if (distance < SEEN && CanSee(observer.m_vEye, spot + Vector(0, MAN, 0), observer.m_Entity))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	static bool CanSee(vector from, vector to, IEntity viewer)
	{
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = to;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		if (viewer)
			trace.Exclude = viewer.GetRootParent();

		return GetGame().GetWorld().TraceMove(trace) >= 1;
	}
}
