#ifndef ROMANIAN_WHIST_RECKONER_CHECK_COMMON_H
#define ROMANIAN_WHIST_RECKONER_CHECK_COMMON_H

#include <romanian_whist/strategies/reckoner/ReckonerKnobs.h>

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace romanian_whist::check
{
enum class Level
{
    Alpha,
    Beta,
    Gamma,
    Delta
};

inline constexpr std::array<Level, 4> kAllLevels{ Level::Alpha, Level::Beta, Level::Gamma,
                                                  Level::Delta };

constexpr std::string_view levelName(Level level)
{
    switch(level)
    {
    case Level::Alpha: return "Alpha";
    case Level::Beta:  return "Beta";
    case Level::Gamma: return "Gamma";
    case Level::Delta: return "Delta";
    }

    return "";
}

constexpr std::optional<Level> levelFromName(std::string_view name)
{
    for(const Level level : kAllLevels)
    {
        if(levelName(level) == name)
            return level;
    }

    return std::nullopt;
}

constexpr reckoner::ReckonerKnobs knobsFor(Level level)
{
    switch(level)
    {
    case Level::Alpha: return reckoner::ReckonerKnobs::alpha();
    case Level::Beta:  return reckoner::ReckonerKnobs::beta();
    case Level::Gamma: return reckoner::ReckonerKnobs::gamma();
    case Level::Delta: return reckoner::ReckonerKnobs::delta();
    }

    return reckoner::ReckonerKnobs::gamma();
}

// The words of a line, split at spaces and tabs.
inline std::vector<std::string> splitWords(std::string_view text)
{
    std::vector<std::string> result;
    std::size_t position = 0;

    while((position = text.find_first_not_of(" \t", position)) != std::string_view::npos)
    {
        const std::size_t end = text.find_first_of(" \t", position);
        result.emplace_back(text.substr(position, end - position));
        position = end;

        if(end == std::string_view::npos)
            break;
    }

    return result;
}

// Digits only: no sign, no space, nothing after the number.
inline std::optional<std::uint64_t> parseUnsigned(std::string_view text)
{
    std::uint64_t value = 0;
    const char* const end = text.data() + text.size();
    const auto [stop, error] = std::from_chars(text.data(), end, value);

    if(text.empty() || error != std::errc{} || stop != end)
        return std::nullopt;

    return value;
}

// The finaliser of splitmix64, a bijection that spreads every input bit over all output bits.
constexpr std::uint64_t mixBits(std::uint64_t x)
{
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

// A hash of `base` and then each part in order, so (a, b) and (b, a) give different seeds. Written
// out rather than taken from the standard library, whose hashes differ between implementations
// and would give each compiler its own games.
constexpr std::uint64_t hashParts(std::uint64_t base, std::initializer_list<std::uint64_t> parts)
{
    std::uint64_t hash = mixBits(base);

    for(const std::uint64_t part : parts)
        hash = mixBits(hash + part);

    return hash;
}

// What a std::mt19937 or a GameSetup::shuffleSeed takes.
constexpr std::uint32_t deriveSeed(std::uint64_t base, std::initializer_list<std::uint64_t> parts)
{
    const std::uint64_t hash = hashParts(base, parts);
    return static_cast<std::uint32_t>(hash ^ (hash >> 32));
}

} // namespace romanian_whist::check

#endif
