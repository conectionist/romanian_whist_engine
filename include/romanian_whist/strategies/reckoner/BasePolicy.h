#ifndef ROMANIAN_WHIST_BASE_POLICY_H
#define ROMANIAN_WHIST_BASE_POLICY_H

#include <romanian_whist/strategies/common/CardMask.h>
#include <romanian_whist/strategies/reckoner/Evaluator.h>

#include <array>
#include <optional>
#include <vector>

namespace romanian_whist::reckoner
{

inline constexpr float WASTE_BONUS = 0.4f;

enum class PlayIntent
{
    WantWin,
    WantLose
};

struct TrickState
{
    std::optional<Suit> leadSuit = std::nullopt;
    common::CardId bestCard = common::INVALID_CARD_ID;
    unsigned int bestHolder = 0;
    std::vector<unsigned int> playersYetToPlay;
};

class BasePolicy
{
public:
    static common::Mask legalCards(common::Mask hand, std::optional<Suit> leadSuit,
                                   std::optional<Suit> trumpSuit, const common::DeckProfile& profile);

    static common::CardId chooseCard(common::Mask hand,
                                     unsigned int seat,
                                     int target,
                                     unsigned int won,
                                     unsigned int remTricks,
                                     const TrickState& trick,
                                     const EvalContext& ctx);

    static bool safeFromLaterPlayers(common::CardId c,
                                     common::Mask unseen,
                                     const TrickState& trick,
                                     const EvalContext& ctx,
                                     const common::DeckProfile& profile);

    static float pLed(common::CardId c,
                      common::Mask unseen,
                      const EvalContext& ctx,
                      const common::DeckProfile& profile,
                      bool onlyLaterPlayers = false,
                      const std::vector<unsigned int>& targetPlayers = {});

    static float danger(common::CardId c, common::Mask unseen, const common::DeckProfile& profile);

    static common::CardId shed(common::Mask Lo, common::Mask hand, common::Mask unseen,
                               bool isFollowingSuitOrUnderTrumping,
                               std::optional<Suit> trumpSuit,
                               const common::DeckProfile& profile);

    static common::CardId keep(common::Mask Lo, common::Mask hand, common::Mask unseen,
                               bool isFollowingSuit,
                               std::optional<Suit> trumpSuit,
                               const common::DeckProfile& profile);

    static PlayIntent balanceDecide(common::CardId cW, common::CardId cL,
                                    common::Mask hand,
                                    unsigned int seat,
                                    int need,
                                    bool isFollowing,
                                    bool cWInSureW,
                                    const TrickState& trick,
                                    const EvalContext& ctx,
                                    const common::DeckProfile& profile);
};

} // namespace romanian_whist::reckoner

#endif
