//! Keeps a soldier at his post while nothing else is going on: he watches his sector, and walks back when a fight
//! has drawn him away. A soldier who only idles strolls back to his formation or tries out covers instead.
class WADE_CL_PostBehavior : SCR_AIWaitBehavior
{
	protected vector m_vPost;
	protected float m_fHeading;
	protected float m_fNextLook;
	protected float m_fNextReturn;

	// Above idling, below looking for the source of a shot.
	protected static const float PRIORITY = 2.5;
	protected static const float REACH = 2.5;
	protected static const float SECTOR = 50;

	//------------------------------------------------------------------------------------------------
	void WADE_CL_PostBehavior(SCR_AIUtilityComponent utility, SCR_AIActivityBase groupActivity)
	{
		SetPriority(PRIORITY);
	}

	//------------------------------------------------------------------------------------------------
	//! Makes a spot the soldier's post. The heading is the middle of his sector.
	static bool Assign(IEntity soldier, vector post, float heading)
	{
		SCR_AIUtilityComponent utility = WADE_CL_Tools.GetUtility(soldier);
		if (!utility)
			return false;

		WADE_CL_PostBehavior behavior = new WADE_CL_PostBehavior(utility, null);
		behavior.m_vPost = post;
		behavior.m_fHeading = heading;
		utility.AddAction(behavior);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Runs again and again for as long as the soldier has nothing more important to do.
	override void OnActionExecuted()
	{
		super.OnActionExecuted();
		if (!m_Utility || !m_Utility.m_OwnerEntity)
			return;

		float now = WADE_CL_Tools.Now();
		vector place = m_Utility.m_OwnerEntity.GetOrigin();
		if (vector.DistanceXZ(place, m_vPost) > REACH)
		{
			if (now < m_fNextReturn)
				return;

			m_fNextReturn = now + 20;
			m_Utility.AddAction(new SCR_AIMoveIndividuallyBehavior(m_Utility, null, m_vPost, PRIORITY + 0.5, radius: 0.5));
			return;
		}

		if (now < m_fNextLook || !m_Utility.m_LookAction)
			return;

		m_fNextLook = now + Math.RandomFloat(4, 14);
		vector direction = Vector(m_fHeading + Math.RandomFloat(-SECTOR, SECTOR), 0, 0).AnglesToVector();
		m_Utility.m_LookAction.LookAt(place + direction * 40 + vector.Up * 1.5, 1, 3);
	}
}
