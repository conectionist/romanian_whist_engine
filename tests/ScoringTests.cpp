#include <catch2/catch_test_macros.hpp>

#include <romanian_whist/Scoring.h>
#include <romanian_whist/strategies/common/OneTrickThreshold.h>

using namespace romanian_whist;

// The expected numbers are typed out rather than computed, so the rule is
// checked from outside: an exact bid of n scores n + 5, a miss scores minus how
// far it was.
TEST_CASE("Scoring: scoreRound for every bid and trick count from 0 to 8", "[scoring]")
{
    const int expected[9][9] = {
        // A row is a bid, a column is the tricks won, both 0 to 8.
        {  5,  -1,  -2,  -3,  -4,  -5,  -6,  -7,  -8},  // bid 0
        { -1,   6,  -1,  -2,  -3,  -4,  -5,  -6,  -7},  // bid 1
        { -2,  -1,   7,  -1,  -2,  -3,  -4,  -5,  -6},  // bid 2
        { -3,  -2,  -1,   8,  -1,  -2,  -3,  -4,  -5},  // bid 3
        { -4,  -3,  -2,  -1,   9,  -1,  -2,  -3,  -4},  // bid 4
        { -5,  -4,  -3,  -2,  -1,  10,  -1,  -2,  -3},  // bid 5
        { -6,  -5,  -4,  -3,  -2,  -1,  11,  -1,  -2},  // bid 6
        { -7,  -6,  -5,  -4,  -3,  -2,  -1,  12,  -1},  // bid 7
        { -8,  -7,  -6,  -5,  -4,  -3,  -2,  -1,  13},  // bid 8
    };

    for(unsigned int bid = 0 ; bid <= 8 ; bid++)
    {
        for(unsigned int tricks = 0 ; tricks <= 8 ; tricks++)
        {
            INFO("bid " << bid << ", tricks won " << tricks);
            REQUIRE(scoreRound(bid, tricks) == expected[bid][tricks]);
        }
    }
}

TEST_CASE("Scoring: scoreRound can be evaluated at compile time", "[scoring]")
{
    static_assert(scoreRound(3, 3) == 8);
    static_assert(scoreRound(0, 4) == -4);
    static_assert(scoreRound(6, 2) == -4);

    SUCCEED();
}

TEST_CASE("Scoring: a one-card round does not count for streaks, every other round does", "[scoring]")
{
    REQUIRE_FALSE(countsForStreaks(1));

    for(unsigned int tricks = 2 ; tricks <= 8 ; tricks++)
    {
        INFO("tricks " << tricks);
        REQUIRE(countsForStreaks(tricks));
    }
}

// Bidding 0 gains 6 over bidding 1 when the one card loses and bidding 1 gains 7
// over bidding 0 when it wins, so the two are worth the same at 6/13.
TEST_CASE("Scoring: the one-card bidding threshold is 6/13", "[scoring]")
{
    REQUIRE(common::THRESHOLD_ONE_TRICK == 6.0f / 13.0f);
}
