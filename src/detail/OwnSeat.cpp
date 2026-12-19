#include <romanian_whist/detail/OwnSeat.h>

#include <romanian_whist/GameEngine.h>

#include <stdexcept>

namespace romanian_whist::detail
{
Seat ownSeat(const GameEngine& engine, std::optional<Seat> given, const std::string& playerName,
             const std::string& strategy)
{
    const std::string where = strategy + "Strategy::onGameStarted: ";
    const unsigned int seats = engine.getPlayerCount();

    if(given)
    {
        if(given->index < seats)
            return *given;

        throw std::logic_error(where + "setSeat() gave seat " + std::to_string(given->index)
                               + ", counted from 0, but this table has only "
                               + std::to_string(seats) + " seats.");
    }

    for(unsigned int i = 0; i < seats; ++i)
    {
        if(engine.getPlayers().at(i).getName() == playerName)
            return Seat{ i };
    }

    throw std::logic_error(where + "no seat at this table is named \"" + playerName
                           + "\", so this strategy cannot tell which bids and hand sizes are its"
                             " own. Build the seat with make"
                           + strategy
                           + "Seat(), whose name argument is the seat name, or call setSeat()"
                             " before GameEngine::start().");
}

} // namespace romanian_whist::detail
