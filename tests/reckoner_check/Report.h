#ifndef ROMANIAN_WHIST_RECKONER_CHECK_REPORT_H
#define ROMANIAN_WHIST_RECKONER_CHECK_REPORT_H

#include "Common.h"
#include "Games.h"
#include "Situations.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace romanian_whist::check
{
inline constexpr std::uint64_t kDefaultSeed = 2026;

// What the binary says about the build it came from.
struct BuildInfo
{
    std::string engineVersion;
    std::string commit;
    std::string compiler;
    std::string buildType;
    std::string os;

    bool operator==(const BuildInfo&) const = default;
};

// What was measured and how much of it. Two results are compared only when these agree, apart
// from the seed.
struct Settings
{
    unsigned int reviewedTries = 50;
    unsigned int randomTries = 10;
    unsigned int games = 250;
    unsigned int reckonerGames = 100;
    std::uint64_t seed = kDefaultSeed;
    std::vector<Level> levels{ kAllLevels.begin(), kAllLevels.end() };

    // Empty when only the situations were measured.
    std::vector<Table> tables{ kAllTables.begin(), kAllTables.end() };
    std::vector<unsigned int> players{ 2, 3, 4, 5, 6 };
    GameRules rules;

    bool operator==(const Settings&) const = default;

    // Games in one combination of this table.
    [[nodiscard]] unsigned int gamesFor(Table table) const;
};

// A situation as measured: what its choices are, how they were labelled, and how often each level
// made each of them. counts[l][c] belongs to Settings::levels[l] and choices[c].
struct SituationResult
{
    unsigned int number = 0;
    std::string title;
    bool isBid = false;
    std::vector<std::string> choices;
    std::vector<Label> labels;
    std::vector<std::vector<unsigned int>> counts;

    bool operator==(const SituationResult&) const = default;
};

struct ListResult
{
    std::string name; // reviewed or random
    std::string fingerprint;
    std::vector<SituationResult> situations;

    bool operator==(const ListResult&) const = default;
};

// One level at one table size, over all the games of one kind of table.
struct ComboResult
{
    Table table = Table::Cyborgs;
    unsigned int players = 2;
    Level level = Level::Alpha;
    std::vector<int> scores; // the measured seat's final score, game by game
    unsigned int wins60 = 0;
    unsigned int bidsMade = 0;
    unsigned int bidsTotal = 0;

    bool operator==(const ComboResult&) const = default;
};

struct Result
{
    BuildInfo build;
    Settings settings;
    ListResult reviewed;
    ListResult random;

    // In the order of Settings: tables, then player counts, then levels.
    std::vector<ComboResult> games;

    bool operator==(const Result&) const = default;
};

// The result file: line based, with a version line first. parseResult() throws
// std::runtime_error with the file name and line for anything it does not expect.
std::string writeResult(const Result& result);
Result parseResult(const std::string& text, const std::string& fileName);
Result loadResult(const std::string& path);

// What a level should reach, in percent. The first three labels have a limit, the others a share.
struct LevelTargets
{
    std::array<double, 3> limits{}; // clearly wrong, realistically wrong, probably bad
    std::array<double, 3> shares{}; // arguable, reasonably good, realistically best
};

LevelTargets targetsFor(Level level);

// The target of one situation whose choices carry `labels`, in percent per label.
std::array<double, kLabelCount> situationTarget(const std::vector<Label>& labels, Level level);

// The target of a list: the average over its situations.
std::array<double, kLabelCount> listTarget(const ListResult& list, Level level);

// The share of the choices of `levelIndex` with each label, in percent, averaged over the
// situations so that each counts the same.
std::array<double, kLabelCount> listShares(const ListResult& list, std::size_t levelIndex);

// The choice made most often, the first of them on a tie.
std::size_t mostFrequent(const std::vector<unsigned int>& counts);

// Half the sum of the differences between the shares of two counts: 0 for the same answers, 1 for
// answers with nothing in common.
double distance(const std::vector<unsigned int>& before, const std::vector<unsigned int>& after);

// Why two results cannot be compared, one reason each; empty when they can.
std::vector<std::string> incompatibilities(const Result& before, const Result& after);

// The change in the average points of a level from `before` to `after`, game for game, with the
// margin that a 99% interval leaves around it. It is about every table but the Reckoner table, or
// about that one alone.
struct PointsChange
{
    double mean = 0;
    double margin = 0; // infinite when there are too few games to say
    bool real = false;
};

PointsChange pointsChange(const Result& before, const Result& after, Level level,
                          bool reckonerTable = false);

// The text of the tables for one result, or for the last result against the others (in the order
// given: baseline, previous, now). `names` say where each came from. compare throws
// std::runtime_error when the results cannot be compared.
std::string reportOne(const Result& result, const std::string& name);
std::string reportCompare(const std::vector<Result>& results,
                          const std::vector<std::string>& names);

} // namespace romanian_whist::check

#endif
