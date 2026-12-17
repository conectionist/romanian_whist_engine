#include "Games.h"

#include <romanian_whist/AiMoveProvider.h>
#include <romanian_whist/GameEngine.h>
#include <romanian_whist/IGameObserver.h>
#include <romanian_whist/strategies/CyborgStrategy.h>
#include <romanian_whist/strategies/DuckingStrategy.h>
#include <romanian_whist/strategies/FirstCardStrategy.h>
#include <romanian_whist/strategies/LowRiskStrategy.h>
#include <romanian_whist/strategies/RandomCardStrategy.h>
#include <romanian_whist/strategies/ReckonerStrategy.h>

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace romanian_whist::check
{
namespace
{
// Fixed, so that nothing a caller sets changes the cards or the opponents.
constexpr std::uint64_t kDealBase = 0x5EED0001;
constexpr std::uint64_t kOpponentBase = 0x5EED0002;

enum class Kind
{
    Cyborg,
    LowRisk,
    Ducking,
    FirstCard,
    RandomCard,
    Reckoner
};

struct Opponent
{
    Kind kind = Kind::Cyborg;
    Level level = Level::Alpha;
};

std::string_view kindName(Kind kind)
{
    switch(kind)
    {
    case Kind::Cyborg:     return "Cyborg";
    case Kind::LowRisk:    return "LowRisk";
    case Kind::Ducking:    return "Ducking";
    case Kind::FirstCard:  return "FirstCard";
    case Kind::RandomCard: return "RandomCard";
    case Kind::Reckoner:   return "Reckoner";
    }

    return "";
}

// Who sits in the slot-th seat that is not the measured one. The kinds rotate with the game
// number, so a table of two sees all of them over the games.
Opponent opponentFor(Table table, unsigned int game, unsigned int slot, Level measured)
{
    const unsigned int turn = game + slot;

    switch(table)
    {
    case Table::Cyborgs: return { Kind::Cyborg, Level::Alpha };
    case Table::LowRisk: return { Kind::LowRisk, Level::Alpha };
    case Table::Ducking: return { Kind::Ducking, Level::Alpha };
    case Table::Beginners:
        return { turn % 2 == 0 ? Kind::FirstCard : Kind::RandomCard, Level::Alpha };
    case Table::Mixed:
    {
        constexpr std::array<Kind, 5> kinds{ Kind::Cyborg, Kind::LowRisk, Kind::Ducking,
                                             Kind::FirstCard, Kind::RandomCard };
        return { kinds[turn % kinds.size()], Level::Alpha };
    }
    case Table::Reckoners:
    {
        std::vector<Level> others;

        for(const Level level : kAllLevels)
        {
            if(level != measured)
                others.push_back(level);
        }

        return { Kind::Reckoner, others[turn % others.size()] };
    }
    }

    return {};
}

// Reads what the measured seat bid and took when each round is scored.
class BidTally : public IGameObserver
{
private:
    Seat seat;

public:
    unsigned int made = 0;
    unsigned int total = 0;

    explicit BidTally(Seat _seat) : seat(_seat) {}

    void onRoundScored(const GameEngine& engine) override
    {
        ++total;

        if(engine.getBet(seat).value_or(0) == engine.getTricksWon(seat))
            ++made;
    }
};

SeatSetup seatFor(const Opponent& opponent, const std::string& name, GameEngine& engine,
                  std::uint32_t seed)
{
    const auto wrap = [&](std::unique_ptr<IStrategy> strategy)
    {
        return SeatSetup{ name, std::make_unique<AiMoveProvider>(std::move(strategy)) };
    };

    switch(opponent.kind)
    {
    case Kind::Cyborg:     return makeCyborgSeat(name, engine);
    case Kind::LowRisk:    return wrap(std::make_unique<LowRiskStrategy>());
    case Kind::Ducking:    return wrap(std::make_unique<DuckingStrategy>());
    case Kind::FirstCard:  return wrap(std::make_unique<FirstCardStrategy>());
    case Kind::RandomCard: return wrap(std::make_unique<RandomCardStrategy>(seed));
    case Kind::Reckoner:   return makeReckonerSeat(name, engine, knobsFor(opponent.level), seed);
    }

    throw std::logic_error("unknown kind of opponent");
}

} // namespace

std::string_view tableKey(Table table)
{
    switch(table)
    {
    case Table::Cyborgs:   return "cyborg";
    case Table::LowRisk:   return "lowrisk";
    case Table::Ducking:   return "ducking";
    case Table::Beginners: return "beginners";
    case Table::Mixed:     return "mixed";
    case Table::Reckoners: return "reckoner";
    }

    return "";
}

std::string_view tableTitle(Table table)
{
    switch(table)
    {
    case Table::Cyborgs:   return "Cyborgs";
    case Table::LowRisk:   return "LowRisk";
    case Table::Ducking:   return "Ducking";
    case Table::Beginners: return "Beginners";
    case Table::Mixed:     return "Mixed";
    case Table::Reckoners: return "Reckoners";
    }

    return "";
}

std::optional<Table> tableFromKey(std::string_view key)
{
    for(const Table table : kAllTables)
    {
        if(tableKey(table) == key)
            return table;
    }

    return std::nullopt;
}

GameResult playGame(Table table, unsigned int players, Level level, unsigned int game,
                    std::uint64_t seed)
{
    const std::uint64_t tableIndex = static_cast<std::uint64_t>(table);
    const unsigned int measuredSeat = game % players;

    GameEngine engine;
    GameSetup setup;

    // The seat names carry the strategy's name because the Reckoner takes a seat called LowRisk
    // or Ducking for the strategy of that name.
    for(unsigned int seat = 0; seat < players; ++seat)
    {
        if(seat == measuredSeat)
        {
            const std::string name = "Reckoner-" + std::string(levelName(level)) + "-"
                                   + std::to_string(seat);
            setup.seats.push_back(
                makeReckonerSeat(name, engine, knobsFor(level),
                                 deriveSeed(seed, { tableIndex, players, game,
                                                    static_cast<std::uint64_t>(level) })));
            continue;
        }

        const unsigned int slot = seat < measuredSeat ? seat : seat - 1;
        const Opponent opponent = opponentFor(table, game, slot, level);
        std::string name(kindName(opponent.kind));

        if(opponent.kind == Kind::Reckoner)
            name += "-" + std::string(levelName(opponent.level));

        name += "-" + std::to_string(seat);

        setup.seats.push_back(seatFor(opponent, name, engine,
                                      deriveSeed(kOpponentBase,
                                                 { tableIndex, players, game, slot })));
    }

    setup.shuffleSeed = deriveSeed(kDealBase, { tableIndex, players, game });

    BidTally tally{ Seat{ measuredSeat } };
    engine.addObserver(&tally);
    engine.start(std::move(setup));
    engine.run();

    GameResult result;
    result.score = engine.getTotalScore(Seat{ measuredSeat });
    result.bidsMade = tally.made;
    result.bidsTotal = tally.total;

    const std::vector<Standing> standings = engine.getStandings();
    const auto winners = static_cast<unsigned int>(std::ranges::count_if(standings,
                                                                         [](const Standing& row)
    { return row.place == 1; }));

    for(const Standing& row : standings)
    {
        if(row.seat == Seat{ measuredSeat } && row.place == 1)
            result.wins60 = 60 / winners;
    }

    return result;
}

} // namespace romanian_whist::check
