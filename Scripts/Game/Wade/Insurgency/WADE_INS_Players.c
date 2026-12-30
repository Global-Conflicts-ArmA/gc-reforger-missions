//! Insurgency: one living player.
class WADE_INS_Player
{
	int m_iId;
	IEntity m_Entity;
	vector m_vPosition;
	vector m_vEye;
	//! Meters per second.
	float m_fSpeed;
	bool m_bRiding;
	//! Only passes over in a helicopter, too high and too fast to matter to anybody on the ground.
	bool m_bPassing;
}

//! Insurgency: the living players, how fast they move and what they can see. Spectators and Game Master cameras don't count.
class WADE_INS_Players
{
	protected static const float CLOSE = 110; // Nothing appears this close, seen or not
	protected static const float SEEN = 700; // Beyond this nobody notices a man appear
	protected static const float HIGH = 120; // Meters above the ground
	protected static const float CRUISE = 25; // Meters per second
	protected static const float TOO_FAST = 120; // Meters per second no vehicle reaches, so it was a teleport

	protected ref array<ref WADE_INS_Player> m_aPlayers = {};
	protected ref map<int, vector> m_mBefore = new map<int, vector>();

	//------------------------------------------------------------------------------------------------
	void Update(float seconds)
	{
		m_aPlayers.Clear();
		map<int, vector> positions = new map<int, vector>();
		PlayerManager manager = GetGame().GetPlayerManager();
		array<int> ids = {};
		manager.GetPlayers(ids);
		foreach (int id : ids)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(manager.GetPlayerControlledEntity(id));
			if (!character || GC_LobbyPlayerController.IsSpectatorEntity(character) || !WADE_INS_Tools.IsAlive(character))
				continue;

			WADE_INS_Player player = new WADE_INS_Player();
			player.m_iId = id;
			player.m_Entity = character;
			player.m_vPosition = character.GetOrigin();
			player.m_vEye = character.EyePosition();
			player.m_bRiding = character.IsInVehicle();
			vector before;
			if (m_mBefore.Find(id, before))
				player.m_fSpeed = vector.Distance(before, player.m_vPosition) / seconds;

			if (player.m_fSpeed > TOO_FAST)
				player.m_fSpeed = 0;

			vector below = WADE_INS_Tools.Ground(player.m_vPosition);
			player.m_bPassing = player.m_bRiding && player.m_fSpeed > CRUISE && player.m_vPosition[1] - below[1] > HIGH;

			positions.Set(id, player.m_vPosition);
			m_aPlayers.Insert(player);
		}

		m_mBefore = positions;
	}

	//------------------------------------------------------------------------------------------------
	int Count()
	{
		return m_aPlayers.Count();
	}

	//------------------------------------------------------------------------------------------------
	array<ref WADE_INS_Player> GetAll()
	{
		return m_aPlayers;
	}

	//------------------------------------------------------------------------------------------------
	//! Distance to the nearest player who doesn't just fly past.
	float GetDistance(vector place)
	{
		float nearest = float.MAX;
		foreach (WADE_INS_Player player : m_aPlayers)
		{
			if (!player.m_bPassing)
				nearest = Math.Min(nearest, vector.DistanceXZ(player.m_vPosition, place));
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	WADE_INS_Player FindNearest(vector place)
	{
		float nearest = float.MAX;
		WADE_INS_Player found;
		foreach (WADE_INS_Player player : m_aPlayers)
		{
			float distance = vector.DistanceXZ(player.m_vPosition, place);
			if (distance >= nearest)
				continue;

			nearest = distance;
			found = player;
		}

		return found;
	}

	//------------------------------------------------------------------------------------------------
	//! True if a man can appear on this spot without anybody noticing.
	//! \param[in] close nothing appears closer to a player than this, seen or not
	bool IsHidden(vector spot, float close = CLOSE)
	{
		vector chest = spot + "0 1.5 0";
		foreach (WADE_INS_Player player : m_aPlayers)
		{
			float distance = vector.Distance(player.m_vPosition, spot);
			if (distance < close)
				return false;

			if (distance < SEEN && WADE_INS_Tools.IsClearLine(player.m_vEye, chest, player.m_Entity.GetRootParent()))
				return false;
		}

		return true;
	}
}
