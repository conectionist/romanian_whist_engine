# CLAUDE.md

## Comments

- A comment says why the code is the way it is, when the code cannot say it. One to three lines.
- Never mention phases, plan sections, PR numbers, review findings, dates or who decided something.
  That is history, and history goes in the commit message.
- Never describe code that was removed or what the code used to do.
- No capitals for emphasis. Keep the warnings that prevent a crash, a deadlock or a hang, and make
  them short.
- Say a reason once, next to the code it explains. Don't send the reader to another function.

This applies to every comment you write or change. Existing comments that break it are cleaned up
in PRs of their own, one area at a time, not mixed into unrelated changes.

## Formatting

CI checks the C++ in `include/`, `src/` and `tests/` against `.clang-format`. Before committing a
change there, run `python3 tools/format.py`. It accepts only the clang-format version it pins;
install that one with
`pipx install --force clang-format==$(python3 tools/format.py --pinned-version)`.
A table whose columns must stay aligned goes between `// clang-format off` and `// clang-format on`.

## Static analysis

CI runs clang-tidy on `include/` and `src/` and fails the PR on a hit. After changing code there,
run `nice -n 19 python3 tools/tidy.py -j 2`. It reads `build`, which the `default` preset writes
when it is configured: `cmake --preset default -DWHIST_BUILD_TESTS=OFF`. Nothing has to be built.
The README's "Static analysis" section says how to install the pinned clang-tidy. Fix a hit rather
than silence it; `NOLINTNEXTLINE` is for code that is right as it stands, with the reason.
