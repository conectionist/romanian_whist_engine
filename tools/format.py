#!/usr/bin/env python3
"""Format, or check, the C++ in include/, src/ and tests/ with the pinned clang-format.

    python3 tools/format.py                    format the files in place
    python3 tools/format.py --check            fail if a file would change, and change nothing
    python3 tools/format.py --pinned-version   print the version CI installs

The files are the .cpp and .h under include/, src/ and tests/ that git tracks or does not ignore,
so a new file is formatted before it is added, and anything ignored is never touched. It runs from
the repository root wherever it is called from, and the layout rules are in .clang-format.

Versions of clang-format lay code out differently, so only PINNED_VERSION is accepted. Install it
with the --pinned-version option; --force replaces a clang-format that pipx already holds:

    pipx install --force "clang-format==$(python3 tools/format.py --pinned-version)"

--clang-format PATH, or the CLANG_FORMAT variable, names another binary of that version.
Exits 0 if all is well, 1 if --check found a file that would change, and 2 if the binary, its
version or the file set is wrong.

Needs nothing beyond the standard library.
"""
import argparse
import os
import pathlib
import re
import shutil
import subprocess
import sys

PINNED_VERSION = "22.1.8"

ROOTS = ("include", "src", "tests")
SUFFIXES = (".cpp", ".h")

# Windows refuses a command line over 32767 characters; this leaves room for the options and
# the binary's path.
MAX_PATH_CHARS = 8000

REPO = pathlib.Path(__file__).resolve().parent.parent

VIOLATION = re.compile(r"^(.+?):\d+:\d+: error: code should be clang-formatted", re.MULTILINE)


def source_files():
    """The C++ files under ROOTS that git tracks or does not ignore and that exist, as paths
    relative to the repository root. A file not yet added is included, so CI does not fail on it."""
    names = set()
    for listing in (["--"], ["--others", "--exclude-standard", "--"]):
        found = subprocess.run(["git", "ls-files", "-z", *listing, *ROOTS], cwd=REPO,
                               capture_output=True, check=True).stdout
        names.update(found.decode("utf-8").split("\0"))
    return sorted(name for name in names if name.endswith(SUFFIXES) and (REPO / name).is_file())


def batches(names):
    """The names in groups whose paths together stay under MAX_PATH_CHARS."""
    batch, size = [], 0
    for name in names:
        if batch and size + len(name) + 1 > MAX_PATH_CHARS:
            yield batch
            batch, size = [], 0
        batch.append(name)
        size += len(name) + 1
    if batch:
        yield batch


def resolve(binary):
    """The binary as a path that holds from any directory, or None if there is none on PATH.
    run() works from the repository root, so a relative path is made absolute first."""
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


def run(binary, options, names):
    """Runs the binary over the names in batches. Returns the worst exit code, and the output."""
    worst, output = 0, b""
    for batch in batches(names):
        result = subprocess.run([binary, "--style=file", *options, *batch], cwd=REPO,
                                capture_output=True)
        worst = max(worst, result.returncode)
        output += result.stdout + result.stderr
    return worst, output


def main(argv):
    parser = argparse.ArgumentParser(
        description="Format include/, src/ and tests/ with clang-format.")
    parser.add_argument("--check", action="store_true",
                        help="fail if a file would change, and change nothing")
    parser.add_argument("--pinned-version", action="store_true",
                        help="print the clang-format version this repository uses, and exit")
    parser.add_argument("--clang-format", metavar="PATH",
                        default=os.environ.get("CLANG_FORMAT", "clang-format"),
                        help="the binary to run (default: $CLANG_FORMAT, else clang-format)")
    args = parser.parse_args(argv)

    if args.pinned_version:
        print(PINNED_VERSION)
        return 0

    binary = resolve(args.clang_format)
    found = installed_version(binary)
    if found != PINNED_VERSION:
        print(f"{args.clang_format}: {'not found' if found is None else 'version ' + found}, "
              f"but {PINNED_VERSION} is needed.\n"
              f"Install it with: pipx install --force clang-format=={PINNED_VERSION}",
              file=sys.stderr)
        return 2

    try:
        names = source_files()
    except (OSError, subprocess.CalledProcessError) as error:
        print(f"git ls-files failed: {error}", file=sys.stderr)
        return 2
    if not names:
        print(f"no {', '.join(SUFFIXES)} file under {', '.join(ROOTS)}", file=sys.stderr)
        return 2

    try:
        code, output = run(binary, ["--dry-run", "--Werror"] if args.check else ["-i"], names)
    except OSError as error:
        print(f"{args.clang_format}: {error}", file=sys.stderr)
        return 2
    sys.stderr.buffer.write(output)
    if not code:
        return 0

    files = set(VIOLATION.findall(output.decode("utf-8", "replace"))) if args.check else set()
    if not files:
        print("\nclang-format failed, see above.", file=sys.stderr)
        return 2
    print(f"\n{len(files)} file(s) are not formatted. Run: python3 tools/format.py",
          file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
