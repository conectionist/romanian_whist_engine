#ifndef ROMANIAN_WHIST_SCOREBOARD_H
#define ROMANIAN_WHIST_SCOREBOARD_H

#include <romanian_whist/Round.h>
#include <romanian_whist/RoundSetup.h>
#include <romanian_whist/PlayerList.h>
#include <romanian_whist/Scoring.h>

#include <vector>
#include <utility>

namespace romanian_whist
{
enum class GameStructure
{
    S_181,
    S_818
};

class Scoreboard
{
private:
    std::vector<Round> rounds;
    unsigned int currentRound;

public:
    Scoreboard();
    void initialize(const GameStructure& structure, 
                    bool endWithForeheadAndHidden, 
                    bool all1GamesAreForehead,
                    PlayerList& players);

    // A schedule given outright. It must already be valid: this checks
    // nothing, and GameEngine::start() rejects a bad one. Seat 0 opens round 1,
    // the opener moves on a seat a round, and only count and type are read.
    void initialize(const std::vector<RoundSetup>& schedule, PlayerList& players);

    void incrementCurrentRound();
    Round& getCurrentRound();
    const Round& getCurrentRound() const;

    // Any round in the schedule. initialize() lays the whole schedule out up
    // front, so a round past getCurrentRoundIndex() exists but has not been
    // played yet - no bets, no tricks, no trump. Throws std::out_of_range
    // past the end of the schedule; GameEngine::getRound() checks first and
    // throws with a message naming the schedule length.
    const Round& getRound(unsigned int index) const;

    unsigned int getRoundCount() const;
    unsigned int getCurrentRoundIndex() const;
    
    void calculateScores(PlayerList& players);
    void commitRoundScores(PlayerList& players);

private:
    void addRound(Round&& round);
};

} // namespace romanian_whist

#endif
