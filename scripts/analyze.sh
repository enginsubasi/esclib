#!/bin/sh
#
# Static analysis of the esclib tree, with two analyzers that see different
# things.
#
# Run from the repository root:
#     sh scripts/analyze.sh
#
# A compiler warning looks at one expression and a test looks at one run. What
# sits between them is the path: a pointer read and then tested for NULL, a
# condition that can only go one way, a field Init never wrote. comsecCheckFrame
# carried the first of those for seven weeks — its NULL guard came after the
# read it was guarding — and it was found by a person reading the function.
# cppcheck reports it in a second.
#
#   - cppcheck reads src/ and drv/, every group of checks it has. It is also
#     the only thing here that looks at the const rule in rules.md: a pointer
#     parameter nothing writes through and not declared const is
#     constParameterPointer. It is careful rather than complete, and says
#     nothing where the pointer leads to a callback.
#   - gcc -fanalyzer walks paths, and on a module alone it has nothing to walk:
#     it knows no caller, so a driver might hold anything and it says nothing.
#     Each test is therefore analyzed in one translation unit with the modules
#     it uses. That gives it a driver on the stack, an Init that did or did not
#     fill it, and the read that follows — which is how it sees a field Init
#     forgot, the defect a test misses whenever the stack happens to be zero.
#
# Neither is a proof and the numbers say so. Of the 155 defects recorded in
# scripts/mutations/ when this was written, cppcheck saw twelve and -fanalyzer
# three. The tests are what hold those; this is for the kind no test was
# written for.
#
# Both analyzers are tested before they are trusted. A probe carries one
# instance of each defect this relies on, and if an analyzer does not report
# it the result for the tree would mean nothing.
#
# Environment:
#     CPPCHECK  default cppcheck
#     CC        host gcc for -fanalyzer, default gcc. It needs gcc 10 or later.
#
# Exit status is the number of findings plus the number of probes missed and
# of tests that did not build, capped at 125. 127 when a tool is missing.

CPPCHECK=${CPPCHECK:-cppcheck}
CC=${CC:-gcc}

if [ ! -d inc ] || [ ! -d src ] || [ ! -d test ]; then
    echo "run from the repository root (no inc/, src/ or test/ here)" >&2
    exit 126
fi

for tool in "$CPPCHECK" "$CC"; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "$tool not found. Install it, or set CPPCHECK or CC to its path." >&2
        exit 127
    fi
done

outdir=$(mktemp -d 2>/dev/null || echo /tmp/esclib_analyze.$$)
mkdir -p "$outdir"

idirs=""
for d in inc/*/ drv/; do
    [ -d "$d" ] || continue
    idirs="$idirs -I${d%/}"
done

failures=0

echo "using $($CPPCHECK --version 2>/dev/null), CC=$CC"
echo

# What is switched off, and why. A check is listed here because the tree
# breaks it on purpose or because the analyzer is wrong about one file, and in
# the second case the suppression names the file so that it hides nothing else.
#
#   missingIncludeSystem          <stdint.h> is not on the path given, and
#                                 does not need to be.
#   unreadVariable                every local is initialized at its declaration,
#                                 which is the house rule, so a first value
#                                 that is overwritten is normal here.
#   variableScope                 declarations sit at the top of the function,
#                                 C89 style.
#   funcArgNamesDifferentUnnamed  the parser loses count of the parameters
#                                 after one that is a function pointer, and
#                                 every module with a callback has one.
#   shiftNegativeLHS, cordic.c    right shifts of a negative value, which are
#                                 implementation defined and accepted in that
#                                 file's banner. The check cannot tell them
#                                 from a left shift, which is undefined, so it
#                                 stays on for every other file.
#   knownConditionTrueFalse,      claims the end of the frame is never reached
#   cobs.c                        with a short run. Cobs_Test takes that
#                                 condition both ways.
cppcheckTree ( ) {
    $CPPCHECK --std=c99 --enable=warning,performance,portability,style \
        --suppress=missingIncludeSystem \
        --suppress=unreadVariable \
        --suppress=variableScope \
        --suppress=funcArgNamesDifferentUnnamed \
        --suppress=shiftNegativeLHS:src/math/cordic.c \
        --suppress=knownConditionTrueFalse:src/communication/cobs.c \
        --template='{file}:{line}: {id}: {message}' -q "$@" 2>&1
}

# Only the analyzer's own warnings. Anything else the compiler has to say is
# scripts/check.sh's business, and a duplicated macro between two modules
# sharing this one translation unit is nobody's.
analyzeUnit ( ) {
    $CC -c -O0 -fanalyzer $idirs -I. "$1" -o /dev/null 2>"$outdir/cc.err"
    status=$?
    grep -- '\[.*-Wanalyzer' "$outdir/cc.err"
    return "$status"
}

# ---------------------------------------------------------------------------
# 1. The probe
# ---------------------------------------------------------------------------
echo "== probe =="

cat > "$outdir/probe.c" <<'EOF'
#include <stddef.h>

typedef struct { int set; int forgotten; } probe_t;

int probeConst ( int* array )
{
    return ( array[ 0 ] );
}

int probeLateGuard ( const int* p )
{
    int value = *p;

    if ( p == NULL )
    {
        value = 0;
    }

    return ( value );
}

static void probeInit ( probe_t* driver )
{
    driver->set = 1;
}

int probeForgotten ( void )
{
    probe_t driver;
    probeInit ( &driver );
    return ( driver.set + driver.forgotten );
}

static int probeRead ( const int* array, int index )
{
    return ( array[ index ] );
}

int probeBounds ( void )
{
    int table[ 4 ] = { 1, 2, 3, 4 };
    return ( probeRead ( table, 4 ) );
}
EOF

cppcheckTree "$outdir/probe.c" > "$outdir/probe.cppcheck"
analyzeUnit "$outdir/probe.c" > "$outdir/probe.gcc"

expect ( ) {
    if grep -q -- "$2" "$1"; then
        echo "OK    $3"
    else
        echo "FAIL  not reported: $3"
        failures=$((failures + 1))
    fi
}

expect "$outdir/probe.cppcheck" 'constParameterPointer' \
    "cppcheck: a pointer nothing writes through, not declared const"
expect "$outdir/probe.cppcheck" 'nullPointerRedundantCheck' \
    "cppcheck: a pointer read before the test that guards it"
expect "$outdir/probe.gcc" 'use-of-uninitialized-value' \
    "-fanalyzer: a field Init never wrote"
expect "$outdir/probe.gcc" 'out-of-bounds' \
    "-fanalyzer: an index past the end, one call away"

if [ "$failures" -ne 0 ]; then
    echo
    echo "an analyzer missed what it is here for, so a clean result below"
    echo "would mean less than it says"
fi
echo

# ---------------------------------------------------------------------------
# 2. cppcheck
# ---------------------------------------------------------------------------
echo "== cppcheck =="

cppcheckTree $idirs src drv | grep -v '^[[:space:]]*$' > "$outdir/cppcheck.out"
found=$(wc -l < "$outdir/cppcheck.out" | tr -d ' ')

if [ "$found" -eq 0 ]; then
    echo "OK    nothing reported for src/ and drv/"
else
    sed 's/^/FAIL  /' "$outdir/cppcheck.out"
    failures=$((failures + found))
fi
echo

# ---------------------------------------------------------------------------
# 3. gcc -fanalyzer
# ---------------------------------------------------------------------------
echo "== gcc -fanalyzer =="

analyzed=0
reported=0

for d in test/*/; do
    name=$(basename "$d")
    main=$(ls "$d"*.c 2>/dev/null | head -1)
    [ -n "$main" ] || continue

    # The test and the modules its #include lines name, in one file.
    unit="$outdir/$name.c"
    echo "#include \"$main\"" > "$unit"

    for h in $(grep -h '^#include "' "$main" | sed 's/.*"\(.*\)".*/\1/' | sort -u); do
        hpath=$(find inc drv -name "$h" 2>/dev/null | head -1)
        [ -n "$hpath" ] || continue
        case "$hpath" in
            inc/*) csrc="src/${hpath#inc/}" ;;
            *)     csrc="$hpath" ;;
        esac
        echo "#include \"${csrc%.h}.c\"" >> "$unit"
    done

    if analyzeUnit "$unit" > "$outdir/$name.out"; then
        analyzed=$((analyzed + 1))
    else
        echo "BUILD FAIL  $name, in one translation unit with its modules"
        grep 'error' "$outdir/cc.err" | head -5 | sed 's/^/    /'
        failures=$((failures + 1))
        continue
    fi

    if [ -s "$outdir/$name.out" ]; then
        sed "s/^/FAIL  $name: /" "$outdir/$name.out"
        reported=$((reported + $(wc -l < "$outdir/$name.out")))
    fi
done

if [ "$reported" -eq 0 ]; then
    echo "OK    nothing reported over $analyzed tests and the modules they use"
fi
failures=$((failures + reported))

echo
echo "artifacts in $outdir"

[ "$failures" -gt 125 ] && failures=125
exit "$failures"
