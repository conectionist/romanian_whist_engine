#ifndef ROMANIAN_WHIST_OWN_SEAT_H
#define ROMANIAN_WHIST_OWN_SEAT_H

#include <romanian_whist/Seat.h>

#include <optional>
#include <string>

namespace romanian_whist
{
class GameEngine;
}

namespace romanian_whist::detail
{
// The seat a strategy that watches the game sits in: `given`, or else the one named `playerName`.
// Throws std::logic_error when the table has no such seat, because the strategy would read another
// player's bids and cards as its own. `strategy` is "Cyborg" or "Reckoner", for the message.
Seat ownSeat(const GameEngine& engine, std::optional<Seat> given, const std::string& playerName,
             const std::string& strategy);

} // namespace romanian_whist::detail

#endif
