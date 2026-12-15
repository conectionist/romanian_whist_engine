#include <romanian_whist/Deck.h>

#include <romanian_whist/detail/RandomDraw.h>

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace romanian_whist
{
void Deck::addCard(Card&& card)
{
    deck.push_back(std::move(card));
}

void Deck::shuffle(std::mt19937& generator)
{
    if(deck.empty())
        return;

    for(size_type i = deck.size() - 1; i > 0; i--)
    {
        const size_type j = detail::uniformIndex(generator, static_cast<unsigned int>(i + 1));
        std::swap(deck[i], deck[j]);
    }
}

void Deck::arrange(const std::vector<Card>& front)
{
    std::vector<Card> arranged;
    arranged.reserve(deck.size());

    for(const Card& card : front)
    {
        if(!contains(card))
            throw std::invalid_argument("Deck::arrange: " + card.toString()
                                        + " is not in the deck");

        if(std::find(arranged.begin(), arranged.end(), card) != arranged.end())
            throw std::invalid_argument("Deck::arrange: " + card.toString() + " is listed twice");

        arranged.push_back(card);
    }

    for(const Card& card : deck)
    {
        if(std::find(front.begin(), front.end(), card) == front.end())
            arranged.push_back(card);
    }

    deck = std::move(arranged);
}

bool Deck::contains(const Card& card) const
{
    return std::find(deck.begin(), deck.end(), card) != deck.end();
}

Card& Deck::operator[](size_type index)
{
    return deck[index];
}

const Card& Deck::operator[](size_type index) const
{
    return deck[index];
}

Deck::size_type Deck::size() const
{
    return deck.size();
}

Deck::const_iterator Deck::begin() const
{
    return deck.begin();
}

Deck::const_iterator Deck::end() const
{
    return deck.end();
}

} // namespace romanian_whist
