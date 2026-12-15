#!/usr/bin/env python3
"""Check the C++ in include/ and src/ with the pinned clang-tidy.

    python3 tools/tidy.py                           check every .cpp under src/
    python3 tools/tidy.py src/Card.cpp              check only these files
    python3 tools/tidy.py -p build-release -j 4     read another build directory, run 4 at a time
    python3 tools/tidy.py --pinned-version          print the version CI installs

It runs the checks of .clang-tidy over the translation units that compile_commands.json lists
under src/. tests/ is never checked, and a diagnostic is reported only if it lies in a file under
include/ or src/: the standard library's headers and the generated Version.h are left out. A header
is checked with each .cpp that includes it, and reported once.

The compile commands come from a build directory configured with the tidy preset. Configuring is
enough, because CMake writes Version.h then and nothing has to be built:

    cmake --preset tidy

A .cpp under src/ that they do not list is an error, so that no file is skipped unnoticed.

Versions of clang-tidy have different checks, so only PINNED_VERSION is accepted. Install it with
the --pinned-version option; --force replaces a clang-tidy that pipx already holds:

    pipx install --force "clang-tidy==$(python3 tools/tidy.py --pinned-version)"

--clang-tidy PATH, or the CLANG_TIDY variable, names another binary of that version.
Exits 0 if there is no hit, 1 if there is, and 2 if the binary, its version, the build directory
or a file is wrong, or if clang-tidy failed on something that is not a hit: a bad config, a
missing header, a compile error.

Needs nothing beyond the standard library.
"""
import argparse
import concurrent.futures
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys

PINNED_VERSION = "22.1.8"

REPO = pathlib.Path(__file__).resolve().parent.parent
SRC = REPO / "src"
INCLUDE = REPO / "include"

DEFAULT_BUILD_DIR = REPO / "build-tidy"

# path:line:column: severity: message [check]. The excerpt and the notes that follow belong to it.
# A check that is an error carries ",-warnings-as-errors" after its name.
DIAGNOSTIC = re.compile(r"^(.+?):(\d+):(\d+): (?:warning|error|fatal error): .* \[([\w.,-]+)\]$")

# The name clang-tidy gives a compiler error, as opposed to a check, which it names after itself.
COMPILE_ERROR = "clang-diagnostic-error"


def resolve(binary):
    """The binary as a path that holds from any directory, or None if there is none on PATH.
    check_file() works from the repository root, so a relative path is made absolute first."""
    if os.sep in binary or (os.altsep and os.altsep in binary):
        return os.path.abspath(binary)
    return shutil.which(binary)


def installed_version(binary):
    """The binary's version as x.y.z, or None if it does not run or does not say."""
    if binary is None:
        return None
    try:
        result = subprocess.run([binary, "--version"], capture_output=True)
    except OSError:
        return None
    match = re.search(r"version (\d+\.\d+\.\d+)", result.stdout.decode("ascii", "replace"))
    return match.group(1) if match else None


def is_source(path, build_dir):
    """Whether path lies under src/, but not in a build directory that is itself under src/."""
    return SRC in path.parents and not (SRC in build_dir.parents and build_dir in path.parents)


def source_files(build_dir):
    """The .cpp files under src/ that compile_commands.json in build_dir lists, as resolved
    paths, and every spelling of include/ and src/ the database uses. Raises OSError if the file
    is missing and ValueError if it is not a database."""
    with open(build_dir / "compile_commands.json", encoding="utf-8") as stream:
        entries = json.load(stream)
    names, spellings = set(), {SRC, INCLUDE}
    for entry in entries:
        spelled = pathlib.Path(os.path.normpath(pathlib.Path(entry["directory"]) / entry["file"]))
        path = spelled.resolve()
        if is_source(path, build_dir) and path.is_file():
            names.add(path)
            for parent in spelled.parents:
                if parent.resolve() == SRC:
                    spellings.add(parent)
                    # include/ sits beside src/ in the same checkout.
                    if (parent.parent / "include").resolve() == INCLUDE:
                        spellings.add(parent.parent / "include")
    return sorted(names), spellings


def diagnostics(text):
    """The diagnostics in clang-tidy's output as (path, line, column, check, text), where text is
    the diagnostic's lines with the excerpt and the notes. Lines before the first are dropped."""
    found = []
    for line in text.splitlines():
        match = DIAGNOSTIC.match(line)
        if match:
            path, number, column, checks = match.groups()
            found.append((path, int(number), int(column), checks.split(",")[0], [line]))
        elif found:
            found[-1][4].append(line)
    return [(path, number, column, check, "\n".join(lines))
            for path, number, column, check, lines in found]


def check_file(binary, build_dir, header_filter, name):
    """Runs clang-tidy on one file. Returns its exit code, its standard output and its standard
    error. A bad config or a crash makes it print its usage to the first, so a failure that is
    not a diagnostic is explained by the second."""
    result = subprocess.run([binary, "-p", str(build_dir), "--quiet",
                             f"--header-filter={header_filter}", str(name)], cwd=REPO,
                            capture_output=True)
    return (result.returncode, result.stdout.decode("utf-8", "replace"),
            result.stderr.decode("utf-8", "replace"))


def main(argv):
    parser = argparse.ArgumentParser(description="Check include/ and src/ with clang-tidy.")
    parser.add_argument("files", nargs="*", metavar="FILE",
                        help="check only these files, which compile_commands.json must list "
                             "(default: every .cpp under src/)")
    parser.add_argument("-p", dest="build_dir", metavar="BUILD_DIR", default=str(DEFAULT_BUILD_DIR),
                        help="the build directory that holds compile_commands.json "
                             "(default: build-tidy in the repository)")
    parser.add_argument("-j", dest="jobs", metavar="N", type=int, default=2,
                        help="how many files to check at once (default: 2)")
    parser.add_argument("--pinned-version", action="store_true",
                        help="print the clang-tidy version this repository uses, and exit")
    parser.add_argument("--clang-tidy", metavar="PATH",
                        default=os.environ.get("CLANG_TIDY", "clang-tidy"),
                        help="the binary to run (default: $CLANG_TIDY, else clang-tidy)")
    args = parser.parse_args(argv)

    if args.pinned_version:
        print(PINNED_VERSION)
        return 0
    if args.jobs < 1:
        parser.error("-j needs a number of at least 1")

    binary = resolve(args.clang_tidy)
    version = installed_version(binary)
    if version != PINNED_VERSION:
        print(f"{args.clang_tidy}: {'not found' if version is None else 'version ' + version}, "
              f"but {PINNED_VERSION} is needed.\n"
              f"Install it with: pipx install --force clang-tidy=={PINNED_VERSION}",
              file=sys.stderr)
        return 2

    build_dir = pathlib.Path(args.build_dir).resolve()
    try:
        names, spellings = source_files(build_dir)
    except FileNotFoundError:
        print(f"{build_dir / 'compile_commands.json'}: not found.\n"
              "Configure the tidy preset, which writes it:\n"
              "  cmake --preset tidy\n"
              "On Windows, add -G Ninja.",
              file=sys.stderr)
        return 2
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(f"{build_dir / 'compile_commands.json'}: cannot read it: {error!r}", file=sys.stderr)
        return 2
    if not names:
        print(f"{build_dir / 'compile_commands.json'}: lists no .cpp under {SRC}", file=sys.stderr)
        return 2

    if args.files:
        wanted = [pathlib.Path(name).resolve() for name in args.files]
        unlisted = [name for name in wanted if name not in names]
        if unlisted:
            print("not a .cpp under src/ that compile_commands.json lists (a header is checked "
                  "through the .cpp files that include it):\n  "
                  + "\n  ".join(str(name) for name in unlisted), file=sys.stderr)
            return 2
        names = sorted(set(wanted))
    else:
        unlisted = sorted(path for path in map(pathlib.Path.resolve, SRC.rglob("*.cpp"))
                          if is_source(path, build_dir) and path not in names)
        if unlisted:
            print(f"{build_dir / 'compile_commands.json'}: does not list\n  "
                  + "\n  ".join(str(path) for path in unlisted)
                  + "\nAdd them to CMakeLists.txt, and configure the tidy preset again:\n"
                    "  cmake --preset tidy", file=sys.stderr)
            return 2

    # clang-tidy matches a header by the path its include directory spells, which keeps a
    # symlink that SRC and INCLUDE resolve. Every spelling the build uses is accepted.
    header_filter = "^(" + "|".join(re.escape(str(src) + os.sep) for src in sorted(spellings)) + ")"
    try:
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
            results = list(pool.map(lambda name: check_file(binary, build_dir, header_filter, name),
                                    names))
    except OSError as error:
        print(f"{args.clang_tidy}: {error}", file=sys.stderr)
        return 2

    # A header comes up once for each .cpp that includes it.
    hits, failures, seen = [], [], set()
    for name, (code, output, errors) in zip(names, results):
        reported = diagnostics(output + errors)
        for path, number, column, check, text in reported:
            if check == COMPILE_ERROR:
                failures.append(text)
            elif (path, number, column, check) not in seen:
                seen.add((path, number, column, check))
                hits.append((path, number, column, text))
        if code and not reported:
            failures.append(f"clang-tidy exited with {code} on {name}:\n"
                            f"{(errors or output).rstrip()}")

    for _, _, _, text in sorted(hits, key=lambda hit: hit[:3]):
        print(text)
    # Or the summary on stderr comes first when both go to one file, as in CI.
    sys.stdout.flush()
    if failures:
        print("\n" + "\n".join(failures), file=sys.stderr)
        print("\nclang-tidy failed on something that is not a hit, see above. If a header is "
              "missing or a compile error is new, configure the tidy preset again.",
              file=sys.stderr)
        return 2
    if hits:
        print(f"\n{len(hits)} clang-tidy hit(s) in {len({hit[0] for hit in hits})} file(s). "
              "Fix them. Where that is not possible, put this above the line:\n"
              "  // NOLINTNEXTLINE(check-name): the reason", file=sys.stderr)
        return 1
    print(f"clang-tidy: {len(names)} file(s), no hit.")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
