#include "Measure.h"

#include "Jobs.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <utility>
#include <vector>

namespace romanian_whist::check
{
namespace
{
using Clock = std::chrono::steady_clock;

// Prints a line every ten seconds, and one when everything is done.
class Progress
{
private:
    std::string what;
    std::size_t total;
    const ProgressFunction& print;
    Clock::time_point start = Clock::now();
    Clock::time_point lastPrinted = Clock::now();

public:
    Progress(std::string _what, std::size_t _total, const ProgressFunction& _print)
        : what(std::move(_what)), total(_total), print(_print)
    {
    }

    void update(std::size_t done)
    {
        if(!print)
            return;

        const Clock::time_point now = Clock::now();

        if(done != total && now - lastPrinted < std::chrono::seconds(10))
            return;

        lastPrinted = now;
        const double elapsed = std::chrono::duration<double>(now - start).count();
        std::string line = what + ": " + std::to_string(done) + " of " + std::to_string(total)
                         + " done after " + durationText(elapsed);

        if(done != total)
            line += ", about "
                  + durationText(elapsed * static_cast<double>(total - done)
                                 / static_cast<double>(done))
                  + " to go";

        print(line);
    }
};

struct SituationJob
{
    ListResult* list = nullptr;
    const Situation* situation = nullptr;
    std::size_t index = 0;
    std::size_t levelIndex = 0;
    unsigned int tries = 0;
    std::uint64_t seed = 0;
};

ListResult emptyResult(const std::string& name, const SituationList& list, const Settings& settings,
                       std::size_t limit)
{
    ListResult result;
    result.name = name;
    result.fingerprint = list.fingerprint;

    for(const Situation& situation : list.situations)
    {
        if(limit != 0 && result.situations.size() == limit)
            break;

        SituationResult entry;
        entry.number = situation.number;
        entry.title = situation.title;
        entry.isBid = situation.isBid;

        for(const Choice& choice : situation.choices)
        {
            entry.choices.push_back(choice.text);
            entry.labels.push_back(choice.label);
        }

        entry.counts.assign(settings.levels.size(),
                            std::vector<unsigned int>(situation.choices.size(), 0));
        result.situations.push_back(entry);
    }

    return result;
}

void requireAtLeastOne(unsigned int value, const char* what)
{
    if(value == 0)
        throw std::runtime_error(std::string(what) + " must be at least 1");
}

} // namespace

std::string durationText(double seconds)
{
    const auto total = static_cast<long long>(std::llround(seconds));

    if(total >= 3600)
        return std::to_string(total / 3600) + " h " + std::to_string(total % 3600 / 60) + " min";

    if(total >= 60)
        return std::to_string(total / 60) + " min " + std::to_string(total % 60) + " s";

    return std::to_string(total) + " s";
}

Result measure(const RunOptions& options, const ProgressFunction& progress)
{
    Result result;
    result.build = options.build;
    result.settings = options.settings;
    Settings& settings = result.settings;

    requireAtLeastOne(settings.reviewedTries, "the tries for the reviewed situations");
    requireAtLeastOne(settings.randomTries, "the tries for the random situations");
    requireAtLeastOne(options.threads, "the number of threads");

    if(settings.levels.empty())
        throw std::runtime_error("there is no level to measure");

    if(options.situationsOnly)
    {
        settings.games = 0;
        settings.reckonerGames = 0;
        settings.tables.clear();
        settings.players.clear();
        settings.rules = {};
    }
    else
    {
        requireAtLeastOne(settings.games, "the number of games");
        requireAtLeastOne(settings.reckonerGames, "the number of games at the Reckoner table");

        if(settings.tables.empty() || settings.players.empty())
            throw std::runtime_error("there is no table or player count to play");
    }

    const SituationList reviewed = loadSituations(options.reviewedPath);
    const SituationList random = loadSituations(options.randomPath);
    result.reviewed = emptyResult("reviewed", reviewed, settings, options.situationLimit);
    result.random = emptyResult("random", random, settings, options.situationLimit);

    // The slowest levels first, so that no thread is left with one of them at the end.
    std::vector<SituationJob> situationJobs;

    for(std::size_t l = settings.levels.size(); l-- > 0;)
    {
        for(std::size_t i = 0; i < result.reviewed.situations.size(); ++i)
            situationJobs.push_back({ &result.reviewed, &reviewed.situations[i], i, l,
                                      settings.reviewedTries, hashParts(settings.seed, { 1 }) });

        for(std::size_t i = 0; i < result.random.situations.size(); ++i)
            situationJobs.push_back({ &result.random, &random.situations[i], i, l,
                                      settings.randomTries, hashParts(settings.seed, { 2 }) });
    }

    Progress situationProgress("situations", situationJobs.size(), progress);
    runJobs(situationJobs.size(), options.threads, [&](std::size_t i)
    {
        const SituationJob& job = situationJobs[i];
        job.list->situations[job.index].counts[job.levelIndex] =
            countChoices(*job.situation, settings.levels[job.levelIndex], job.tries, job.seed);
    }, [&](std::size_t done) { situationProgress.update(done); });

    if(options.situationsOnly)
        return result;

    for(const Table table : settings.tables)
    {
        for(const unsigned int players : settings.players)
        {
            for(const Level level : settings.levels)
            {
                ComboResult combo;
                combo.table = table;
                combo.players = players;
                combo.level = level;
                combo.scores.assign(settings.gamesFor(table), 0);
                result.games.push_back(combo);
            }
        }
    }

    std::vector<std::vector<GameResult>> played;

    for(const ComboResult& combo : result.games)
        played.emplace_back(combo.scores.size());

    struct GameJob
    {
        std::size_t combo;
        unsigned int game;
    };

    // The Reckoner table, the big tables and the slow levels first.
    std::vector<GameJob> gameJobs;
    const std::size_t levelCount = settings.levels.size();
    const std::size_t playerCount = settings.players.size();

    for(std::size_t t = settings.tables.size(); t-- > 0;)
    {
        for(std::size_t p = playerCount; p-- > 0;)
        {
            for(std::size_t l = levelCount; l-- > 0;)
            {
                const std::size_t combo = (t * playerCount + p) * levelCount + l;

                for(unsigned int g = 0; g < played[combo].size(); ++g)
                    gameJobs.push_back({ combo, g });
            }
        }
    }

    Progress gameProgress("games", gameJobs.size(), progress);
    runJobs(gameJobs.size(), options.threads, [&](std::size_t i)
    {
        const GameJob& job = gameJobs[i];
        const ComboResult& combo = result.games[job.combo];
        played[job.combo][job.game] = playGame(combo.table, combo.players, combo.level, job.game,
                                               settings.seed, settings.rules);
    }, [&](std::size_t done) { gameProgress.update(done); });

    for(std::size_t c = 0; c < result.games.size(); ++c)
    {
        ComboResult& combo = result.games[c];

        for(std::size_t g = 0; g < played[c].size(); ++g)
        {
            combo.scores[g] = played[c][g].score;
            combo.wins60 += played[c][g].wins60;
            combo.bidsMade += played[c][g].bidsMade;
            combo.bidsTotal += played[c][g].bidsTotal;
        }
    }

    return result;
}

} // namespace romanian_whist::check
