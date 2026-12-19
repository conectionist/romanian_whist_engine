#ifndef ROMANIAN_WHIST_CHOICE_LABELS_H
#define ROMANIAN_WHIST_CHOICE_LABELS_H

#include <cstddef>
#include <optional>
#include <random>
#include <span>
#include <vector>

namespace romanian_whist::reckoner
{

// From worst to best. The order matters: a label nobody has moves to the next better one.
enum class ChoiceLabel
{
    Wrong,
    ProbablyBad,
    Arguable,
    ReasonablyGood,
    Best,
    AlwaysRight
};

// What the simulated deals say about one bid, or about one card with the bid already made.
struct ChoiceEstimate
{
    float points;    // the Reckoner's own points, a streak bonus included, averaged by deal weight
    float value;     // points minus the opponents' share; it only decides between near equals
    float madeShare; // the share of the deals, by weight, in which the bid is made
    bool alwaysMade; // the bid is made in every deal with weight above 0, and there is one
    int bid;         // the bid the choice plays for; it sets the scale the points are read on
};

// Adds up what the simulated deals say about one choice, one deal after another.
class DealTally
{
public:
    // The deal's weight, the Reckoner's own points in it, those points less the opponents' share,
    // and whether the Reckoner makes its bid in it.
    void add(float weight, float own, float utility, bool madeBid);

    // With no weight there is no average, and the bid is not made in every deal.
    [[nodiscard]] ChoiceEstimate estimate(int bid) const;

private:
    float totalWeight = 0.0f;
    float ownSum = 0.0f;
    float utilitySum = 0.0f;
    float madeWeight = 0.0f;
    bool missedADeal = false;
};

// How often a level plays an arguable, a reasonably good or the best choice. They are weights, so
// they need not add up to 100.
struct LabelPercentages
{
    float arguable;
    float reasonablyGood;
    float best;
};

// One label for each choice. A streak is at stake when one more exact bid, or one more miss, would
// complete one. The margin is the number of points a choice may trail the best one and still be
// called best.
[[nodiscard]] std::vector<ChoiceLabel> labelChoices(std::span<const ChoiceEstimate> choices,
                                                    float margin, bool streakAtStake);

// The index of the choice to play, given the labels labelChoices() made for the same choices. A
// choice that is always right is always played. Otherwise a label is drawn by the percentages, and
// the best choice with it is played. A set of percentages that allows only the best choice draws
// no random number.
//
// Of the choices with the label, those within `margin` points of the most points compete on
// value. `baseChoice` is the index of the base policy's card, if any: it is kept unless the
// winner is ahead of it by `margin` or more.
[[nodiscard]] std::size_t pickChoice(std::span<const ChoiceEstimate> choices,
                                     std::span<const ChoiceLabel> labels,
                                     const LabelPercentages& percentages, float margin,
                                     std::optional<std::size_t> baseChoice, std::mt19937& rng);

} // namespace romanian_whist::reckoner

#endif
