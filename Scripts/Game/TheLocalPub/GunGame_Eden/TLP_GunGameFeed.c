class TLP_GunGameFeed
{
	protected int m_iLastSerial;
	protected string m_sLastFeed;
	protected float m_fSlide;
	protected float m_aAge[TLP_GUNGAME_FEED_LIMIT];
	protected int m_iEntries;

	//------------------------------------------------------------------------------------------------
	void Update(Widget root, string messages, int serial, float dt)
	{
		if (!root)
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
				messages.Split("\n", feed, false);

			m_iEntries = Math.Min(feed.Count(), TLP_GUNGAME_FEED_LIMIT);
			for (int i; i < TLP_GUNGAME_FEED_LIMIT; i++)
			{
				Widget row = root.FindAnyWidget("Kill" + i.ToString());
				row.SetVisible(i < m_iEntries);
				if (i >= m_iEntries)
					continue;

				TextWidget label = TextWidget.Cast(row.FindAnyWidget("Message"));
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

		m_fSlide = Math.Max(0, m_fSlide - dt * 6);
		for (int j; j < m_iEntries; j++)
		{
			Widget item = root.FindAnyWidget("Kill" + j.ToString());
			FrameSlot.SetPosY(item, 44 + j * 36 - 36 * m_fSlide * m_fSlide);
			float opacity = 1 - j * 0.16;
			if (!j)
				opacity *= 1 - m_fSlide;
			else
				opacity += 0.16 * m_fSlide;

			m_aAge[j] = m_aAge[j] + dt;
			item.SetOpacity(opacity * Math.Clamp((5.95 - m_aAge[j]) * 5, 0, 1));
		}
	}
}
