//! Read the optional TILW trigger on the server without a hard addon dependency.
class TLP_BunkerHud
{
	protected typename m_Type;
	protected int m_iElapsed = -1;
	protected int m_iDuration = -1;
	protected int m_iRadius = -1;
	protected int m_iHeld = -1;

	//------------------------------------------------------------------------------------------------
	void TLP_BunkerHud()
	{
		m_Type = "TILW_BaseTriggerEntity".ToType();
		if (!m_Type)
			return;
		for (int i; i < m_Type.GetVariableCount(); i++)
		{
			switch (m_Type.GetVariableName(i))
			{
				case "m_changeProgress": m_iElapsed = i; break;
				case "m_captureTime": m_iDuration = i; break;
				case "m_queryRadius": m_iRadius = i; break;
				case "m_lastResult": m_iHeld = i; break;
			}
		}
		if (m_iElapsed < 0 || m_iDuration < 0 || m_iRadius < 0 || m_iHeld < 0)
			Print("Domination | TILW capture fields unavailable", LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected bool Show(GC_LobbyPlayerController owner, vector position, IEntity trigger, int number)
	{
		if (!trigger)
			return false;

		float radius;
		m_Type.GetVariableValue(trigger, m_iRadius, radius);
		if (vector.Distance(position, trigger.GetOrigin()) > radius)
			return false;

		bool held;
		m_Type.GetVariableValue(trigger, m_iHeld, held);
		if (held)
			return false;

		int elapsed;
		float duration;
		m_Type.GetVariableValue(trigger, m_iDuration, duration);
		m_Type.GetVariableValue(trigger, m_iElapsed, elapsed);
		if (duration <= 0)
			return false;

		float seconds = elapsed * 0.001;
		int remaining = Math.Max(1, Math.Ceil(duration - seconds));
		string time = string.Format("%1:%2", remaining / 60, (remaining % 60).ToString(2));
		array<string> titles = {string.Format("CAPTURING BUNKER %1", number)};
		array<string> left = {""};
		array<string> right = {"COAL"};
		array<string> states = {time};
		array<vector> bars = {Vector(0, Math.Clamp(seconds / duration, 0, 1), 1)};
		array<bool> dual = {false};
		owner.GC_SendCaptureHud(titles, left, right, states, bars, dual);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void Update(array<IEntity> triggers)
	{
		if (!Replication.IsServer() || m_iElapsed < 0 || m_iDuration < 0 || m_iRadius < 0 || m_iHeld < 0)
			return;

		PlayerManager players = GetGame().GetPlayerManager();
		array<int> ids = {};
		players.GetPlayers(ids);
		array<string> empty = {};
		array<vector> bars = {};
		array<bool> dual = {};
		foreach (int id : ids)
		{
			GC_LobbyPlayerController owner = GC_LobbyPlayerController.Cast(players.GetPlayerController(id));
			if (!owner)
				continue;

			SCR_ChimeraCharacter body = owner.GetPlayingCharacter();
			bool visible = false;
			if (body && body.GetFactionKey() == "COAL")
			{
				foreach (int i, IEntity trigger : triggers)
				{
					if (Show(owner, body.GetOrigin(), trigger, i + 1))
					{
						visible = true;
						break;
					}
				}
			}
			// GC suppresses empty updates once the previous card has been cleared.
			if (!visible)
				owner.GC_SendCaptureHud(empty, empty, empty, empty, bars, dual);
		}
	}
}
