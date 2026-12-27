#ifndef ROMANIAN_WHIST_CHOICE_LABELS_H
#define ROMANIAN_WHIST_CHOICE_LABELS_H

#include <cstddef>
#include <functional>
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

// The index of the choice to play: one that is always right, or the best with the label that the
// percentages draw. `baseChoice`, the base policy's card, is kept among near equals. One label at
// least must be arguable or better, as labelChoices() makes sure of when there is a choice.
[[nodiscard]] std::size_t pickChoice(std::span<const ChoiceEstimate> choices,
                                     std::span<const ChoiceLabel> labels,
                                     const LabelPercentages& percentages, float margin,
                                     std::optional<std::size_t> baseChoice, std::mt19937& rng);

// Calls `replay(i)` for each choice i that pickChoice() can play with these percentages and that
// `replayed` does not mark yet, and marks it. `replay` changes choices[i], which can put another
// choice ahead, so the choices are labelled again until none is left to replay.
void replayPlayable(std::span<const ChoiceEstimate> choices, std::vector<bool>& replayed,
                    const LabelPercentages& percentages, float margin, bool streakAtStake,
                    const std::function<void(std::size_t)>& replay);

} // namespace romanian_whist::reckoner

#endif
