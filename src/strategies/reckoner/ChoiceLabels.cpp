#include <romanian_whist/strategies/reckoner/ChoiceLabels.h>
#include <romanian_whist/Scoring.h>

#include <algorithm>

namespace romanian_whist::reckoner
{

namespace
{

// A choice made in under 2% of the deals is wrong when another one is made in at least 10%.
constexpr float WrongBelow = 0.02f;
constexpr float RivalAtLeast = 0.10f;

// A choice that makes the bid under 60% as often as the best one is bad however close its points.
// reckoner_check allows 40%: its labels come from far more deals, so they are more exact.
constexpr float LeastMadeRatio = 0.6f;

// The points a choice trails the best one by, as a share of what missing by one trick costs.
constexpr float ReasonablyGoodGap = 0.15f;
constexpr float ArguableGap = 0.40f;

// A miss by one trick loses the exact-bid bonus, the bid, and one point for the miss itself.
float missCost(int bid, bool streakAtStake)
{
    const int cost = ExactBidBonus + 1 + std::max(bid, 0) + (streakAtStake ? StreakBonus : 0);
    return static_cast<float>(cost);
}

// The label of a choice that is not the best one, by how far it is behind.
ChoiceLabel labelBehind(const ChoiceEstimate& choice, const ChoiceEstimate& best, float margin,
                        float scale)
{
    const float gap = best.points - choice.points;

    if(gap <= margin)
        return ChoiceLabel::Best;
    if(choice.madeShare < LeastMadeRatio * best.madeShare)
        return ChoiceLabel::ProbablyBad;
    if(gap / scale <= ReasonablyGoodGap)
        return ChoiceLabel::ReasonablyGood;
    if(gap / scale <= ArguableGap)
        return ChoiceLabel::Arguable;

    return ChoiceLabel::ProbablyBad;
}

ChoiceLabel drawLabel(std::span<const ChoiceLabel> labels, const LabelPercentages& percentages,
                      std::mt19937& rng)
{
    const auto has = [&](ChoiceLabel label)
    {
        return std::ranges::find(labels, label) != labels.end();
    };

    if(has(ChoiceLabel::AlwaysRight))
        return ChoiceLabel::AlwaysRight;

    const float arguable = std::max(percentages.arguable, 0.0f);
    const float good = std::max(percentages.reasonablyGood, 0.0f);
    const float best = std::max(percentages.best, 0.0f);

    ChoiceLabel wanted = ChoiceLabel::Best;
    if(arguable + good > 0.0f)
    {
        const float draw = std::uniform_real_distribution<float>(0.0f, arguable + good + best)(rng);
        if(draw < arguable)
            wanted = ChoiceLabel::Arguable;
        else if(draw < arguable + good)
            wanted = ChoiceLabel::ReasonablyGood;
    }

    for(int label = static_cast<int>(wanted); label <= static_cast<int>(ChoiceLabel::Best); ++label)
    {
        if(has(static_cast<ChoiceLabel>(label)))
            return static_cast<ChoiceLabel>(label);
    }

    return ChoiceLabel::Best;
}

// The worst label pickChoice() can play. A choice that is always right is always played; otherwise
// a label drawn that no choice has moves to the next better one, so every label above the worst one
// drawn can be played too.
ChoiceLabel worstLabelPlayed(std::span<const ChoiceLabel> labels,
                             const LabelPercentages& percentages)
{
    if(std::ranges::find(labels, ChoiceLabel::AlwaysRight) != labels.end())
        return ChoiceLabel::AlwaysRight;
    if(percentages.arguable > 0.0f)
        return ChoiceLabel::Arguable;
    if(percentages.reasonablyGood > 0.0f)
        return ChoiceLabel::ReasonablyGood;

    return ChoiceLabel::Best;
}

std::size_t bestWithLabel(std::span<const ChoiceEstimate> choices,
                          std::span<const ChoiceLabel> labels, ChoiceLabel label, float margin,
                          std::optional<std::size_t> baseChoice)
{
    std::optional<float> mostPoints;
    for(std::size_t i = 0; i < choices.size(); ++i)
    {
        if(labels[i] == label && (!mostPoints || choices[i].points > *mostPoints))
            mostPoints = choices[i].points;
    }

    if(!mostPoints)
        return 0;

    std::size_t winner = choices.size();
    for(std::size_t i = 0; i < choices.size(); ++i)
    {
        if(labels[i] == label && *mostPoints - choices[i].points <= margin
           && (winner == choices.size() || choices[i].value > choices[winner].value))
            winner = i;
    }

    // Rollout noise alone can put another card ahead by a hair, and the base policy's card is
    // the one the rest of the simulation assumed.
    if(baseChoice && labels[*baseChoice] == label
       && *mostPoints - choices[*baseChoice].points < margin
       && choices[winner].value - choices[*baseChoice].value < margin)
        winner = *baseChoice;

    return winner;
}

} // namespace

void DealTally::add(float weight, float own, float utility, bool madeBid)
{
    totalWeight += weight;
    ownSum += weight * own;
    utilitySum += weight * utility;

    if(madeBid)
        madeWeight += weight;
    else if(weight > 0.0f)
        missedADeal = true;
}

ChoiceEstimate DealTally::estimate(int bid) const
{
    if(totalWeight <= 0.0f)
        return { 0.0f, 0.0f, 0.0f, false, bid };

    return { ownSum / totalWeight, utilitySum / totalWeight, madeWeight / totalWeight, !missedADeal,
             bid };
}

std::vector<ChoiceLabel> labelChoices(std::span<const ChoiceEstimate> choices, float margin,
                                      bool streakAtStake)
{
    std::vector<ChoiceLabel> labels(choices.size(), ChoiceLabel::ProbablyBad);

    float mostMade = 0.0f;
    for(const ChoiceEstimate& choice : choices)
        mostMade = std::max(mostMade, choice.madeShare);

    // The best choice is the one with the most points of those that are not wrong. The choice made
    // most often is never wrong, so there is one.
    std::size_t best = choices.size();
    for(std::size_t i = 0; i < choices.size(); ++i)
    {
        if(choices[i].madeShare < WrongBelow && mostMade >= RivalAtLeast)
            labels[i] = ChoiceLabel::Wrong;
        else if(best == choices.size() || choices[i].points > choices[best].points)
            best = i;
    }

    if(best == choices.size())
        return labels;

    const float scale = missCost(choices[best].bid, streakAtStake);

    for(std::size_t i = 0; i < choices.size(); ++i)
    {
        if(choices[i].alwaysMade)
        {
            labels[i] = ChoiceLabel::AlwaysRight;
            continue;
        }

        if(labels[i] == ChoiceLabel::Wrong)
            continue;

        labels[i] = (i == best) ? ChoiceLabel::Best
                                : labelBehind(choices[i], choices[best], margin, scale);
    }

    return labels;
}

std::size_t pickChoice(std::span<const ChoiceEstimate> choices, std::span<const ChoiceLabel> labels,
                       const LabelPercentages& percentages, float margin,
                       std::optional<std::size_t> baseChoice, std::mt19937& rng)
{
    const ChoiceLabel label = drawLabel(labels, percentages, rng);

    return bestWithLabel(choices, labels, label, margin, baseChoice);
}

void replayPlayable(std::span<const ChoiceEstimate> choices, std::vector<bool>& replayed,
                    const LabelPercentages& percentages, float margin, bool streakAtStake,
                    const std::function<void(std::size_t)>& replay)
{
    bool replayedOne = true;
    while(replayedOne)
    {
        replayedOne = false;
        const std::vector<ChoiceLabel> labels = labelChoices(choices, margin, streakAtStake);
        const ChoiceLabel worst = worstLabelPlayed(labels, percentages);

        for(std::size_t i = 0; i < choices.size(); ++i)
        {
            if(!replayed[i] && labels[i] >= worst)
            {
                replay(i);
                replayed[i] = true;
                replayedOne = true;
            }
        }
    }
}

} // namespace romanian_whist::reckoner
