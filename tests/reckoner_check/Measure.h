#ifndef ROMANIAN_WHIST_RECKONER_CHECK_MEASURE_H
#define ROMANIAN_WHIST_RECKONER_CHECK_MEASURE_H

#include "Report.h"

#include <cstddef>
#include <functional>
#include <string>

namespace romanian_whist::check
{
struct RunOptions
{
    Settings settings;
    BuildInfo build;
    std::string reviewedPath;
    std::string randomPath;
    bool situationsOnly = false;
    unsigned int threads = 2;

    // Only the first so many situations of each list, or all of them when 0. For a test.
    std::size_t situationLimit = 0;
};

using ProgressFunction = std::function<void(const std::string&)>;

// Asks every level every situation and plays every game, and returns what came out. The result
// is the same for any number of threads. Throws std::runtime_error for an option that cannot be
// measured, a situation file that is refused, or a failure in any job.
Result measure(const RunOptions& options, const ProgressFunction& progress = {});

// "1 h 12 min", "3 min 5 s" or "42 s".
std::string durationText(double seconds);

} // namespace romanian_whist::check

#endif
