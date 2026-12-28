//! Insurgency on Zargabad: the squad leader calls a bomb by placing a map marker with the text "CAS".
class WADE_IZ_Strikes
{
	protected static const string CALL = "CAS";
	protected static const string TITLE = "Close air support";

	protected WADE_IZ_DirectorComponent m_Director;
	protected int m_iLeft;
	protected float m_fPause;

	//------------------------------------------------------------------------------------------------
	void WADE_IZ_Strikes(WADE_IZ_DirectorComponent director)
	{
		m_Director = director;
		m_iLeft = director.GetExtraSettings().m_iStrikes;
	}

	//------------------------------------------------------------------------------------------------
	//! Call every second.
	void Update()
	{
		m_fPause = Math.Max(m_fPause - 1, 0);
		SCR_MapMarkerManagerComponent manager = SCR_MapMarkerManagerComponent.GetInstance();
		if (!manager)
			return;

		foreach (SCR_MapMarkerBase marker : manager.GetStaticMarkers())
		{
			if (!marker || marker.GetMarkerOwnerID() <= 0)
				continue;

			string text = marker.GetCustomText();
			text.TrimInPlace();
			text.ToUpper();
			if (text != CALL || !m_Director.IsLeader(marker.GetMarkerOwnerID()))
				continue;

			// The list changes here, so the next call has to wait for the next second.
			Answer(manager, marker);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Answer(SCR_MapMarkerManagerComponent manager, SCR_MapMarkerBase marker)
	{
		int player = marker.GetMarkerOwnerID();
		int id = marker.GetMarkerID();
		int spot[2];
		marker.GetWorldPos(spot);
		manager.OnRemoveSynchedMarker(id);
		manager.OnAskRemoveStaticMarker(id);

		if (m_iLeft <= 0)
		{
			WADE_IZ_DirectorComponent.TellPlayer(player, TITLE, "No more support is available.");
			return;
		}

		if (m_fPause > 0)
		{
			WADE_IZ_DirectorComponent.TellPlayer(player, TITLE, string.Format("Available again in %1 seconds.", Math.Ceil(m_fPause)));
			return;
		}

		if (!Bomb(Vector(spot[0], 0, spot[1]), player))
			return;

		m_iLeft--;
		m_fPause = m_Director.GetExtraSettings().m_fStrikePause;
		WADE_IZ_DirectorComponent.TellPlayer(player, TITLE, string.Format("Bomb on the way. %1 left.", m_iLeft));
	}

	//------------------------------------------------------------------------------------------------
	//! The plane comes from the direction of the base.
	protected bool Bomb(vector place, int player)
	{
		float heading = WADE_INS_Tools.HeadingTo(m_Director.GetBase(), place);
		IEntity plane = WADE_INS_Tools.SpawnAt(WADE_IZ_Prefabs.BOMBER, WADE_INS_Tools.Ground(place), heading);
		if (!plane)
			return false;

		SCR_EditableEntityComponent strike = SCR_EditableEntityComponent.Cast(plane.FindComponent(SCR_EditableEntityComponent));
		if (!strike)
		{
			WADE_INS_Tools.Remove(plane);
			return false;
		}

		SCR_EditableEntityComponent parent;
		strike.EOnEditorPlace(parent, null, 0, false, player);
		return true;
	}
}
