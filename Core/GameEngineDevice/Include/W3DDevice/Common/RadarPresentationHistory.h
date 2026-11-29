// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cmath>
#include <cstdint>

namespace RadarPresentation
{
struct Position
{
	float x;
	float y;
};

// Value-only history for one caller-verified identity in one map/view epoch.
// The caller owns the identity/generation, visibility and discontinuity checks.
// Never retain Object/RadarObject pointers or acquire hidden positions.
class PositionHistory
{
public:
	void reset()
	{
		m_previous = {};
		m_current = {};
		m_tick = 0;
		m_valid = false;
		m_pair = false;
	}

	// Call only with an authorized position. continuityConfirmed means the
	// same lifetime/epoch, no intervening visibility loss and no teleport.
	// A repeated tick with changed position is treated as a discontinuity.
	void observeVisible(std::uint32_t tick, Position position, bool continuityConfirmed)
	{
		if (!std::isfinite(position.x) || !std::isfinite(position.y))
		{
			reset();
			return;
		}
		if (m_valid && continuityConfirmed && tick == m_tick &&
			position.x == m_current.x && position.y == m_current.y)
			return;

		const bool consecutive = m_valid && continuityConfirmed &&
			tick > m_tick && tick - m_tick == 1;
		m_previous = consecutive ? m_current : position;
		m_current = position;
		m_tick = tick;
		m_pair = consecutive;
		m_valid = true;
	}

	// currentVisible is a fresh full read-only gate, not a cached flag.
	// A mismatch with the most recent completed tick is not drawable.
	// Failure invalidates history and clears the output.
	bool tryPosition(std::uint32_t tick, bool currentVisible, float phase, Position &out)
	{
		if (!currentVisible || !m_valid || tick != m_tick)
		{
			reset();
			out = {};
			return false;
		}
		if (!m_pair || !std::isfinite(phase) || phase >= 1.0f)
			out = m_current;
		else if (phase <= 0.0f)
			out = m_previous;
		else
		{
			// Weighted sum avoids overflow in (current - previous).
			out.x = (1.0f - phase) * m_previous.x + phase * m_current.x;
			out.y = (1.0f - phase) * m_previous.y + phase * m_current.y;
		}
		return true;
	}

private:
	Position m_previous = {};
	Position m_current = {};
	std::uint32_t m_tick = 0;
	bool m_valid = false;
	bool m_pair = false;
};
}
