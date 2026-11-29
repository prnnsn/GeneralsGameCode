// SPDX-License-Identifier: GPL-3.0-or-later
#include <gtest/gtest.h>
#include <limits>
#include "W3DDevice/Common/RadarPresentationHistory.h"

using RadarPresentation::Position;
using RadarPresentation::PositionHistory;

TEST(RadarPresentationHistory, ConsecutiveVisibleSamplesClampPhase)
{
	PositionHistory h;
	Position p = {};
	h.observeVisible(10, {0, 20}, false);
	ASSERT_TRUE(h.tryPosition(10, true, 0.0f, p));
	EXPECT_FLOAT_EQ(p.y, 20);
	h.observeVisible(11, {10, 40}, true);
	h.observeVisible(11, {10, 40}, true);
	ASSERT_TRUE(h.tryPosition(11, true, 0.5f, p));
	EXPECT_FLOAT_EQ(p.x, 5);
	EXPECT_FLOAT_EQ(p.y, 30);
	ASSERT_TRUE(h.tryPosition(11, true, -1.0f, p));
	EXPECT_FLOAT_EQ(p.x, 0);
	ASSERT_TRUE(h.tryPosition(11, true, 2.0f, p));
	EXPECT_FLOAT_EQ(p.x, 10);
}

TEST(RadarPresentationHistory, VisibilityLossClearsHistoryEvenWithinTick)
{
	PositionHistory h;
	Position p = {};
	h.observeVisible(10, {1, 2}, false);
	h.observeVisible(11, {3, 4}, true);
	ASSERT_FALSE(h.tryPosition(11, false, 0.5f, p));
	EXPECT_FLOAT_EQ(p.x, 0);
	EXPECT_FALSE(h.tryPosition(11, true, 0.5f, p));
	h.observeVisible(11, {90, 80}, true);
	ASSERT_TRUE(h.tryPosition(11, true, 0.0f, p));
	EXPECT_FLOAT_EQ(p.x, 90);
}

TEST(RadarPresentationHistory, GapsReuseTeleportAndResetSnapToCurrent)
{
	PositionHistory h;
	Position p = {};
	h.observeVisible(10, {1, 2}, false);
	h.observeVisible(12, {20, 30}, true);
	ASSERT_TRUE(h.tryPosition(12, true, 0.0f, p));
	EXPECT_FLOAT_EQ(p.x, 20);
	h.observeVisible(13, {50, 60}, false);
	ASSERT_TRUE(h.tryPosition(13, true, 0.0f, p));
	EXPECT_FLOAT_EQ(p.x, 50);
	h.observeVisible(13, {70, 80}, true);
	ASSERT_TRUE(h.tryPosition(13, true, 0.0f, p));
	EXPECT_FLOAT_EQ(p.x, 70);
	h.reset();
	EXPECT_FALSE(h.tryPosition(13, true, 0.5f, p));
}

TEST(RadarPresentationHistory, MissingTickInvalidPositionAndCounterWrap)
{
	PositionHistory h;
	Position p = {};
	h.observeVisible(10, {1, 2}, false);
	EXPECT_FALSE(h.tryPosition(11, true, 0.5f, p));
	h.observeVisible(11, {std::numeric_limits<float>::quiet_NaN(), 3}, true);
	EXPECT_FALSE(h.tryPosition(11, true, 0.5f, p));
	h.observeVisible(std::numeric_limits<std::uint32_t>::max(), {5, 6}, false);
	h.observeVisible(0, {7, 8}, true);
	ASSERT_TRUE(h.tryPosition(0, true, 0.0f, p));
	EXPECT_FLOAT_EQ(p.x, 7);
	h.observeVisible(1, {9, 10}, true);
	ASSERT_TRUE(h.tryPosition(1, true, std::numeric_limits<float>::quiet_NaN(), p));
	EXPECT_FLOAT_EQ(p.x, 9);
}
