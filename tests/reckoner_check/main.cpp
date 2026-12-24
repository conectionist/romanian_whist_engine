// reckoner_check: measures the four levels of the Reckoner the same way every time. See the
// "Measuring the Reckoner" section of the README.

#include "BuildInfo.h"
#include "Measure.h"

#include <romanian_whist/Version.h>

#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

using namespace romanian_whist;
using namespace romanian_whist::check;

namespace
{
constexpr const char* kUsage =
    "usage:\n"
    "  reckoner_check run <result file> [options]\n"
    "      Measures every level, writes the result file and prints the report.\n"
    "  reckoner_check compare <result file> [<result file> [<result file>]]\n"
    "      With one file, prints its report. With two or three, compares them in the order\n"
    "      given (baseline, previous step, now): the last against each of the others.\n"
    "\n"
    "options of run:\n"
    "  --threads N          threads to work on (default 2)\n"
    "  --games N            games per combination (default 250)\n"
    "  --reckoner-games N   games per combination at the Reckoner table (default 100)\n"
    "  --reviewed-tries N   times each reviewed situation is asked (default 50)\n"
    "  --random-tries N     times each random situation is asked (default 10)\n"
    "  --seed N             the seed of the measured Reckoner's own random numbers (default 2026)\n"
    "  --structure S        181 or 818: the rounds of a game (default 181)\n"
    "  --forehead-ones      every one-card round is a Forehead round\n"
    "  --situations-only    leave out the games\n";

struct UsageError : std::runtime_error
{
    using std::runtime_error::runtime_error;
};

unsigned int numberOption(const std::vector<std::string>& args, std::size_t& i,
                          unsigned int maximum)
{
    const std::string& name = args[i];

    if(i + 1 >= args.size())
        throw UsageError(name + " needs a number");

    const std::optional<std::uint64_t> value = parseUnsigned(args[++i]);

    if(!value || *value < 1 || *value > maximum)
        throw UsageError(name + " needs a number from 1 to " + std::to_string(maximum) + ", not '"
                         + args[i] + "'");

    return static_cast<unsigned int>(*value);
}

RunOptions runOptions(const std::vector<std::string>& args)
{
    RunOptions options;
    options.reviewedPath = std::string(WHIST_RECKONER_CHECK_DIR) + "/reviewed.txt";
    options.randomPath = std::string(WHIST_RECKONER_CHECK_DIR) + "/random.txt";
    options.build = BuildInfo{ romanian_whist::VersionString, WHIST_CHECK_COMMIT,
                               WHIST_CHECK_COMPILER, WHIST_CHECK_BUILD_TYPE, WHIST_CHECK_OS };

    constexpr unsigned int kMaximum = 1000000;

    for(std::size_t i = 2; i < args.size(); ++i)
    {
        const std::string& arg = args[i];

        if(arg == "--threads")
            options.threads = numberOption(args, i, 256);
        else if(arg == "--games")
            options.settings.games = numberOption(args, i, kMaximum);
        else if(arg == "--reckoner-games")
            options.settings.reckonerGames = numberOption(args, i, kMaximum);
        else if(arg == "--reviewed-tries")
            options.settings.reviewedTries = numberOption(args, i, kMaximum);
        else if(arg == "--random-tries")
            options.settings.randomTries = numberOption(args, i, kMaximum);
        else if(arg == "--seed")
        {
            if(i + 1 >= args.size())
                throw UsageError("--seed needs a number");

            const std::optional<std::uint64_t> seed = parseUnsigned(args[++i]);

            if(!seed)
                throw UsageError("--seed needs a number, not '" + args[i] + "'");

            options.settings.seed = *seed;
        }
        else if(arg == "--structure")
        {
            if(i + 1 >= args.size())
                throw UsageError("--structure needs 181 or 818");

            const std::optional<GameStructure> structure = structureFromKey(args[++i]);

            if(!structure)
                throw UsageError("--structure needs 181 or 818, not '" + args[i] + "'");

            options.settings.rules.structure = *structure;
        }
        else if(arg == "--forehead-ones")
            options.settings.rules.foreheadOnes = true;
        else if(arg == "--situations-only")
            options.situationsOnly = true;
        else
            throw UsageError("unknown option '" + arg + "'");
    }

    return options;
}

// False when any of it could not be written. Closed before asking, because the last of the text
// may only reach the disk then.
bool writeFile(const std::string& path, const std::string& text)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
    out.close();
    return !out.fail();
}

int run(const std::vector<std::string>& args)
{
    if(args.size() < 2 || args[1].rfind("--", 0) == 0)
        throw UsageError("run needs the name of the result file");

    const std::string path = args[1];
    const RunOptions options = runOptions(args);

    // Opened before the measuring, so that a path that cannot be written fails at once and not
    // after an hour.
    const std::string partial = path + ".partial";

    if(std::filesystem::is_directory(path))
        throw std::runtime_error(path + " is a folder");

    if(!writeFile(partial, ""))
        throw std::runtime_error("cannot write " + path);

    const auto start = std::chrono::steady_clock::now();

    try
    {
        const Result result = measure(options, [](const std::string& line)
        { std::cerr << line << std::endl; });

        // Before the file is written, so that the numbers are not lost with it.
        std::cout << reportOne(result, path) << std::flush;

        if(!writeFile(partial, writeResult(result)))
            throw std::runtime_error("cannot write " + path);
    }
    catch(...)
    {
        std::error_code ignored;
        std::filesystem::remove(partial, ignored);
        throw;
    }

    std::error_code error;
    std::filesystem::rename(partial, path, error);

    if(error)
        throw std::runtime_error("cannot name the result " + path + " (" + error.message()
                                 + "). It is complete, and in " + partial);

    const double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::cout << "\nMeasured in " << durationText(seconds) << ". The result is in " << path
              << ".\n";
    return 0;
}

int compare(const std::vector<std::string>& args)
{
    if(args.size() < 2 || args.size() > 4)
        throw UsageError("compare takes one, two or three result files");

    std::vector<Result> results;
    std::vector<std::string> names;

    for(std::size_t i = 1; i < args.size(); ++i)
    {
        results.push_back(loadResult(args[i]));
        names.push_back(args[i]);
    }

    if(results.size() == 1)
        std::cout << reportOne(results.front(), names.front());
    else
        std::cout << reportCompare(results, names);

    return 0;
}

} // namespace

int main(int argc, char** argv)
{
    const std::vector<std::string> args(argv, argv + argc);

    try
    {
        if(args.size() >= 2 && (args[1] == "--help" || args[1] == "-h"))
        {
            std::cout << kUsage;
            return 0;
        }

        if(args.size() >= 2 && args[1] == "run")
            return run(std::vector<std::string>(args.begin() + 1, args.end()));

        if(args.size() >= 2 && args[1] == "compare")
            return compare(std::vector<std::string>(args.begin() + 1, args.end()));

        throw UsageError("the first argument is run or compare");
    }
    catch(const UsageError& error)
    {
        std::cerr << "reckoner_check: " << error.what() << "\n\n" << kUsage;
        return 2;
    }
    catch(const std::exception& error)
    {
        std::cerr << "reckoner_check: " << error.what() << "\n";
        return 1;
    }
}
