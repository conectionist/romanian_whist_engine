#ifndef ROMANIAN_WHIST_RECKONER_CHECK_GAMES_H
#define ROMANIAN_WHIST_RECKONER_CHECK_GAMES_H

#include "Common.h"

#include <romanian_whist/Scoreboard.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace romanian_whist::check
{
// Who fills the seats the measured level does not take.
enum class Table
{
    Cyborgs,
    LowRisk,
    Ducking,
    Beginners,
    Mixed,
    Reckoners
};

inline constexpr std::array<Table, 6> kAllTables{
    Table::Cyborgs, Table::LowRisk, Table::Ducking, Table::Beginners, Table::Mixed, Table::Reckoners
};

// The name in a result file, and the name in a report.
std::string_view tableKey(Table table);
std::string_view tableTitle(Table table);
std::optional<Table> tableFromKey(std::string_view key);

// How the games are played. The defaults are the engine's own, and what every result file written
// before these could be chosen was measured with.
struct GameRules
{
    GameStructure structure = GameStructure::S_181;
    bool foreheadOnes = false;

    bool operator==(const GameRules&) const = default;
};

// The name in a result file and on the command line: 181 or 818.
std::string_view structureKey(GameStructure structure);
std::optional<GameStructure> structureFromKey(std::string_view key);

// What one game gave the seat that was measured. A shared first place is 60 / k sixtieths of a
// win, which keeps the sum of many games exact.
struct GameResult
{
    int score = 0;
    unsigned int wins60 = 0;
    unsigned int bidsMade = 0;
    unsigned int bidsTotal = 0;
};

// Game number `game` at `players` seats, the measured level in seat game % players. The cards,
// the opponents and their seeds follow from the table, the player count and the game number
// alone, so every level and every version plays the same games. Not so at the Reckoner table: the
// opponents there are the other three levels, and they change when the Reckoner does. `seed` reaches
// only the measured Reckoner.
GameResult playGame(Table table, unsigned int players, Level level, unsigned int game,
                    std::uint64_t seed, const GameRules& rules = {});

} // namespace romanian_whist::check

#endif
