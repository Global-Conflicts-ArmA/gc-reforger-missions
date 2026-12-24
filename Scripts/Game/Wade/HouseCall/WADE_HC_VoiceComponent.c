[ComponentEditorProps(category: "GameScripted/Wade", description: "House Call: this person talks all the time. Players nearby hear a sound that repeats and follows him.")]
class WADE_HC_VoiceComponentClass : ScriptComponentClass
{
}

//! Goes on a character. Runs on every player's machine, never on a dedicated server. The sound only runs while the
//! listener is near, because the engine drops sounds nobody can hear. The server's clock decides where in the clip it
//! starts, so everybody hears the same words at the same time.
class WADE_HC_VoiceComponent : ScriptComponent
{
	[Attribute("", UIWidgets.ResourceNamePicker, "Audio project with the looped sound.", "acp")]
	protected ResourceName m_sSound;

	[Attribute("SOUND_HC_DOCTOR", UIWidgets.EditBox, "Name of the sound in the audio project.")]
	protected string m_sEvent;

	[Attribute("10", UIWidgets.EditBox, "Distance in meters at which the voice starts. Use the range set in the audio project.", params: "1 500")]
	protected float m_fRange;

	[Attribute("75253.729", UIWidgets.EditBox, "Length of the sound file in milliseconds.", params: "1 100000")]
	protected float m_fLength;

	protected AudioHandle m_Voice = AudioHandle.Invalid;

	//! Meters beyond the range before the sound is dropped, so that it does not switch on and off at the edge.
	protected static const float MARGIN = 5;
	//! Milliseconds the voice may be off from the server's clock before it is put right.
	protected static const float MAX_DRIFT = 300;
	protected static const string START_SIGNAL = "VoiceStart";

	//! Server clock minus this machine's own clock when the voice started, in milliseconds.
	protected float m_fClockGap;

	//------------------------------------------------------------------------------------------------
	protected bool IsPlaying()
	{
		return m_Voice != AudioHandle.Invalid && !AudioSystem.IsSoundPlayed(m_Voice);
	}

	//------------------------------------------------------------------------------------------------
	//! Milliseconds since the server loaded the world, the same number for every player.
	protected float GetServerTime()
	{
		ChimeraWorld world = GetGame().GetWorld();
		return world.GetServerTimestamp().DiffMilliseconds(null);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartVoice(vector transform[4])
	{
		float now = GetServerTime();
		float start = now - Math.Floor(now / m_fLength) * m_fLength;
		m_fClockGap = now - System.GetTickCount();
		m_Voice = AudioSystem.PlayEvent(m_sSound, m_sEvent, transform, {START_SIGNAL}, {start});
	}

	//------------------------------------------------------------------------------------------------
	protected void StopVoice()
	{
		if (m_Voice != AudioHandle.Invalid)
			AudioSystem.TerminateSound(m_Voice);

		m_Voice = AudioHandle.Invalid;
	}

	//------------------------------------------------------------------------------------------------
	//! Runs every frame, so that the voice stays with him in a flying helicopter.
	protected void UpdateVoice()
	{
		ChimeraCharacter person = ChimeraCharacter.Cast(GetOwner());
		if (!person || !person.GetCharacterController() || person.GetCharacterController().IsDead())
		{
			StopVoice();
			return;
		}

		vector transform[4];
		person.GetWorldTransform(transform);
		transform[3] = person.EyePosition();
		vector camera[4];
		GetGame().GetWorld().GetCurrentCamera(camera);
		float distance = vector.Distance(camera[3], transform[3]);
		if (IsPlaying())
		{
			if (distance > m_fRange + MARGIN || Math.AbsFloat(GetServerTime() - System.GetTickCount() - m_fClockGap) > MAX_DRIFT)
				StopVoice();
			else
				AudioSystem.SetSoundTransformation(m_Voice, transform);

			return;
		}

		if (distance < m_fRange)
			StartVoice(transform);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		if (!GetGame().InPlayMode() || RplSession.Mode() == RplMode.Dedicated)
			return;

		AudioSystem.PlayEventInitialize(m_sSound);
		GetGame().GetCallqueue().CallLater(UpdateVoice, 0, true);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(UpdateVoice);

		StopVoice();
		super.OnDelete(owner);
	}
}
