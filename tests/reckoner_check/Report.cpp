#include "Report.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace romanian_whist::check
{
namespace
{
constexpr const char* kFormatName = "reckoner-check-result";
constexpr const char* kFormatVersion = "1";

// The 99% two-sided point of the normal distribution.
constexpr double kMarginZ = 2.5758293035489;

// A change counts as one when its most frequent choice differs and this share of the tries moved.
// The random situations are asked far fewer times, so luck alone moves more of their tries.
constexpr double kChangedReviewed = 0.25;
constexpr double kChangedRandom = 0.5;

constexpr std::size_t kLabelWidth = 20;

std::string hyphenated(Label label)
{
    std::string name(labelName(label));
    std::ranges::replace(name, ' ', '-');
    return name;
}

std::optional<Label> labelFromHyphenated(const std::string& text)
{
    std::string name = text;
    std::ranges::replace(name, '-', ' ');
    return labelFromName(name);
}

// ---- writing and reading a result file ------------------------------------------------------

std::string joined(const std::vector<std::string>& words, const std::string& separator = " ")
{
    std::string text;

    for(const std::string& word : words)
        text += (text.empty() ? "" : separator) + word;

    return text;
}

std::string lineOf(const std::string& key, const std::string& value)
{
    return value.empty() ? key + "\n" : key + " " + value + "\n";
}

class Reader
{
private:
    std::vector<std::string> lines;
    std::string file;
    std::size_t next = 0;

public:
    Reader(const std::string& text, std::string _file) : file(std::move(_file))
    {
        std::istringstream stream(text);
        std::string line;

        while(std::getline(stream, line))
        {
            if(!line.empty() && line.back() == '\r')
                line.pop_back();

            lines.push_back(line);
        }
    }

    [[noreturn]] void fail(const std::string& message) const
    {
        throw std::runtime_error(file + ":" + std::to_string(std::max<std::size_t>(next, 1)) + ": "
                                 + message);
    }

    [[nodiscard]] bool atEnd() const { return next >= lines.size(); }

    [[nodiscard]] bool peeks(const std::string& key) const
    {
        return !atEnd() && (lines[next] == key || lines[next].rfind(key + " ", 0) == 0);
    }

    // The rest of the next line after `key`, which it has to start with.
    std::string take(const std::string& key)
    {
        if(atEnd())
            fail("the file ends where '" + key + "' should be");

        if(!peeks(key))
            fail("expected '" + key + "'");

        const std::string& line = lines[next++];
        return line.size() > key.size() ? line.substr(key.size() + 1) : std::string();
    }

    std::vector<std::string> takeWords(const std::string& key) { return splitWords(take(key)); }

    std::uint64_t number(const std::string& text)
    {
        const std::optional<std::uint64_t> value = parseUnsigned(text);

        if(!value)
            fail("'" + text + "' is not a number");

        return *value;
    }

    unsigned int small(const std::string& text)
    {
        const std::uint64_t value = number(text);

        if(value > 100000000)
            fail("'" + text + "' is too large");

        return static_cast<unsigned int>(value);
    }

    unsigned int smallValue(const std::string& key) { return small(take(key)); }

    int signedNumber(const std::string& text)
    {
        int value = 0;
        const char* const end = text.data() + text.size();
        const auto [stop, error] = std::from_chars(text.data(), end, value);

        if(text.empty() || error != std::errc{} || stop != end)
            fail("'" + text + "' is not a number");

        return value;
    }
};

std::string countsLine(const std::string& name, const std::vector<unsigned int>& counts)
{
    std::string text = name;

    for(const unsigned int count : counts)
        text += " " + std::to_string(count);

    return text + "\n";
}

void writeList(std::string& out, const ListResult& list, const Settings& settings)
{
    out += "list " + list.name + " fingerprint " + list.fingerprint + " situations "
         + std::to_string(list.situations.size()) + "\n";

    for(const SituationResult& situation : list.situations)
    {
        out += "situation " + std::to_string(situation.number)
             + (situation.isBid ? " bid" : " card") + "\n";

        if(!situation.title.empty())
            out += lineOf("title", situation.title);

        out += lineOf("choices", joined(situation.choices));

        std::vector<std::string> labels;

        for(const Label label : situation.labels)
            labels.push_back(hyphenated(label));

        out += lineOf("labels", joined(labels));

        for(std::size_t l = 0; l < settings.levels.size(); ++l)
            out += countsLine(std::string(levelName(settings.levels[l])), situation.counts[l]);
    }
}

ListResult readList(Reader& reader, const std::string& name, const Settings& settings,
                    unsigned int tries)
{
    ListResult list;
    list.name = name;

    const std::vector<std::string> head = reader.takeWords("list");

    if(head.size() != 5 || head[0] != name || head[1] != "fingerprint" || head[3] != "situations")
        reader.fail("expected 'list " + name + " fingerprint <hex> situations <count>'");

    list.fingerprint = head[2];
    const unsigned int count = reader.small(head[4]);

    for(unsigned int i = 0; i < count; ++i)
    {
        SituationResult situation;
        const std::vector<std::string> start = reader.takeWords("situation");

        if(start.size() != 2 || (start[1] != "bid" && start[1] != "card"))
            reader.fail("expected 'situation <number> bid' or 'situation <number> card'");

        situation.number = reader.small(start[0]);
        situation.isBid = start[1] == "bid";

        if(reader.peeks("title"))
            situation.title = reader.take("title");

        situation.choices = reader.takeWords("choices");

        for(const std::string& word : reader.takeWords("labels"))
        {
            const std::optional<Label> label = labelFromHyphenated(word);

            if(!label)
                reader.fail("'" + word + "' is not a label");

            situation.labels.push_back(*label);
        }

        if(situation.labels.size() != situation.choices.size() || situation.choices.empty())
            reader.fail("a situation needs one label for each of its choices");

        for(const Level level : settings.levels)
        {
            const std::vector<std::string> words = reader.takeWords(std::string(levelName(level)));

            if(words.size() != situation.choices.size())
                reader.fail("expected a count for each of the "
                            + std::to_string(situation.choices.size()) + " choices");

            std::vector<unsigned int> counts;

            for(const std::string& word : words)
                counts.push_back(reader.small(word));

            if(std::accumulate(counts.begin(), counts.end(), 0u) != tries)
                reader.fail("the counts do not add up to the " + std::to_string(tries) + " tries");

            situation.counts.push_back(counts);
        }

        list.situations.push_back(situation);
    }

    return list;
}

// ---- targets and shares ---------------------------------------------------------------------

std::string fixed(double value, int decimals)
{
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%.*f", decimals, value);

    // A tiny negative that rounds to zero would print as -0.0.
    if(std::string(buffer).find_first_not_of("-0.") == std::string::npos)
        std::snprintf(buffer, sizeof buffer, "%.*f", decimals, 0.0);

    return buffer;
}

std::string withSign(double value, int decimals)
{
    const std::string text = fixed(value, decimals);
    return text.find_first_not_of("0.") == std::string::npos || text.front() == '-' ? text
                                                                                    : "+" + text;
}

// The tables pad their last column, which would leave spaces at the ends of lines.
std::string withoutTrailingSpaces(const std::string& text)
{
    std::istringstream lines(text);
    std::string line;
    std::string result;

    while(std::getline(lines, line))
    {
        const std::size_t last = line.find_last_not_of(' ');
        result += (last == std::string::npos ? std::string() : line.substr(0, last + 1)) + "\n";
    }

    return result;
}

std::string left(const std::string& text, std::size_t width)
{
    return text.size() >= width ? text : text + std::string(width - text.size(), ' ');
}

std::string right(const std::string& text, std::size_t width)
{
    return text.size() >= width ? text : std::string(width - text.size(), ' ') + text;
}

// A share too small for one decimal is still more than none, which is what a limit of 0 is about.
std::string shareText(double share)
{
    return share > 0 && share < 0.05 ? "<0.1" : fixed(share, 1);
}

bool overLimit(double share, double limit)
{
    return share > limit + 1e-9;
}

// ---- the games -------------------------------------------------------------------------------

// Which tables a figure is about. The opponents at the Reckoner table are the other levels, which
// change when the Reckoner does, so it is kept apart from the tables whose opponents stay the same.
enum class Tables
{
    SameOpponents,
    Reckoners,
    All
};

std::vector<const ComboResult*> combosOf(const Result& result, Level level, Tables tables)
{
    std::vector<const ComboResult*> combos;

    for(const ComboResult& combo : result.games)
    {
        const bool reckoners = combo.table == Table::Reckoners;

        if(combo.level == level
           && (tables == Tables::All || reckoners == (tables == Tables::Reckoners)))
            combos.push_back(&combo);
    }

    return combos;
}

double meanPoints(const ComboResult& combo)
{
    return std::accumulate(combo.scores.begin(), combo.scores.end(), 0.0)
         / static_cast<double>(combo.scores.size());
}

double wonPercent(const ComboResult& combo)
{
    return 100.0 * combo.wins60 / 60.0 / static_cast<double>(combo.scores.size());
}

double bidsMadePercent(const ComboResult& combo)
{
    return combo.bidsTotal == 0 ? 0.0 : 100.0 * combo.bidsMade / combo.bidsTotal;
}

using ComboMeasure = double (*)(const ComboResult&);

// Every combination counts the same, however many games it holds.
double average(const std::vector<const ComboResult*>& combos, ComboMeasure measure,
               const std::function<bool(const ComboResult&)>& keep = {})
{
    double sum = 0;
    std::size_t count = 0;

    for(const ComboResult* combo : combos)
    {
        if(keep && !keep(*combo))
            continue;

        sum += measure(*combo);
        ++count;
    }

    return count == 0 ? 0.0 : sum / static_cast<double>(count);
}

// Per combination: the mean of the game-by-game differences, and the variance of that mean.
struct PairedChange
{
    double mean = 0;
    double varianceOfMean = 0;
    bool enough = true;
};

PairedChange pairedChange(const ComboResult& before, const ComboResult& after)
{
    const std::size_t games = after.scores.size();
    PairedChange change;
    std::vector<double> differences;

    for(std::size_t g = 0; g < games; ++g)
        differences.push_back(static_cast<double>(after.scores[g]) - before.scores[g]);

    change.mean = std::accumulate(differences.begin(), differences.end(), 0.0)
                / static_cast<double>(games);

    if(games < 2)
    {
        change.enough = false;
        return change;
    }

    double squares = 0;

    for(const double difference : differences)
        squares += (difference - change.mean) * (difference - change.mean);

    change.varianceOfMean = squares / static_cast<double>(games - 1) / static_cast<double>(games);
    return change;
}

// The change in a per-combination measure, averaged over the combinations that `keep` selects.
double changeOf(const Result& before, const Result& after, Level level, Tables tables,
                ComboMeasure measure, const std::function<bool(const ComboResult&)>& keep = {})
{
    return average(combosOf(after, level, tables), measure, keep)
         - average(combosOf(before, level, tables), measure, keep);
}

} // namespace

unsigned int Settings::gamesFor(Table table) const
{
    return table == Table::Reckoners ? reckonerGames : games;
}

// ---- the result file -------------------------------------------------------------------------

std::string writeResult(const Result& result)
{
    const Settings& settings = result.settings;
    std::string out;

    out += lineOf(kFormatName, kFormatVersion);
    out += lineOf("engine-version", result.build.engineVersion);
    out += lineOf("commit", result.build.commit);
    out += lineOf("compiler", result.build.compiler);
    out += lineOf("build-type", result.build.buildType);
    out += lineOf("os", result.build.os);
    out += lineOf("seed", std::to_string(settings.seed));
    out += lineOf("reviewed-tries", std::to_string(settings.reviewedTries));
    out += lineOf("random-tries", std::to_string(settings.randomTries));
    out += lineOf("games", std::to_string(settings.games));
    out += lineOf("reckoner-games", std::to_string(settings.reckonerGames));
    out += lineOf("structure", std::string(structureKey(settings.rules.structure)));
    out += lineOf("forehead-ones", settings.rules.foreheadOnes ? "yes" : "no");

    std::vector<std::string> words;

    for(const Level level : settings.levels)
        words.emplace_back(levelName(level));

    out += lineOf("levels", joined(words));

    words.clear();

    for(const Table table : settings.tables)
        words.emplace_back(tableKey(table));

    out += lineOf("tables", joined(words));

    words.clear();

    for(const unsigned int players : settings.players)
        words.push_back(std::to_string(players));

    out += lineOf("players", joined(words));

    writeList(out, result.reviewed, settings);
    writeList(out, result.random, settings);

    out += lineOf("games-played", std::to_string(result.games.size()));

    for(const ComboResult& combo : result.games)
    {
        out += "game " + std::string(tableKey(combo.table)) + " " + std::to_string(combo.players)
             + " " + std::string(levelName(combo.level)) + " won60 " + std::to_string(combo.wins60)
             + " bids-made " + std::to_string(combo.bidsMade) + " bids-total "
             + std::to_string(combo.bidsTotal) + " games " + std::to_string(combo.scores.size())
             + "\n";

        std::string scores = "scores";

        for(const int score : combo.scores)
            scores += " " + std::to_string(score);

        out += scores + "\n";
    }

    out += "end\n";
    return out;
}

Result parseResult(const std::string& text, const std::string& fileName)
{
    Reader reader(text, fileName);
    Result result;
    Settings& settings = result.settings;

    if(reader.take(kFormatName) != kFormatVersion)
        reader.fail(std::string("this program reads format ") + kFormatVersion);

    result.build.engineVersion = reader.take("engine-version");
    result.build.commit = reader.take("commit");
    result.build.compiler = reader.take("compiler");
    result.build.buildType = reader.take("build-type");
    result.build.os = reader.take("os");
    settings.seed = reader.number(reader.take("seed"));
    settings.reviewedTries = reader.smallValue("reviewed-tries");
    settings.randomTries = reader.smallValue("random-tries");
    settings.games = reader.smallValue("games");
    settings.reckonerGames = reader.smallValue("reckoner-games");

    // Files written before these two lines existed were all 1-8-1 without Forehead one-card rounds.
    if(reader.peeks("structure"))
    {
        const std::string word = reader.take("structure");
        const std::optional<GameStructure> structure = structureFromKey(word);

        if(!structure)
            reader.fail("'" + word + "' is not a structure");

        settings.rules.structure = *structure;
    }

    if(reader.peeks("forehead-ones"))
    {
        const std::string word = reader.take("forehead-ones");

        if(word != "yes" && word != "no")
            reader.fail("forehead-ones is yes or no, not '" + word + "'");

        settings.rules.foreheadOnes = word == "yes";
    }

    settings.levels.clear();

    for(const std::string& word : reader.takeWords("levels"))
    {
        const std::optional<Level> level = levelFromName(word);

        if(!level)
            reader.fail("'" + word + "' is not a level");

        settings.levels.push_back(*level);
    }

    if(settings.levels.empty())
        reader.fail("no level was measured");

    settings.tables.clear();

    for(const std::string& word : reader.takeWords("tables"))
    {
        const std::optional<Table> table = tableFromKey(word);

        if(!table)
            reader.fail("'" + word + "' is not a table");

        settings.tables.push_back(*table);
    }

    settings.players.clear();

    for(const std::string& word : reader.takeWords("players"))
    {
        const unsigned int players = reader.small(word);

        if(players < 2 || players > 6)
            reader.fail("'" + word + "' is not a number of players");

        settings.players.push_back(players);
    }

    result.reviewed = readList(reader, "reviewed", settings, settings.reviewedTries);
    result.random = readList(reader, "random", settings, settings.randomTries);

    const unsigned int combos = reader.smallValue("games-played");

    if(combos != settings.tables.size() * settings.players.size() * settings.levels.size())
        reader.fail("the games are not one combination of table, players and level each");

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

                const std::vector<std::string> head = reader.takeWords("game");

                if(head.size() != 11 || head[0] != tableKey(table)
                   || head[1] != std::to_string(players) || head[2] != levelName(level)
                   || head[3] != "won60" || head[5] != "bids-made" || head[7] != "bids-total"
                   || head[9] != "games")
                    reader.fail("expected 'game " + std::string(tableKey(table)) + " "
                                + std::to_string(players) + " " + std::string(levelName(level))
                                + " won60 <n> bids-made <n> bids-total <n> games <n>'");

                combo.wins60 = reader.small(head[4]);
                combo.bidsMade = reader.small(head[6]);
                combo.bidsTotal = reader.small(head[8]);

                if(combo.bidsMade > combo.bidsTotal)
                    reader.fail("more bids made than bids");

                if(reader.small(head[10]) != settings.gamesFor(table))
                    reader.fail("expected " + std::to_string(settings.gamesFor(table)) + " games");

                const std::vector<std::string> scores = reader.takeWords("scores");

                if(scores.size() != settings.gamesFor(table))
                    reader.fail("expected " + std::to_string(settings.gamesFor(table)) + " scores");

                for(const std::string& word : scores)
                    combo.scores.push_back(reader.signedNumber(word));

                result.games.push_back(combo);
            }
        }
    }

    if(!reader.peeks("end"))
        reader.fail("expected 'end'");

    reader.take("end");

    if(!reader.atEnd())
        reader.fail("there is more after 'end'");

    return result;
}

Result loadResult(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);

    if(!file)
        throw std::runtime_error("cannot read " + path);

    const std::string text((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
    return parseResult(text, path);
}

// ---- targets ---------------------------------------------------------------------------------

LevelTargets targetsFor(Level level)
{
    switch(level)
    {
    case Level::Alpha: return { { 0, 0, 5 }, { 50, 30, 20 } };
    case Level::Beta:  return { { 0, 0, 1 }, { 34, 33, 33 } };
    case Level::Gamma: return { { 0, 0, 0 }, { 15, 25, 60 } };
    case Level::Delta: return { { 0, 0, 0 }, { 5, 10, 85 } };
    }

    return {};
}

std::array<double, kLabelCount> situationTarget(const std::vector<Label>& labels, Level level)
{
    std::array<bool, kLabelCount> present{};

    for(const Label label : labels)
        present[static_cast<std::size_t>(label)] = true;

    std::array<double, kLabelCount> target{};
    constexpr std::size_t clearlyCorrect = static_cast<std::size_t>(Label::ClearlyCorrect);

    if(present[clearlyCorrect])
    {
        target[clearlyCorrect] = 100;
        return target;
    }

    // The best label the situation has at all, for a share with nothing better to move to.
    std::size_t best = 0;

    for(std::size_t i = 0; i < clearlyCorrect; ++i)
    {
        if(present[i])
            best = i;
    }

    const LevelTargets targets = targetsFor(level);
    constexpr std::size_t firstShared = static_cast<std::size_t>(Label::Arguable);

    for(std::size_t i = 0; i < targets.shares.size(); ++i)
    {
        std::size_t destination = best;

        for(std::size_t candidate = firstShared + i; candidate < clearlyCorrect; ++candidate)
        {
            if(present[candidate])
            {
                destination = candidate;
                break;
            }
        }

        target[destination] += targets.shares[i];
    }

    return target;
}

std::array<double, kLabelCount> listTarget(const ListResult& list, Level level)
{
    std::array<double, kLabelCount> sum{};

    for(const SituationResult& situation : list.situations)
    {
        const std::array<double, kLabelCount> target = situationTarget(situation.labels, level);

        for(std::size_t i = 0; i < kLabelCount; ++i)
            sum[i] += target[i];
    }

    for(double& value : sum)
        value /= static_cast<double>(list.situations.size());

    return sum;
}

std::array<double, kLabelCount> listShares(const ListResult& list, std::size_t levelIndex)
{
    std::array<double, kLabelCount> sum{};

    for(const SituationResult& situation : list.situations)
    {
        const std::vector<unsigned int>& counts = situation.counts.at(levelIndex);
        const double tries = std::accumulate(counts.begin(), counts.end(), 0.0);

        for(std::size_t c = 0; c < counts.size(); ++c)
            sum[static_cast<std::size_t>(situation.labels[c])] += 100.0 * counts[c] / tries;
    }

    for(double& value : sum)
        value /= static_cast<double>(list.situations.size());

    return sum;
}

std::size_t mostFrequent(const std::vector<unsigned int>& counts)
{
    return static_cast<std::size_t>(std::ranges::max_element(counts) - counts.begin());
}

double distance(const std::vector<unsigned int>& before, const std::vector<unsigned int>& after)
{
    const double beforeTotal = std::accumulate(before.begin(), before.end(), 0.0);
    const double afterTotal = std::accumulate(after.begin(), after.end(), 0.0);
    double sum = 0;

    for(std::size_t i = 0; i < before.size(); ++i)
        sum += std::abs(before[i] / beforeTotal - after[i] / afterTotal);

    return sum / 2;
}

// ---- comparing -------------------------------------------------------------------------------

std::vector<std::string> incompatibilities(const Result& before, const Result& after)
{
    std::vector<std::string> reasons;
    const Settings& a = before.settings;
    const Settings& b = after.settings;

    const auto differs = [&](const std::string& what, const std::string& x, const std::string& y)
    {
        reasons.push_back(what + " differ (" + x + " and " + y + ")");
    };

    const auto numbers = [&](const std::string& what, unsigned int x, unsigned int y)
    {
        if(x != y)
            differs(what, std::to_string(x), std::to_string(y));
    };

    numbers("the tries for the reviewed situations", a.reviewedTries, b.reviewedTries);
    numbers("the tries for the random situations", a.randomTries, b.randomTries);
    numbers("the games per combination", a.games, b.games);
    numbers("the games per combination at the Reckoner table", a.reckonerGames, b.reckonerGames);

    if(a.rules.structure != b.rules.structure)
        differs("the structures", std::string(structureKey(a.rules.structure)),
                std::string(structureKey(b.rules.structure)));

    if(a.rules.foreheadOnes != b.rules.foreheadOnes)
        differs("the Forehead one-card rounds", a.rules.foreheadOnes ? "on" : "off",
                b.rules.foreheadOnes ? "on" : "off");

    const auto names = [](const auto& items, auto name)
    {
        std::vector<std::string> words;

        for(const auto& item : items)
            words.push_back(name(item));

        return words.empty() ? std::string("none") : joined(words);
    };

    const auto levelText = [](Level level)
    {
        return std::string(levelName(level));
    };
    const auto tableText = [](Table table)
    {
        return std::string(tableKey(table));
    };
    const auto playersText = [](unsigned int players)
    {
        return std::to_string(players);
    };

    if(a.levels != b.levels)
        differs("the levels", names(a.levels, levelText), names(b.levels, levelText));

    if(a.tables != b.tables)
        differs("the tables", names(a.tables, tableText), names(b.tables, tableText));

    if(a.players != b.players)
        differs("the player counts", names(a.players, playersText), names(b.players, playersText));

    const auto list = [&](const std::string& what, const ListResult& x, const ListResult& y)
    {
        if(x.fingerprint != y.fingerprint)
            differs("the " + what + " situation files", x.fingerprint, y.fingerprint);
        else if(x.situations.size() != y.situations.size())
            differs("the number of " + what + " situations", std::to_string(x.situations.size()),
                    std::to_string(y.situations.size()));
        else
        {
            for(std::size_t i = 0; i < x.situations.size(); ++i)
            {
                const SituationResult& s = x.situations[i];
                const SituationResult& t = y.situations[i];

                if(s.number != t.number || s.choices != t.choices || s.labels != t.labels)
                {
                    reasons.push_back("the " + what + " situation " + std::to_string(s.number)
                                      + " is not the same in both");
                    break;
                }
            }
        }
    };

    list("reviewed", before.reviewed, after.reviewed);
    list("random", before.random, after.random);

    if(before.build.compiler != after.build.compiler)
        differs("the compilers", before.build.compiler, after.build.compiler);

    if(before.build.os != after.build.os)
        differs("the operating systems", before.build.os, after.build.os);

    return reasons;
}

PointsChange pointsChange(const Result& before, const Result& after, Level level,
                          bool reckonerTable)
{
    const Tables tables = reckonerTable ? Tables::Reckoners : Tables::SameOpponents;
    const std::vector<const ComboResult*> was = combosOf(before, level, tables);
    const std::vector<const ComboResult*> now = combosOf(after, level, tables);
    PointsChange change;

    if(was.empty() || was.size() != now.size())
        return change;

    double sumOfMeans = 0;
    double sumOfVariances = 0;
    bool enough = true;

    for(std::size_t i = 0; i < was.size(); ++i)
    {
        const PairedChange paired = pairedChange(*was[i], *now[i]);
        sumOfMeans += paired.mean;
        sumOfVariances += paired.varianceOfMean;
        enough = enough && paired.enough;
    }

    // The mean of independent means: its variance is the sum of theirs over the count squared.
    const double count = static_cast<double>(was.size());
    change.mean = sumOfMeans / count;
    change.margin = enough ? kMarginZ * std::sqrt(sumOfVariances) / count
                           : std::numeric_limits<double>::infinity();
    change.real = std::abs(change.mean) > change.margin;
    return change;
}

// ---- the text --------------------------------------------------------------------------------

namespace
{
std::string describe(const Result& result)
{
    const Settings& settings = result.settings;
    std::string text;

    text += "  engine " + result.build.engineVersion + ", commit " + result.build.commit + ", "
          + result.build.compiler + ", " + result.build.buildType + " build, " + result.build.os
          + "\n";
    text += "  seed " + std::to_string(settings.seed)
          + "; tries per situation: " + std::to_string(settings.reviewedTries) + " reviewed, "
          + std::to_string(settings.randomTries) + " random\n";

    if(settings.tables.empty())
        text += "  games: not measured\n";
    else
    {
        text += "  games per combination: " + std::to_string(settings.games) + ", and "
              + std::to_string(settings.reckonerGames) + " at the Reckoner table; "
              + (settings.rules.structure == GameStructure::S_818 ? "8-1-8" : "1-8-1")
              + (settings.rules.foreheadOnes ? ", every one-card round Forehead" : "") + "\n";
    }

    text += "  situation files: reviewed " + result.reviewed.fingerprint + " ("
          + std::to_string(result.reviewed.situations.size()) + "), random "
          + result.random.fingerprint + " (" + std::to_string(result.random.situations.size())
          + ")\n";
    return text;
}

constexpr std::array<Label, kLabelCount> kLabelRows{
    Label::ClearlyWrong,   Label::RealisticallyWrong, Label::ProbablyBad,    Label::Arguable,
    Label::ReasonablyGood, Label::RealisticallyBest,  Label::ClearlyCorrect,
};

std::string targetText(std::size_t row, Level level, const std::array<double, kLabelCount>& target)
{
    if(row < 3)
        return "max " + fixed(targetsFor(level).limits[row], 0);

    return fixed(target[row], 1);
}

std::string verdictText(std::size_t row, Level level, double share)
{
    if(row >= 3)
        return "";

    return overLimit(share, targetsFor(level).limits[row]) ? "TOO MANY" : "OK";
}

std::string sectionTitle(const ListResult& list, unsigned int tries)
{
    std::string name = list.name == "reviewed" ? "Reviewed situations" : "Random situations";
    return name + " (" + std::to_string(list.situations.size()) + " situations, "
         + std::to_string(tries) + " tries each)\n";
}

constexpr const char* kShareHelp =
    "Share of each level's choices with each label, in percent, every situation counting the\n"
    "same. The first three labels have a limit (max): OK means the level stays within it. The\n"
    "target of the others is what the level should reach.\n";

std::string situationTable(const Result& result, const ListResult& list)
{
    const Settings& settings = result.settings;
    std::string out;

    out += left("", kLabelWidth);

    for(const Level level : settings.levels)
        out += " " + left(std::string(levelName(level)), 21);

    out += "\n" + left("label", kLabelWidth);

    for(std::size_t l = 0; l < settings.levels.size(); ++l)
        out += " " + right("share", 5) + " " + right("target", 6) + " " + left("verdict", 8);

    out += "\n";

    std::vector<std::array<double, kLabelCount>> shares;
    std::vector<std::array<double, kLabelCount>> targets;

    for(std::size_t l = 0; l < settings.levels.size(); ++l)
    {
        shares.push_back(listShares(list, l));
        targets.push_back(listTarget(list, settings.levels[l]));
    }

    for(std::size_t row = 0; row < kLabelCount; ++row)
    {
        out += left(std::string(labelName(kLabelRows[row])), kLabelWidth);

        for(std::size_t l = 0; l < settings.levels.size(); ++l)
        {
            const Level level = settings.levels[l];
            out += " " + right(shareText(shares[l][row]), 5) + " "
                 + right(targetText(row, level, targets[l]), 6) + " "
                 + left(verdictText(row, level, shares[l][row]), 8);
        }

        out += "\n";
    }

    return out;
}

std::string pointsTables(const Result& result)
{
    const Settings& settings = result.settings;
    std::string out;

    out += "Average points per game, by kind of table. Every combination of table and players\n"
           "counts the same.\n";
    out += left("level", 8);

    for(const Table table : settings.tables)
        out += right(std::string(tableTitle(table)), 11);

    out += "\n";

    for(const Level level : settings.levels)
    {
        out += left(std::string(levelName(level)), 8);

        for(const Table table : settings.tables)
            out += right(fixed(average(combosOf(result, level, Tables::All), meanPoints,
                                       [&](const ComboResult& c) { return c.table == table; }),
                               2),
                         11);

        out += "\n";
    }

    out += "\nAverage points per game, by number of players, without the Reckoner table.\n"
         + left("level", 8);

    for(const unsigned int players : settings.players)
        out += right(std::to_string(players) + " players", 11);

    out += "\n";

    for(const Level level : settings.levels)
    {
        out += left(std::string(levelName(level)), 8);

        for(const unsigned int players : settings.players)
            out += right(fixed(average(combosOf(result, level, Tables::SameOpponents), meanPoints,
                                       [&](const ComboResult& c) { return c.players == players; }),
                               2),
                         11);

        out += "\n";
    }

    out += "\nAll games except the Reckoner table, whose opponents change when the Reckoner does.\n"
         + left("level", 8) + right("points", 10) + right("games won %", 14)
         + right("bids made %", 14) + "\n";

    for(const Level level : settings.levels)
    {
        const std::vector<const ComboResult*> combos = combosOf(result, level,
                                                                Tables::SameOpponents);
        out += left(std::string(levelName(level)), 8)
             + right(fixed(average(combos, meanPoints), 2), 10)
             + right(fixed(average(combos, wonPercent), 1), 14)
             + right(fixed(average(combos, bidsMadePercent), 1), 14) + "\n";
    }

    return out;
}

std::string gamesSection(const Result& result)
{
    if(result.settings.tables.empty())
        return "Games were not measured in this result.\n";

    return pointsTables(result);
}

std::string choiceText(const SituationResult& situation, std::size_t choice)
{
    return std::string(situation.isBid ? "bid " : "card ") + situation.choices[choice] + " ("
         + std::string(labelName(situation.labels[choice])) + ")";
}

struct SituationChange
{
    std::size_t situation = 0;
    std::size_t from = 0;
    std::size_t to = 0;
};

std::vector<SituationChange> changedSituations(const ListResult& before, const ListResult& after,
                                               std::size_t levelIndex, double needed)
{
    std::vector<SituationChange> changes;

    for(std::size_t i = 0; i < before.situations.size(); ++i)
    {
        const std::vector<unsigned int>& was = before.situations[i].counts[levelIndex];
        const std::vector<unsigned int>& now = after.situations[i].counts[levelIndex];
        const std::size_t from = mostFrequent(was);
        const std::size_t to = mostFrequent(now);

        if(from != to && distance(was, now) >= needed)
            changes.push_back({ i, from, to });
    }

    return changes;
}

std::string changeSummary(const Settings& settings, const ListResult& was, const ListResult& now,
                          bool reviewed)
{
    std::string out;
    std::string details;

    out += left("level", 8) + right("changed", 9) + right("better", 9) + right("worse", 9)
         + right("same label", 12) + "\n";

    for(std::size_t l = 0; l < settings.levels.size(); ++l)
    {
        unsigned int better = 0;
        unsigned int worse = 0;
        unsigned int same = 0;
        const std::vector<SituationChange> changes =
            changedSituations(was, now, l, reviewed ? kChangedReviewed : kChangedRandom);

        for(const SituationChange& change : changes)
        {
            const SituationResult& situation = now.situations[change.situation];
            const Label from = situation.labels[change.from];
            const Label to = situation.labels[change.to];

            if(to > from)
                ++better;
            else if(to < from)
                ++worse;
            else
                ++same;

            details += std::to_string(situation.number) + " "
                     + (situation.title.empty() ? "" : situation.title) + ": "
                     + std::string(levelName(settings.levels[l])) + " "
                     + choiceText(situation, change.from) + ", now " + situation.choices[change.to]
                     + " (" + std::string(labelName(to)) + ")\n";
        }

        out += left(std::string(levelName(settings.levels[l])), 8)
             + right(std::to_string(changes.size()), 9) + right(std::to_string(better), 9)
             + right(std::to_string(worse), 9) + right(std::to_string(same), 12) + "\n";
    }

    if(reviewed)
        out += details.empty() ? "No situation changed.\n" : "\n" + details;

    return out;
}

std::vector<std::string> rolesFor(std::size_t count)
{
    if(count == 2)
        return { "before", "now" };

    return { "baseline", "previous", "now" };
}

std::string situationCompareTable(const std::vector<Result>& results,
                                  const ListResult Result::* list, std::size_t levelIndex,
                                  const std::vector<std::string>& roles)
{
    const Result& last = results.back();
    const Level level = last.settings.levels[levelIndex];
    std::string out;

    out += std::string(levelName(level)) + "\n" + left("label", kLabelWidth);

    for(const std::string& role : roles)
        out += " " + right(role, 8);

    out += " " + right("target", 6) + " verdict now\n";

    std::vector<std::array<double, kLabelCount>> shares;

    for(const Result& result : results)
        shares.push_back(listShares(result.*list, levelIndex));

    const std::array<double, kLabelCount> target = listTarget(last.*list, level);

    for(std::size_t row = 0; row < kLabelCount; ++row)
    {
        out += left(std::string(labelName(kLabelRows[row])), kLabelWidth);

        for(const auto& share : shares)
            out += " " + right(shareText(share[row]), 8);

        out += " " + right(targetText(row, level, target), 6) + " "
             + left(verdictText(row, level, shares.back()[row]), 8) + "\n";
    }

    return out;
}

std::string gamesCompare(const Result& before, const Result& after, const std::string& role)
{
    const Settings& settings = after.settings;
    std::string out;

    const auto row = [&](Level level, bool reckonerTable)
    {
        const Tables tables = reckonerTable ? Tables::Reckoners : Tables::SameOpponents;
        const PointsChange change = pointsChange(before, after, level, reckonerTable);

        std::string verdict;

        if(!reckonerTable && change.mean == 0.0 && change.margin == 0.0)
            verdict = "  no change";
        else if(!reckonerTable)
            verdict = change.real ? "  real" : "  could be luck";

        return left(std::string(levelName(level)), 8)
             + right(fixed(average(combosOf(before, level, tables), meanPoints), 2), 9)
             + right(fixed(average(combosOf(after, level, tables), meanPoints), 2), 9)
             + right(withSign(change.mean, 2), 9)
             + right(std::isfinite(change.margin) ? fixed(change.margin, 2) : "n/a", 9) + verdict
             + "\n";
    };

    const std::string head = left("level", 8) + right("before", 9) + right("now", 9)
                           + right("change", 9) + right("margin", 9);

    out += "Games, now against " + role
         + ", without the Reckoner table. Both played the same games, so each\n"
           "game is compared with itself. 'real' means the change is larger than its margin: luck\n"
           "alone does that less than once in 100 comparisons.\n"
         + head + "  verdict\n";

    for(const Level level : settings.levels)
        out += row(level, false);

    if(std::ranges::find(settings.tables, Table::Reckoners) != settings.tables.end())
    {
        out +=
            "\nThe Reckoner table. The opponents are the other levels, and they change when the\n"
            "Reckoner does, so a change here may be theirs. It has no verdict.\n"
            + head + "\n";

        for(const Level level : settings.levels)
            out += row(level, true);
    }

    out += "\nChange in average points, by kind of table (no verdict).\n" + left("level", 8);

    for(const Table table : settings.tables)
        out += right(std::string(tableTitle(table)), 11);

    out += "\n";

    for(const Level level : settings.levels)
    {
        out += left(std::string(levelName(level)), 8);

        for(const Table table : settings.tables)
            out += right(withSign(changeOf(before, after, level, Tables::All, meanPoints,
                                           [&](const ComboResult& c) { return c.table == table; }),
                                  2),
                         11);

        out += "\n";
    }

    out +=
        "\nChange in average points, by number of players, without the Reckoner table (no verdict).\n"
        + left("level", 8);

    for(const unsigned int players : settings.players)
        out += right(std::to_string(players) + " players", 11);

    out += "\n";

    for(const Level level : settings.levels)
    {
        out += left(std::string(levelName(level)), 8);

        for(const unsigned int players : settings.players)
            out += right(withSign(changeOf(before, after, level, Tables::SameOpponents, meanPoints,
                                           [&](const ComboResult& c)
            { return c.players == players; }),
                                  2),
                         11);

        out += "\n";
    }

    out += "\nGames won and bids made, in percent, without the Reckoner table (no verdict).\n"
         + left("level", 8) + right("won before", 12) + right("now", 8) + right("change", 9)
         + right("bids before", 13) + right("now", 8) + right("change", 9) + "\n";

    for(const Level level : settings.levels)
    {
        const std::vector<const ComboResult*> was = combosOf(before, level, Tables::SameOpponents);
        const std::vector<const ComboResult*> now = combosOf(after, level, Tables::SameOpponents);
        out += left(std::string(levelName(level)), 8)
             + right(fixed(average(was, wonPercent), 1), 12)
             + right(fixed(average(now, wonPercent), 1), 8)
             + right(withSign(average(now, wonPercent) - average(was, wonPercent), 1), 9)
             + right(fixed(average(was, bidsMadePercent), 1), 13)
             + right(fixed(average(now, bidsMadePercent), 1), 8)
             + right(withSign(average(now, bidsMadePercent) - average(was, bidsMadePercent), 1), 9)
             + "\n";
    }

    return out;
}

} // namespace

std::string reportOne(const Result& result, const std::string& name)
{
    std::string out = "Reckoner check: " + name + "\n" + describe(result) + "\n";

    out += sectionTitle(result.reviewed, result.settings.reviewedTries) + kShareHelp
         + situationTable(result, result.reviewed) + "\n";
    out += sectionTitle(result.random, result.settings.randomTries) + kShareHelp
         + situationTable(result, result.random) + "\n";
    out += gamesSection(result);
    return withoutTrailingSpaces(out);
}

std::string reportCompare(const std::vector<Result>& results, const std::vector<std::string>& names)
{
    if(results.size() < 2 || results.size() > 3 || results.size() != names.size())
        throw std::logic_error("reportCompare takes two or three results with their names");

    const Result& last = results.back();

    for(std::size_t i = 0; i + 1 < results.size(); ++i)
    {
        const std::vector<std::string> reasons = incompatibilities(results[i], last);

        if(!reasons.empty())
            throw std::runtime_error("cannot compare " + names[i] + " with " + names.back()
                                     + ":\n  " + joined(reasons, "\n  "));
    }

    const std::vector<std::string> roles = rolesFor(results.size());
    std::string out = "Reckoner check: comparison\n";

    for(std::size_t i = 0; i < results.size(); ++i)
        out += roles[i] + ": " + names[i] + "\n" + describe(results[i]);

    std::string differences;

    for(std::size_t i = 0; i + 1 < results.size(); ++i)
    {
        const BuildInfo& a = results[i].build;
        const BuildInfo& b = last.build;
        const std::string then = roles[i] == "before" ? " before, " : " in the " + roles[i] + ", ";

        if(results[i].settings.seed != last.settings.seed)
            differences += "  seed: " + std::to_string(results[i].settings.seed) + then
                         + std::to_string(last.settings.seed) + " now\n";

        if(a.commit != b.commit)
            differences += "  commit: " + a.commit + then + b.commit + " now\n";

        if(a.engineVersion != b.engineVersion)
            differences += "  engine version: " + a.engineVersion + then + b.engineVersion
                         + " now\n";

        if(a.buildType != b.buildType)
            differences += "  build type: " + a.buildType + then + b.buildType + " now\n";
    }

    out += differences.empty() ? "\nSame seed, commit, engine version and build type.\n"
                               : "\nWhat differs, besides the measurements:\n" + differences;

    for(const ListResult Result::* list : { &Result::reviewed, &Result::random })
    {
        const ListResult& now = last.*list;
        const unsigned int tries = list == &Result::reviewed ? last.settings.reviewedTries
                                                             : last.settings.randomTries;
        out += "\n" + sectionTitle(now, tries) + kShareHelp;

        for(std::size_t l = 0; l < last.settings.levels.size(); ++l)
            out += "\n" + situationCompareTable(results, list, l, roles);

        const bool reviewed = list == &Result::reviewed;

        for(std::size_t i = 0; i + 1 < results.size(); ++i)
        {
            out +=
                "\nChoices that changed in the " + now.name + " situations, now against " + roles[i]
                + ". A choice counts as\nchanged when the one made most often is another one, and at least "
                + (reviewed ? "a quarter" : "half") + " of the\ntries moved.\n";
            out += changeSummary(last.settings, results[i].*list, now, reviewed);
        }
    }

    if(last.settings.tables.empty())
        return withoutTrailingSpaces(out + "\nGames were not measured in these results.\n");

    for(std::size_t i = 0; i + 1 < results.size(); ++i)
        out += "\n" + gamesCompare(results[i], last, roles[i]);

    return withoutTrailingSpaces(out);
}

} // namespace romanian_whist::check
