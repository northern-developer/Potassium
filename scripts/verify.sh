#!/usr/bin/env bash
# The standard check for every change, cheapest first, so a failure shows
# within minutes: the repository's file checks (no build needed);
# clang-tidy on the C++ files changed against a base; the API
# documentation when a public header changed; the `test` preset's build
# and every test; the `asan` preset's build and tests; then no golden
# file changed.
#
# Usage: scripts/verify.sh [--base REV] [--asan-label LABEL] [--times FILE]
#                          [--tidy] [--update-tidy-baseline]
#                          [--allow-golden-changes] [--docs] [--lint-only]
#                          [--release]
#   --base REV              the commit the change is linted against
#                           (default HEAD: the uncommitted changes)
#   --asan-label LABEL      run only the `asan` tests labelled LABEL (for
#                           example `doctest`, the unit suites); the
#                           default is every test, and --release always
#                           runs every test
#   --times FILE            append one line per step to FILE, as
#                           date,commit,asan,step,seconds,result (asan:
#                           `full` or the label; result: the exit code)
#   --docs                  build the API documentation (the docs preset:
#                           Doxygen, every declaration documented) even
#                           when no file under include/ptasm/ changed; it
#                           is built whenever one has uncommitted
#                           changes, and skipped, said so, without doxygen
#   --tidy                  clang-tidy on every file, not only the changed
#                           ones; fail if any check's warning count rose
#                           above scripts/clang-tidy-baseline.txt
#   --update-tidy-baseline  with --tidy: rewrite the baseline instead
#   --allow-golden-changes  skip the golden check (for an intended output
#                           change, after regenerating via the real CLI)
#   --lint-only             stop after the file checks, clang-tidy and the
#                           API documentation: what the whole check would
#                           fail on before its builds, in minutes, to run
#                           first (plan 0.3:E25.T68)
#   --release               then the full release-level tests (E8.T1):
#                           an -O2 build's tests with every example under
#                           Valgrind, determinism and ELF lint; a coverage
#                           report (build/coverage/report.txt, no gate);
#                           clang's static analyzer on src/; and fuzzing
#                           (scripts/fuzz.sh, PTASM_FUZZ_SECONDS each,
#                           default 60). Implies --tidy and every `asan`
#                           test, and the tests labelled `release`, which
#                           the check leaves out otherwise (plan 0.3:E25.T70). Once all pass, it writes the
#                           verification report,
#                           docs/qualification/VERIFICATION-REPORT.md
#                           (scripts/verification-report.py), for the
#                           release's commit.
set -euo pipefail

cd "$(dirname "$0")/.."

base=HEAD
asan_label=""
times_file=""
tidy=false
update_baseline=false
check_golden=true
release=false
docs=false
lint_only=false
while [ $# -gt 0 ]; do
    case "$1" in
        --base) base=${2:?--base needs a revision}; shift ;;
        --asan-label) asan_label=${2:?--asan-label needs a label}; shift ;;
        --times) times_file=${2:?--times needs a file}; shift ;;
        --tidy) tidy=true ;;
        --update-tidy-baseline) tidy=true; update_baseline=true ;;
        --allow-golden-changes) check_golden=false ;;
        --docs) docs=true ;;
        --lint-only) lint_only=true ;;
        --release) release=true; tidy=true ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
    shift
done
if $release; then
    asan_label=""
    if $lint_only; then
        echo "verify: --lint-only and --release don't go together" >&2
        exit 2
    fi
fi
git rev-parse --verify --quiet "$base^{commit}" > /dev/null || { echo "verify: no such revision: $base" >&2; exit 2; }

# Each step's time and exit code, when --times names a file. A failing step
# is recorded on the way out.
commit=$(git rev-parse --short HEAD)
step=""
step_start=$SECONDS
record() {
    [ -n "$times_file" ] || return 0
    printf '%s,%s,%s,%s,%s,%s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$commit" "${asan_label:-full}" \
        "${1//,/;}" $((SECONDS - step_start)) "$2" >> "$times_file"
}
begin() {
    if [ -n "$step" ]; then
        record "$step" 0
    fi
    step=$1
    step_start=$SECONDS
    echo "== $1"
}
end() {
    [ -z "$step" ] || record "$step" 0
    step=""
}
trap 'status=$?; if [ $status -ne 0 ] && [ -n "$step" ]; then record "$step" $status; fi' EXIT

# clang-tidy's warnings in the clang-tidy build's log, one count per check,
# each warning location counted once; fails if any count rose above the
# baseline (or rewrites it, with --update-tidy-baseline). The clang-tidy
# preset lints every file it compiles, and only those.
tidy_build() {
    local baseline=scripts/clang-tidy-baseline.txt
    local log=build/clang-tidy/verify-tidy.log  # kept, so a failed build can be read in full
    if ! cmake --build --preset clang-tidy > "$log" 2>&1; then
        tail -n 40 "$log" >&2
        echo "the clang-tidy build failed; its log: $log" >&2
        exit 1
    fi
    local counts
    counts=$({ grep -E '^/.*: warning: .*\[[^][[:space:]-][^][[:space:]]*\]$' "$log" || true; } \
        | sed -E 's/^([^:]+:[0-9]+:[0-9]+): .*\[([^][[:space:]-][^][[:space:]]*)\]$/\1 \2/' \
        | sort -u | awk '{print $2}' | sort | uniq -c | awk '{print $2, $1}')
    if $update_baseline; then
        printf '%s' "${counts:+$counts$'\n'}" > "$baseline"
        echo "wrote $baseline"
        return
    fi
    local regressions
    regressions=$(join -a 2 -e 0 -o 0,1.2,2.2 <(sort "$baseline") <(echo "$counts" | sort) \
        | awk '$3 > $2 {print $1 ": " $2 " -> " $3}')
    if [ -n "$regressions" ]; then
        echo "clang-tidy warnings increased:" >&2
        echo "$regressions" >&2
        exit 1
    fi
}

# Drop a source's object from the clang-tidy build alone, so that build
# recompiles, and lints, it: touching the source would make the other
# builds recompile too.
forget_object() {
    rm -f build/clang-tidy/CMakeFiles/*.dir/"$1".o
}

begin plan-checks
# The checks of the repository's own files (the plan, the trace, the
# change record, the generated files): ctest's `static` label, no build.
cmake --preset test > /dev/null
ctest --preset test -L '^static$' --output-on-failure
end

[ -d build/clang-tidy ] || cmake --preset clang-tidy > /dev/null
if $tidy; then
    begin tidy
    for source in src/*/*.cpp tests/*.cpp; do
        forget_object "$source"
    done
    tidy_build
    end
else
    # The C++ files changed against the base, committed or not, and new ones.
    # A changed header needs nothing here: the build recompiles what includes it.
    changed=$({ git diff --name-only "$base" -- '*.cpp' '*.h'; git ls-files --others --exclude-standard -- '*.cpp' '*.h'; } | sort -u)
    if [ -n "$changed" ]; then
        begin tidy
        echo "$changed"
        for source in $changed; do
            case "$source" in
                src/*/*.cpp | tests/*.cpp) forget_object "$source" ;;
            esac
        done
        tidy_build
        end
    else
        echo "== tidy: no C++ changed against $base"
    fi
fi

if ! $release && { $docs || [ -n "$(git status --porcelain -- include/ptasm)" ]; }; then
    begin docs
    echo "(a public header changed)"
    if command -v doxygen > /dev/null; then
        [ -d build/docs ] || cmake --preset docs > /dev/null
        cmake --build --preset docs
    else
        echo "doxygen not found: skipped (the release tier requires it)"
    fi
    end
fi

if $lint_only; then
    echo "verify: the file checks, clang-tidy and the docs passed (--lint-only: no build or test)"
    exit 0
fi

for preset in test asan; do
    begin "$preset-build"
    [ -d "build/$preset" ] || cmake --preset "$preset" > /dev/null
    cmake --build --preset "$preset"
    end
    begin "$preset"
    selection=()
    if [ "$preset" = asan ] && [ -n "$asan_label" ]; then
        echo "(only the tests labelled $asan_label)"
        selection=(-L "^$asan_label\$")
    fi
    if ! $release; then
        selection+=(-LE '^release$')  # the slow tests kept for the release tier
    fi
    ctest --preset "$preset" "${selection[@]}" --output-on-failure \
        --output-junit "$PWD/build/$preset/verify-junit.xml"
    end
done

if $check_golden; then
    begin golden
    changed=$(git status --porcelain -- tests/golden)
    if [ -n "$changed" ]; then
        echo "golden files changed (pass --allow-golden-changes if intended):" >&2
        echo "$changed" >&2
        exit 1
    fi
    end
fi

# The first of these commands that exists.
first_tool() {
    for name in "$@"; do
        if command -v "$name" > /dev/null; then
            command -v "$name"
            return
        fi
    done
    echo "verify: none of $* found" >&2
    exit 1
}

if $release; then
    # The QEMU folder the standard builds were configured with, for the link tests.
    qemu_dir=${PTASM_QEMU_DIR:-$(sed -n 's/^PTASM_QEMU_DIR:PATH=//p' build/test/CMakeCache.txt 2> /dev/null)}
    configure_args=()
    if [ -n "$qemu_dir" ]; then
        configure_args=("-DPTASM_QEMU_DIR=$qemu_dir")
    fi

    begin "release: -O2 build; every example under Valgrind, determinism and ELF lint"
    cmake --preset release "${configure_args[@]}" > /dev/null
    cmake --build --preset release
    ctest --preset release --output-on-failure --output-junit "$PWD/build/release/verify-junit.xml"

    begin "release: coverage"
    cmake --preset coverage "${configure_args[@]}" > /dev/null
    cmake --build --preset coverage
    rm -rf build/coverage/profiles
    ctest --preset coverage --output-on-failure > /dev/null
    profdata=$(first_tool llvm-profdata-21 llvm-profdata)
    cov=$(first_tool llvm-cov-21 llvm-cov)
    "$profdata" merge -sparse build/coverage/profiles/*.profraw -o build/coverage/ptasm.profdata
    objects=()
    for binary in build/coverage/test_*; do
        [ -x "$binary" ] && objects+=(-object "$binary")
    done
    "$cov" report build/coverage/ptasm "${objects[@]}" -instr-profile build/coverage/ptasm.profdata \
        -ignore-filename-regex '(_deps|\.cache|/generated/|/tests/)' > build/coverage/report.txt
    echo "coverage (regions, functions, lines, branches; total, missed, covered): $(grep '^TOTAL' build/coverage/report.txt | tr -s ' ')"
    echo "full report: build/coverage/report.txt"

    begin "release: static analysis (src/)"
    analyze=$(first_tool analyze-build-21 analyze-build)
    rm -rf build/release/analysis
    mkdir -p build/release/analysis
    python3 -I - build/release/compile_commands.json build/release/analysis/cdb.json "$PWD" <<'PYTHON'
import json, sys
root = sys.argv[3] + "/src/"
entries = [e for e in json.load(open(sys.argv[1])) if e["file"].startswith(root) and "/generated/" not in e["file"]]
json.dump(entries, open(sys.argv[2], "w"))
PYTHON
    if ! "$analyze" --cdb build/release/analysis/cdb.json --output build/release/analysis --status-bugs \
        > build/release/analysis/log.txt 2>&1; then
        echo "static analysis found bugs; see build/release/analysis/ (scan-view)" >&2
        exit 1
    fi

    begin "release: fuzzing, ${PTASM_FUZZ_SECONDS:-60}s per harness"
    scripts/fuzz.sh "${PTASM_FUZZ_SECONDS:-60}"
    begin "release: MemorySanitizer -- optional, skipped (needs an MSan-instrumented libc++)"

    begin "release: the API documentation (libptasm's headers, every declaration documented)"
    cmake --preset docs > /dev/null
    cmake --build --preset docs

    begin "release: the verification report"
    python3 -I scripts/verification-report.py --out docs/qualification/VERIFICATION-REPORT.md \
        --fuzz-seconds "${PTASM_FUZZ_SECONDS:-60}"
fi

end
echo "verify: all checks passed"
