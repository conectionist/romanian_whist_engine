#ifndef ROMANIAN_WHIST_DECK_H
#define ROMANIAN_WHIST_DECK_H

#include <romanian_whist/Card.h>

#include <cstddef>
#include <random>
#include <vector>

namespace romanian_whist
{
class Deck
{
private:
    std::vector<Card> deck;

public:
    using size_type = std::vector<Card>::size_type;
    using const_iterator = std::vector<Card>::const_iterator;

    void addCard(Card&& card);
    void shuffle(std::mt19937& generator);

    // Puts `front` first, in the order given, and leaves the rest behind it in
    // their current order. Throws std::invalid_argument for a card the deck
    // does not hold or one listed twice.
    void arrange(const std::vector<Card>& front);

    [[nodiscard]] bool contains(const Card& card) const;

    Card& operator[](size_type index);
    const Card& operator[](size_type index) const;

    [[nodiscard]] size_type size() const;
    [[nodiscard]] const_iterator begin() const;
    [[nodiscard]] const_iterator end() const;
};

} // namespace romanian_whist

#endif
