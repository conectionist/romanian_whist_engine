include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.0
)
FetchContent_MakeAvailable(Catch2)

# The measuring tool for the Reckoner, and the tests of it. Both link this library, so its sources
# are compiled once.
find_package(Threads REQUIRED)

add_library(reckoner_check_lib STATIC
    reckoner_check/Situations.cpp
    reckoner_check/Games.cpp
    reckoner_check/Report.cpp
    reckoner_check/Measure.cpp
)

target_link_libraries(reckoner_check_lib PUBLIC
    RomanianWhist::engine
    Threads::Threads
)

target_compile_features(reckoner_check_lib PUBLIC cxx_std_20)
whist_enable_warnings(reckoner_check_lib)

# main.cpp is the only file that reads the build information: it changes with every commit, and
# nothing else should have to be compiled again for it. The header sits in a folder of its own
# for each configuration, so that a Visual Studio or Xcode build of two configurations does not
# write one file for both.
set(RECKONER_CHECK_GENERATED ${CMAKE_CURRENT_BINARY_DIR}/reckoner_check_generated/$<CONFIG>)

add_custom_target(reckoner_check_build_info
    COMMAND ${CMAKE_COMMAND}
        -DSOURCE_DIR=${PROJECT_SOURCE_DIR}
        -DOUTPUT=${RECKONER_CHECK_GENERATED}/BuildInfo.h
        "-DCOMPILER=${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}"
        "-DBUILD_TYPE=$<CONFIG>"
        "-DSYSTEM=${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_PROCESSOR}"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/reckoner_check/BuildInfo.cmake
    BYPRODUCTS ${RECKONER_CHECK_GENERATED}/BuildInfo.h
    COMMENT "Recording the commit for reckoner_check"
    VERBATIM
)

add_executable(reckoner_check reckoner_check/main.cpp)
add_dependencies(reckoner_check reckoner_check_build_info)
target_link_libraries(reckoner_check PRIVATE reckoner_check_lib)
target_include_directories(reckoner_check PRIVATE ${RECKONER_CHECK_GENERATED})
target_compile_definitions(reckoner_check PRIVATE
    WHIST_RECKONER_CHECK_DIR="${CMAKE_CURRENT_SOURCE_DIR}/reckoner_check"
)
whist_enable_warnings(reckoner_check)

add_executable(romanian_whist_engine_tests
    GameHarness.cpp
    CancellationTests.cpp
    MoveValidationTests.cpp
    CardValidatorTests.cpp
    DeckTests.cpp
    GameEngineTests.cpp
    GivenScheduleTests.cpp
    ObserverTests.cpp
    SnapshotTests.cpp
    ScoreboardTests.cpp
    ScoringTests.cpp
    TrickTests.cpp
    GoldenGameTests.cpp
    RandomPlayPropertyTests.cpp
    RoundHistoryTests.cpp
    TrickHeuristicsTests.cpp
    LowRiskStrategyTests.cpp
    AiMoveProviderTests.cpp
    ReadmeQuickStartTests.cpp
    CardMaskTests.cpp
    CyborgHalvesTests.cpp
    CyborgOddsTests.cpp
    CyborgBiddingTests.cpp
    CyborgPlayTests.cpp
    CyborgRobustnessTests.cpp
    CyborgStrategyTests.cpp
    CyborgTournamentTests.cpp
    CyborgMemoryTests.cpp
    EvaluatorTests.cpp
    ChoiceLabelsTests.cpp
    ReckonerTrackerTests.cpp
    SamplerTests.cpp
    BasePolicyTests.cpp
    ReckonerBiddingTests.cpp
    ReckonerPlayTests.cpp
    ReckonerChoiceTests.cpp
    ReckonerStrategyTests.cpp
    ReckonerTournamentTests.cpp
    ReckonerRobustnessTests.cpp
    StandbyTests.cpp
    ReckonerSituationTests.cpp
)

target_link_libraries(romanian_whist_engine_tests PRIVATE
    RomanianWhist::engine
    reckoner_check_lib
    Catch2::Catch2WithMain
)

target_include_directories(romanian_whist_engine_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_features(romanian_whist_engine_tests PRIVATE cxx_std_20)

# The same warnings the engine is built with - see the root CMakeLists.txt.
# Catch2's own headers are clean under this set, so nothing has to be excluded.
whist_enable_warnings(romanian_whist_engine_tests)

# Cards are compared by value, and half of those comparisons are on an optional
# (trump, getWinningCard(), everything TrickHeuristics returns). Without this
# Catch2 renders them "{?}" whatever StringMaker specializations are in scope.
# Set here rather than in a header because it must be seen before Catch2's
# catch_tostring.hpp, which catch_test_macros.hpp already includes.
target_compile_definitions(romanian_whist_engine_tests PRIVATE
    CATCH_CONFIG_ENABLE_OPTIONAL_STRINGMAKER
)

# ReadmeQuickStartTests compares the snippet printed in README.md against the
# copy it compiles, so it needs both files at run time. Tests are only built
# when this project is top level, so these always point at the source tree the
# build was configured from.
target_compile_definitions(romanian_whist_engine_tests PRIVATE
    WHIST_RECKONER_CHECK_DIR="${CMAKE_CURRENT_SOURCE_DIR}/reckoner_check"
    WHIST_README_PATH="${PROJECT_SOURCE_DIR}/README.md"
    WHIST_QUICKSTART_TEST_PATH="${CMAKE_CURRENT_SOURCE_DIR}/ReadmeQuickStartTests.cpp"
)

# The Reckoner's decimals (std::exp, std::pow) and its random draws (std::shuffle and the standard
# distributions) both come from the standard library, which differs between CI toolchains, so its
# exact scores are pinned on Linux with GCC only.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_definitions(romanian_whist_engine_tests PRIVATE WHIST_PIN_FLOAT_GOLDENS=1)
endif()

list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
catch_discover_tests(romanian_whist_engine_tests)
