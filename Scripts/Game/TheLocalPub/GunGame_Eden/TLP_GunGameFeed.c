class TLP_GunGameFeed
{
	protected int m_iLastSerial;
	protected string m_sLastFeed;
	protected float m_fSlide;
	protected float m_aAge[TLP_GUNGAME_FEED_LIMIT];
	protected int m_iEntries;
	protected Widget m_aRows[TLP_GUNGAME_FEED_LIMIT];
	protected TextWidget m_aLabels[TLP_GUNGAME_FEED_LIMIT];
	protected bool m_bReady;
	protected static const float FADE_END = TLP_GunGameRound.FEED_MS * 0.001 - 0.05;
	protected static const float FADE_DURATION = 0.2;

	void Bind(Widget root)
	{
		m_bReady = false;
		m_iEntries = 0;
		m_sLastFeed = "";
		m_iLastSerial = 0;
		for (int i; i < TLP_GUNGAME_FEED_LIMIT; i++)
		{
			Widget row = root.FindAnyWidget("Kill" + i.ToString());
			if (row)
			{
				row.SetVisible(false);
				m_aLabels[i] = TextWidget.Cast(row.FindAnyWidget("Message"));
			}

			if (!row || !m_aLabels[i])
			{
				PrintFormat("Gun Game HUD: missing Kill%1 or its Message text. Feed disabled.", i, level: LogLevel.WARNING);
				return;
			}
			m_aRows[i] = row;
		}
		m_bReady = true;
	}

	//------------------------------------------------------------------------------------------------
	void Update(string messages, int serial, float dt)
	{
		if (!m_bReady)
			return;

		if (m_sLastFeed != messages || m_iLastSerial != serial)
		{
			if (m_iLastSerial != serial)
			{
				m_fSlide = 1;
				int added = Math.Clamp(serial - m_iLastSerial, 1, TLP_GUNGAME_FEED_LIMIT);
				for (int slot = TLP_GUNGAME_FEED_LIMIT - 1; slot >= 0; slot--)
				{
					if (slot < added)
						m_aAge[slot] = 0;
					else
						m_aAge[slot] = m_aAge[slot - added];
				}
			}
			m_iLastSerial = serial;
			m_sLastFeed = messages;
			array<string> feed = {};
			if (!messages.IsEmpty())
				messages.Split("\n", feed, true);

			m_iEntries = Math.Min(feed.Count(), TLP_GUNGAME_FEED_LIMIT);
			for (int i; i < TLP_GUNGAME_FEED_LIMIT; i++)
			{
				Widget row = m_aRows[i];
				row.SetVisible(i < m_iEntries);
				if (i >= m_iEntries)
					continue;

				TextWidget label = m_aLabels[i];
				FrameSlot.SetSizeX(row, 720);
				label.SetText(feed[i]);
				row.Update();
				float width, height;
				// GetTextSize already returns reference pixels, just like FrameSlot.
				label.GetTextSize(width, height);
				float size = Math.Clamp(width + 26, 80, 720);
				FrameSlot.SetSizeX(row, size);
				FrameSlot.SetPosX(row, -48 - size);
			}
		}

		if (!m_iEntries)
			return;

		// Include the last slide frame so every row lands on its exact resting position.
		bool sliding = m_fSlide > 0;
		m_fSlide = Math.Max(0, m_fSlide - dt * 6);
		for (int j; j < m_iEntries; j++)
		{
			float age = m_aAge[j];
			m_aAge[j] = age + dt;
			if (!sliding && (age >= FADE_END || m_aAge[j] <= FADE_END - FADE_DURATION))
				continue;

			Widget item = m_aRows[j];
			if (sliding)
				FrameSlot.SetPosY(item, 44 + j * 36 - 36 * m_fSlide * m_fSlide);
			float opacity = 1 - j * 0.16;
			if (!j)
				opacity *= 1 - m_fSlide;
			else
				opacity += 0.16 * m_fSlide;

			item.SetOpacity(opacity * Math.Clamp((FADE_END - m_aAge[j]) / FADE_DURATION, 0, 1));
		}
	}
}
