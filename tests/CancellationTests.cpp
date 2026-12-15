#include <catch2/catch_test_macros.hpp>

#include "GameHarness.h"
#include "ScriptedMoveProvider.h"

#include <romanian_whist/GameEngine.h>
#include <romanian_whist/IGameObserver.h>

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using namespace romanian_whist;
using namespace romanian_whist::test;

// requestStop() is exercised by nothing else in the suite: the golden games and
// the property games all run to completion, and the terminal's manual play
// check covers pacing rather than cancellation. A boundary-checked flag is
// exactly the kind of thing a tidy-up shifts by one trick without anything else
// noticing, so pin it here.

namespace
{
struct Tally : IGameObserver
{
    unsigned int roundsStarted = 0;
    unsigned int roundsScored = 0;
    unsigned int tricksWon = 0;
    unsigned int betsRequested = 0;
    unsigned int gameOver = 0;
    unsigned int gameStopped = 0;

    // Set to stop the game from inside a callback, which is the closest a
    // single-threaded test gets to a click arriving mid-game.
    GameEngine* stopAfterTrick = nullptr;
    unsigned int stopAfterTrickNumber = 0;

    // Stop on the last trick of the last round instead of on a fixed trick
    // number - the one boundary run() cannot catch, since there is no next
    // round for it to check at.
    bool stopOnFinalTrickOfGame = false;

    void onRoundStarted(const GameEngine&) override { roundsStarted++; }
    void onBetRequested(const GameEngine&, Seat) override { betsRequested++; }
    void onRoundScored(const GameEngine&) override { roundsScored++; }
    void onGameOver(const GameEngine&) override { gameOver++; }
    void onGameStopped(const GameEngine&) override { gameStopped++; }

    void onTrickWon(const GameEngine& engine, Seat, unsigned int trickNumber) override
    {
        tricksWon++;

        if(stopAfterTrick == nullptr)
            return;

        if(stopOnFinalTrickOfGame)
        {
            if(trickNumber == engine.getCurrentRoundTrickCount()
               && engine.getCurrentRoundIndex() + 1 == engine.getRoundCount())
                stopAfterTrick->requestStop();

            return;
        }

        if(trickNumber == stopAfterTrickNumber)
            stopAfterTrick->requestStop();
    }
};

// A 4-player S_818 game, so the very first round has eight tricks and there is
// room to stop partway through one.
//
// The setup rather than a started engine: start() is what fires onGameStarted(),
// so a test that wants to observe the start - or to requestStop() before the
// first deal - has to get its observers on in between.
GameSetup scriptedSetup(GameStructure structure = GameStructure::S_818)
{
    std::vector<std::unique_ptr<IMoveProvider>> providers;

    for(unsigned int i = 0 ; i < 4 ; i++)
        providers.push_back(std::make_unique<ScriptedMoveProvider>());

    return test::buildSetup(structure, std::move(providers), 7u);
}
}

TEST_CASE("requestStop() before run() stops the game having played nothing", "[cancellation]")
{
    const auto engine = std::make_unique<GameEngine>();
    Tally tally;
    engine->addObserver(&tally);

    engine->start(scriptedSetup());
    engine->requestStop();
    engine->run();

    REQUIRE(engine->getStatus() == GameStatus::Stopped);
    REQUIRE(tally.gameStopped == 1);
    REQUIRE(tally.gameOver == 0);

    // Not a single round dealt, and the schedule untouched.
    REQUIRE(tally.roundsStarted == 0);
    REQUIRE(tally.roundsScored == 0);
    REQUIRE(engine->getCurrentRoundIndex() == 0);
    REQUIRE(engine->getPhase() == GamePhase::NotStarted);
}

TEST_CASE("requestStop() mid-round lets the trick finish and stops before the next", "[cancellation]")
{
    const auto engine = std::make_unique<GameEngine>();
    Tally tally;
    tally.stopAfterTrick = engine.get();
    tally.stopAfterTrickNumber = 3;

    engine->addObserver(&tally);
    engine->start(scriptedSetup());
    engine->run();

    REQUIRE(engine->getStatus() == GameStatus::Stopped);
    REQUIRE(tally.gameStopped == 1);
    REQUIRE(tally.gameOver == 0);

    // The flag is read at the trick boundary, not mid-turn, so trick 3 is
    // played out in full - and trick 4 never starts.
    REQUIRE(tally.tricksWon == 3);
    REQUIRE(engine->getCurrentTrickNumber() == 3);

    // The round it stopped in is left unscored, and stays the current round.
    REQUIRE(tally.roundsStarted == 1);
    REQUIRE(tally.roundsScored == 0);
    REQUIRE(engine->getCurrentRoundIndex() == 0);

    // GameStatus::Stopped deliberately has no phase of its own: getStatus()
    // says the game is over, getPhase() says where in the round it stopped.
    REQUIRE(engine->getPhase() == GamePhase::Playing);

    // Nobody's turn any more.
    REQUIRE_FALSE(engine->getActiveSeat().has_value());
}

TEST_CASE("A stopped game cannot be run again", "[cancellation]")
{
    const auto engine = std::make_unique<GameEngine>();
    Tally tally;
    engine->addObserver(&tally);

    engine->start(scriptedSetup());
    engine->requestStop();
    engine->run();

    REQUIRE(engine->getStatus() == GameStatus::Stopped);

    // A stopped engine is not resumable, and neither entry point pretends
    // otherwise by quietly returning having done nothing.
    REQUIRE_THROWS_AS(engine->run(), std::logic_error);
    REQUIRE_THROWS_AS(engine->playRound(), std::logic_error);

    // And it is reported once, however many times it is asked.
    REQUIRE(tally.gameStopped == 1);
}

TEST_CASE("run() and playRound() need a game that has been started", "[cancellation]")
{
    const auto engine = std::make_unique<GameEngine>();

    // Never started: the whole hazard is a run() that silently returns having
    // played nothing, which is exactly what a client that forgets to start the
    // game would get.
    REQUIRE_THROWS_AS(engine->run(), std::logic_error);
    REQUIRE_THROWS_AS(engine->playRound(), std::logic_error);

    engine->start(scriptedSetup());
    REQUIRE_NOTHROW(engine->playRound());
}

TEST_CASE("A finished game cannot be run again", "[cancellation]")
{
    // S_181 with 4 players is 24 rounds; play it out and then ask for more.
    const auto engine = std::make_unique<GameEngine>();
    Tally tally;
    engine->addObserver(&tally);

    engine->start(scriptedSetup(GameStructure::S_181));
    engine->run();

    REQUIRE(engine->getStatus() == GameStatus::Finished);
    REQUIRE(engine->getPhase() == GamePhase::GameOver);
    REQUIRE(tally.gameOver == 1);
    REQUIRE(tally.gameStopped == 0);
    REQUIRE(tally.roundsScored == engine->getRoundCount());

    REQUIRE_THROWS_AS(engine->run(), std::logic_error);
    REQUIRE_THROWS_AS(engine->playRound(), std::logic_error);
}

TEST_CASE("A stop during a round's final trick leaves that round unscored", "[cancellation]")
{
    // The first S_818 round is eight tricks, so trick 8 is the last one - the
    // trick with no boundary after it.
    const auto engine = std::make_unique<GameEngine>();
    Tally tally;
    tally.stopAfterTrick = engine.get();
    tally.stopAfterTrickNumber = 8;

    engine->addObserver(&tally);
    engine->start(scriptedSetup());
    engine->run();

    REQUIRE(engine->getStatus() == GameStatus::Stopped);
    REQUIRE(tally.gameStopped == 1);
    REQUIRE(tally.gameOver == 0);

    // The round was played out in full and then abandoned. Without a stop check
    // after the trick loop this would fall straight through to scoring and
    // commit the very round the stop was meant to abandon.
    REQUIRE(tally.tricksWon == 8);
    REQUIRE(tally.roundsStarted == 1);
    REQUIRE(tally.roundsScored == 0);
    REQUIRE(engine->getCurrentRoundIndex() == 0);
    REQUIRE(engine->getPhase() == GamePhase::Playing);
}

TEST_CASE("A stop on the last trick of the last round stops rather than finishes", "[cancellation]")
{
    const auto engine = std::make_unique<GameEngine>();
    Tally tally;
    tally.stopAfterTrick = engine.get();
    tally.stopOnFinalTrickOfGame = true;

    engine->addObserver(&tally);
    engine->start(scriptedSetup(GameStructure::S_181));
    engine->run();

    // The stop wins. run()'s own boundary check cannot help, as no next round
    // exists to catch it; without the read after the last trick the game would
    // end Finished and never fire onGameStopped().
    REQUIRE(engine->getStatus() == GameStatus::Stopped);
    REQUIRE(tally.gameStopped == 1);
    REQUIRE(tally.gameOver == 0);

    // Every round but the last scored; the last one abandoned like any other.
    REQUIRE(tally.roundsScored == engine->getRoundCount() - 1);
    REQUIRE(engine->getCurrentRoundIndex() + 1 == engine->getRoundCount());
    REQUIRE(engine->getPhase() == GamePhase::Playing);
}

TEST_CASE("A stop requested after the last round has been scored is a no-op", "[cancellation]")
{
    // The boundary the flag is read at is the one before a round's work, and
    // after the final round's scoring there is none left. On any earlier round
    // the next playRound() catches this stop before the next deal; on the last
    // one there is no next deal. The status assertions below are the point: the
    // game is NOT yet Finished inside onRoundScored(), so what makes the stop a
    // no-op is the missing read rather than a status that has already gone
    // terminal. By onRoundComplete() it has.
    struct LateStopper : IGameObserver
    {
        GameEngine* engine = nullptr;
        bool stopOnScored = false;

        unsigned int gameOver = 0;
        unsigned int gameStopped = 0;
        unsigned int roundsScored = 0;

        // What the status actually was when the stop was asked for. The two
        // differ, and the difference is the whole reason this is a no-op for a
        // reason other than "the game had already ended".
        std::optional<GameStatus> statusWhenStopRequested;

        void onGameOver(const GameEngine&) override { gameOver++; }
        void onGameStopped(const GameEngine&) override { gameStopped++; }

        void onRoundScored(const GameEngine& e) override
        {
            roundsScored++;

            if(stopOnScored && e.getCurrentRoundIndex() + 1 == e.getRoundCount())
            {
                statusWhenStopRequested = e.getStatus();
                engine->requestStop();
            }
        }

        void onRoundComplete(const GameEngine& e) override
        {
            if(!stopOnScored && e.getStatus() == GameStatus::Finished)
            {
                statusWhenStopRequested = e.getStatus();
                engine->requestStop();
            }
        }
    };

    LateStopper stopper;
    GameStatus expectedStatusAtStop = GameStatus::InProgress;

    SECTION("from onRoundScored on the final round")
    {
        stopper.stopOnScored = true;

        // Still InProgress here: the round has been scored but not committed,
        // and completeCurrentRound() has not run. So this stop is NOT ignored
        // because the game had already ended - it is ignored because the last
        // read of the flag is already behind it.
        expectedStatusAtStop = GameStatus::InProgress;
    }

    SECTION("from onRoundComplete on the final round")
    {
        stopper.stopOnScored = false;

        // By here completeCurrentRound() has run and the game is Finished.
        expectedStatusAtStop = GameStatus::Finished;
    }

    const auto engine = std::make_unique<GameEngine>();
    stopper.engine = engine.get();

    engine->addObserver(&stopper);
    engine->start(scriptedSetup(GameStructure::S_181));
    engine->run();

    // Finished wins, and run() does not turn round and report a stop it can no
    // longer honour - onGameOver() has already told the observers the game was
    // over on its own terms.
    REQUIRE(engine->getStatus() == GameStatus::Finished);
    REQUIRE(stopper.gameOver == 1);
    REQUIRE(stopper.gameStopped == 0);

    // The stop really was asked for, and from the status the section expects.
    REQUIRE(stopper.statusWhenStopRequested == expectedStatusAtStop);

    // The whole schedule played, including the round the stop was raised in -
    // which is the same treatment an earlier round gets, since a stop raised
    // after a round is scored never un-scores it.
    REQUIRE(stopper.roundsScored == engine->getRoundCount());
    REQUIRE(engine->getPhase() == GamePhase::GameOver);

    // Terminal is terminal: the raised flag does not let the game be restarted
    // and then stopped, which would fire onGameStopped() after onGameOver().
    REQUIRE_THROWS_AS(engine->start(scriptedSetup(GameStructure::S_181)), std::logic_error);
    REQUIRE(stopper.gameStopped == 0);
}

TEST_CASE("A terminal game cannot be restarted through start()", "[cancellation]")
{
    SECTION("a stopped one")
    {
        const auto engine = std::make_unique<GameEngine>();
        Tally tally;
        engine->addObserver(&tally);

        engine->start(scriptedSetup());
        engine->requestStop();
        engine->run();

        REQUIRE(engine->getStatus() == GameStatus::Stopped);

        // The stop flag is never cleared, so a restarted engine would stop
        // again at once and fire onGameStopped() a second time, against its
        // "Fires once" contract.
        REQUIRE_THROWS_AS(engine->start(scriptedSetup()), std::logic_error);

        REQUIRE(engine->getStatus() == GameStatus::Stopped);
        REQUIRE(tally.gameStopped == 1);
    }

    SECTION("a finished one")
    {
        const auto engine = std::make_unique<GameEngine>();
        Tally tally;
        engine->addObserver(&tally);

        engine->start(scriptedSetup(GameStructure::S_181));
        engine->run();

        REQUIRE(engine->getStatus() == GameStatus::Finished);

        // start() adds seats and rounds but clears nothing, so a restart would play
        // on top of the finished game's seats, schedule and scores.
        REQUIRE_THROWS_AS(engine->start(scriptedSetup(GameStructure::S_181)), std::logic_error);

        REQUIRE(engine->getStatus() == GameStatus::Finished);
        REQUIRE(tally.gameOver == 1);
        REQUIRE(tally.roundsScored == engine->getRoundCount());
    }
}

TEST_CASE("playRound() reads the stop flag before it deals", "[cancellation]")
{
    // playRound() is a documented entry point and must honour a stop as run()
    // does; otherwise a client driving rounds itself would deal one more round
    // after requestStop() and have a human bid on a hand thrown away.
    const auto engine = std::make_unique<GameEngine>();
    Tally tally;
    engine->addObserver(&tally);

    engine->start(scriptedSetup());
    engine->requestStop();
    engine->playRound();

    REQUIRE(engine->getStatus() == GameStatus::Stopped);
    REQUIRE(tally.gameStopped == 1);
    REQUIRE(tally.gameOver == 0);

    // Nothing dealt, nobody asked to bid, the schedule untouched - the same
    // state the run() version of this test pins.
    REQUIRE(tally.roundsStarted == 0);
    REQUIRE(tally.betsRequested == 0);
    REQUIRE(tally.roundsScored == 0);
    REQUIRE(engine->getCurrentRoundIndex() == 0);
    REQUIRE(engine->getPhase() == GamePhase::NotStarted);
}

TEST_CASE("The trick number moves with the round index", "[cancellation]")
{
    // getCurrentTrickNumber() counts tricks within the round
    // getCurrentRoundIndex() names, so the two advance together; a stale number
    // would read, in an S_818 game, as "trick 8" over a round with one trick.
    struct Watcher : IGameObserver
    {
        GameEngine* engine = nullptr;
        bool stopOnFirstRoundScored = false;

        std::optional<unsigned int> trickNumberAtRoundComplete;
        std::optional<unsigned int> trickNumberAtStop;
        std::optional<unsigned int> trickCountAtStop;

        void onRoundScored(const GameEngine& e) override
        {
            if(stopOnFirstRoundScored && e.getCurrentRoundIndex() == 0)
                engine->requestStop();
        }

        void onRoundComplete(const GameEngine& e) override
        {
            if(!trickNumberAtRoundComplete.has_value())
                trickNumberAtRoundComplete = e.getCurrentTrickNumber();
        }

        void onGameStopped(const GameEngine& e) override
        {
            trickNumberAtStop = e.getCurrentTrickNumber();
            trickCountAtStop = e.getCurrentRoundTrickCount();
        }
    };

    Watcher watcher;

    SECTION("at onRoundComplete")
    {
        watcher.stopOnFirstRoundScored = false;
    }

    SECTION("and at onGameStopped for a stop honoured between rounds")
    {
        watcher.stopOnFirstRoundScored = true;
    }

    const auto engine = std::make_unique<GameEngine>();
    watcher.engine = engine.get();

    engine->addObserver(&watcher);
    engine->start(scriptedSetup());
    engine->run();

    // The first round's eight tricks are all played; the index then moves to
    // round 1, and the trick number goes back to 0 with it - there is no
    // in-flight trick at a round boundary for it to name.
    REQUIRE(watcher.trickNumberAtRoundComplete.has_value());
    REQUIRE(*watcher.trickNumberAtRoundComplete == 0);

    if(watcher.stopOnFirstRoundScored)
    {
        REQUIRE(engine->getStatus() == GameStatus::Stopped);
        REQUIRE(engine->getCurrentRoundIndex() == 1);

        REQUIRE(watcher.trickNumberAtStop.has_value());
        REQUIRE(*watcher.trickNumberAtStop == 0);

        // The number the stop reports has to be one the round it names could
        // actually reach. Round 1 of this 4-player S_818 game has eight tricks,
        // like round 0, so this is the weaker of the two checks - the == 0
        // above is what actually catches a stale trick number here. Kept
        // because it is the invariant that holds for every round, including the
        // 1-trick ones a stop can land between further down the schedule.
        REQUIRE(*watcher.trickNumberAtStop <= *watcher.trickCountAtStop);
    }
}

TEST_CASE("A stop raised during bidding is honoured before the next seat bids",
          "[cancellation]")
{
    // Bidding is a boundary in its own right: without one, a stop raised in
    // onRoundStarted() or an early onBetPlaced() would still collect bids from
    // the rest of the table for a hand about to be thrown away.
    struct Bidder : IGameObserver
    {
        GameEngine* engine = nullptr;

        // Which onBetPlaced to stop on, 1-based; 0 stops from onRoundStarted,
        // before anyone has been asked at all.
        unsigned int stopAfterBet = 0;

        unsigned int betsRequested = 0;
        unsigned int betsPlaced = 0;
        unsigned int bettingComplete = 0;
        unsigned int tricksStarted = 0;
        unsigned int roundsScored = 0;
        unsigned int gameOver = 0;
        unsigned int gameStopped = 0;

        void onRoundStarted(const GameEngine&) override
        {
            if(stopAfterBet == 0)
                engine->requestStop();
        }

        void onBetRequested(const GameEngine&, Seat) override { betsRequested++; }
        void onBettingComplete(const GameEngine&) override { bettingComplete++; }
        void onTrickStarted(const GameEngine&, unsigned int, Seat) override { tricksStarted++; }
        void onRoundScored(const GameEngine&) override { roundsScored++; }
        void onGameOver(const GameEngine&) override { gameOver++; }
        void onGameStopped(const GameEngine&) override { gameStopped++; }

        void onBetPlaced(const GameEngine&, Seat, unsigned int) override
        {
            betsPlaced++;

            if(betsPlaced == stopAfterBet)
                engine->requestStop();
        }
    };

    Bidder bidder;
    unsigned int expectedBetsRequested = 0;

    SECTION("raised in onRoundStarted, before anyone is asked")
    {
        bidder.stopAfterBet = 0;
        expectedBetsRequested = 0;
    }

    SECTION("raised in the first onBetPlaced, so three seats are never asked")
    {
        bidder.stopAfterBet = 1;
        expectedBetsRequested = 1;
    }

    SECTION("raised in the last onBetPlaced, with the table already round")
    {
        // No seat is spared here - the point is the phase and the unscored
        // round, and that the trick loop never starts on bets nobody will use.
        bidder.stopAfterBet = 4;
        expectedBetsRequested = 4;
    }

    const auto engine = std::make_unique<GameEngine>();
    bidder.engine = engine.get();

    engine->addObserver(&bidder);
    engine->start(scriptedSetup());
    engine->run();

    REQUIRE(engine->getStatus() == GameStatus::Stopped);
    REQUIRE(bidder.gameStopped == 1);
    REQUIRE(bidder.gameOver == 0);

    // The seats after the stop are never prompted, which is the whole point.
    REQUIRE(bidder.betsRequested == expectedBetsRequested);

    // Bidding never completed, so no trick was ever started on it, and the
    // round it stopped in is left unscored and still current.
    REQUIRE(bidder.bettingComplete == 0);
    REQUIRE(bidder.tricksStarted == 0);
    REQUIRE(bidder.roundsScored == 0);
    REQUIRE(engine->getCurrentRoundIndex() == 0);
    REQUIRE(engine->getCurrentTrickNumber() == 0);

    // Betting, not Playing: the phase is read before runBidding() hands over,
    // so a stop honoured anywhere in bidding says where it actually landed.
    REQUIRE(engine->getPhase() == GamePhase::Betting);

    // Nobody's turn any more, including when the stop landed between the
    // provider being asked and the next seat being reached.
    REQUIRE_FALSE(engine->getActiveSeat().has_value());
}
