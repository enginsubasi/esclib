#!/bin/sh
#
# Which lines of the library the tests actually run.
#
# Run from the repository root:
#     sh scripts/coverage.sh             the gate and the per module table
#     sh scripts/coverage.sh branches    also every branch no test takes
#
# scripts/check.sh asks whether a test mentions every exported symbol, which
# is a question about text. This asks whether the symbol ran. They are not the
# same question: on 15/12/2026, the day this was written, the float
# sortIsSorted had never been executed by anything. The tests called its two
# integer widths and named it in a printf, and the grep was satisfied.
#
# Two rules, and a report beside them:
#
#   - Every function is called, static ones included.
#   - Every line runs in some test. There is no list of exceptions. Of the 84
#     lines and functions nothing reached when this was written, all but two
#     needed a test and those two were branches that could not be taken, which
#     were deleted. A line no input can reach is not worth an entry in a file.
#
# Branches are reported and not gated. Most of what is left is a compound
# condition whose later operands no test makes false on their own, and gating
# that would buy fifty more checks of the same NULL test.
#
# Coverage says what the tests do not reach and nothing about what they check
# when they get there. That is scripts/mutate.sh's question, and a line that
# runs with no assertion behind it passes here and fails there.
#
# Each test is built at -O0 with its modules as separate objects, and the
# counts are summed over every test, since most modules are used by several.
# A probe goes first: a function nobody calls and a line nobody reaches, both
# of which have to be reported before the result for the tree is believed.
#
# Environment:
#     CC     host gcc, default gcc
#     GCOV   default derived from CC
#
# Exit status is the number of functions and lines not reached, plus tests
# that did not build or did not pass, capped at 125.

CC=${CC:-gcc}

if [ ! -d inc ] || [ ! -d src ] || [ ! -d test ]; then
    echo "run from the repository root (no inc/, src/ or test/ here)" >&2
    exit 126
fi

# gcc -> gcov, gcc-13 -> gcov-13, /path/to/gcc -> /path/to/gcov
if [ -z "$GCOV" ]; then
    GCOV=$(printf '%s' "$CC" | sed 's/gcc\(-[0-9.]*\)\{0,1\}$/gcov\1/')
fi

for tool in "$CC" "$GCOV"; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "$tool not found. Set CC and GCOV to a matching pair." >&2
        exit 127
    fi
done

SHOW=${1:-}

outdir=$(mktemp -d 2>/dev/null || echo /tmp/esclib_coverage.$$)
mkdir -p "$outdir"

failures=0

echo "using CC=$CC GCOV=$GCOV"
echo

# Reads the gcov text of one source from any number of builds and prints
#     SUM <file> <lines run> <lines> <branches taken> <branches>
#     FUNCTION <file>:<name>
#     LINE <file>:<line>:<source text>
#     BRANCH <file>:<line>:<source text>
# with a FUNCTION, LINE or BRANCH only for what no build reached.
merge ( ) {
    awk -v file="$1" '
        { sub ( /\r$/, "" ) }

        /^function / {
            if ( !( $2 in calls ) ) { calls[ $2 ] = 0; names[ ++functions ] = $2 }
            calls[ $2 ] += $4
            next
        }

        /^branch / {
            key = current SUBSEP ( ++ordinal )
            if ( !( key in taken ) ) { taken[ key ] = 0; keys[ ++branches ] = key }
            if ( $3 == "taken" ) { taken[ key ] += $4 }
            next
        }

        /^ *[^ :]+: *[0-9]+:/ {
            split ( $0, part, ":" )
            count = part[ 1 ]; gsub ( /[ *]/, "", count )
            number = part[ 2 ] + 0
            ordinal = 0
            if ( ( number == 0 ) || ( count == "-" ) ) { next }
            current = number
            if ( !( number in hits ) ) {
                hits[ number ] = 0
                numbers[ ++lines ] = number
                body = $0; sub ( /^[^:]*:[^:]*:/, "", body )
                text[ number ] = body
            }
            if ( count !~ /^[#=]/ ) { hits[ number ] += count }
        }

        END {
            for ( i = 1; i <= lines; ++i ) { if ( hits[ numbers[ i ] ] > 0 ) { ++run } }
            for ( i = 1; i <= branches; ++i ) { if ( taken[ keys[ i ] ] > 0 ) { ++went } }
            printf "SUM %s %d %d %d %d\n", file, run, lines, went, branches
            for ( i = 1; i <= functions; ++i ) {
                if ( calls[ names[ i ] ] == 0 ) { printf "FUNCTION %s:%s\n", file, names[ i ] }
            }
            for ( i = 1; i <= lines; ++i ) {
                if ( hits[ numbers[ i ] ] == 0 ) {
                    printf "LINE %s:%d:%s\n", file, numbers[ i ], text[ numbers[ i ] ]
                }
            }
            for ( i = 1; i <= branches; ++i ) {
                split ( keys[ i ], at, SUBSEP )
                if ( ( taken[ keys[ i ] ] == 0 ) && ( hits[ at[ 1 ] ] > 0 ) ) {
                    printf "BRANCH %s:%d:%s\n", file, at[ 1 ], text[ at[ 1 ] ]
                }
            }
        }
    ' "$2"
}

# ---------------------------------------------------------------------------
# 1. The probe
# ---------------------------------------------------------------------------
mkdir -p "$outdir/probe"

cat > "$outdir/probe/probe.c" <<'EOF'
static int probeNever ( void )
{
    return ( 1 );
}

int probeHalf ( int n )
{
    int retVal = 0;

    if ( n > 0 )
    {
        retVal = 1;
    }
    else
    {
        retVal = probeNever ( );
    }

    return ( retVal );
}

int main ( void )
{
    return ( ( probeHalf ( 1 ) == 1 ) ? 0 : 1 );
}
EOF

probeBites=0

if ( cd "$outdir/probe" && $CC -O0 --coverage -c probe.c -o probe.o &&
     $CC --coverage probe.o -o probe && ./probe &&
     $GCOV -b -c -t -o . probe.c > probe.gcov ) 2>"$outdir/cc.err"; then
    merge probe "$outdir/probe/probe.gcov" > "$outdir/probe/out"
    if grep -q '^FUNCTION probe:probeNever$' "$outdir/probe/out" &&
       grep -q '^LINE probe:.*retVal = probeNever' "$outdir/probe/out" &&
       ! grep -q '^FUNCTION probe:probeHalf$' "$outdir/probe/out" &&
       ! grep -q '^LINE probe:.*retVal = 1;' "$outdir/probe/out"; then
        probeBites=1
    fi
else
    sed 's/^/    /' "$outdir/cc.err"
fi

if [ "$probeBites" -eq 1 ]; then
    echo "OK    the probe reports what never ran and nothing else"
else
    echo "FAIL  the probe was misread, so nothing below can be trusted"
    failures=$((failures + 1))
fi
echo

# ---------------------------------------------------------------------------
# 2. Build and run every test with counters in its modules
# ---------------------------------------------------------------------------
for d in test/*/; do
    name=$(basename "$d")
    main=$(ls "$d"*.c 2>/dev/null | head -1)
    [ -n "$main" ] || continue

    mkdir -p "$outdir/$name"
    objs=""
    idirs=""
    ok=1
    : > "$outdir/cc.err"

    for h in $(grep -h '^#include "' "$main" | sed 's/.*"\(.*\)".*/\1/' | sort -u); do
        hpath=$(find inc drv -name "$h" 2>/dev/null | head -1)
        [ -n "$hpath" ] || continue
        case "$hpath" in
            inc/*) csrc="src/${hpath#inc/}" ;;
            *)     csrc="$hpath" ;;
        esac
        csrc="${csrc%.h}.c"
        idir=$(dirname "$hpath")
        idirs="$idirs -I$idir"
        obj="$outdir/$name/$(basename "$csrc" .c).o"
        $CC -O0 --coverage -I"$idir" -c "$csrc" -o "$obj" 2>>"$outdir/cc.err" || ok=0
        objs="$objs $obj"
    done

    # The test itself carries no counters: what it leaves unrun is its own
    # failure paths, which is as it should be.
    if [ "$ok" -eq 0 ] || ! $CC -O0 $idirs "$main" $objs --coverage -lm \
            -o "$outdir/$name/run" 2>>"$outdir/cc.err"; then
        echo "BUILD FAIL  $name"
        sed 's/^/    /' "$outdir/cc.err"
        failures=$((failures + 1))
        continue
    fi

    # Run from its own directory, because WriteToAFile_Test drops a file into
    # whichever one it is started in.
    if ! ( cd "$outdir/$name" && ./run > run.out 2>&1 ); then
        echo "TEST FAIL  $name — its counts are used anyway"
        failures=$((failures + 1))
    fi
done

# ---------------------------------------------------------------------------
# 3. Merge, per source
# ---------------------------------------------------------------------------
: > "$outdir/all"

for f in src/*/*.c drv/*.c; do
    [ -f "$f" ] || continue
    base=$(basename "$f" .c)
    : > "$outdir/one"

    for n in "$outdir"/*/"$base".gcno; do
        [ -f "$n" ] || continue
        $GCOV -b -c -t -o "$(dirname "$n")" "$f" >> "$outdir/one" 2>/dev/null
    done

    if [ ! -s "$outdir/one" ]; then
        echo "NOT BUILT  $f is used by no test"
        failures=$((failures + 1))
        continue
    fi

    merge "$f" "$outdir/one" >> "$outdir/all"
done

printf '%-16s %11s %11s\n' module lines branches
printf '%-16s %11s %11s\n' ---------------- ----------- -----------
grep '^SUM ' "$outdir/all" | awk '
    {
        name = $2; sub ( /^.*\//, "", name ); sub ( /\.c$/, "", name )
        rate = ( $6 > 0 ) ? ( $5 / $6 ) : 1
        printf "%.4f %-16s %5d/%-5d %5d/%-5d\n", rate, name, $3, $4, $5, $6
    }' | sort -n | sed 's/^[0-9.]* //'
echo
grep '^SUM ' "$outdir/all" | awk '
    { a += $3; b += $4; c += $5; d += $6 }
    END { printf "%d of %d lines (%.1f%%), %d of %d branches (%.1f%%)\n", \
              a, b, 100 * a / b, c, d, 100 * c / d }'
echo

if [ "$SHOW" = "branches" ]; then
    grep '^BRANCH ' "$outdir/all"
    echo
fi

# ---------------------------------------------------------------------------
# 4. The two rules
# ---------------------------------------------------------------------------
uncalled=$(grep -c '^FUNCTION ' "$outdir/all")

if [ "$uncalled" -eq 0 ]; then
    echo "OK    every function is called by some test"
else
    grep '^FUNCTION ' "$outdir/all" | sed 's/^FUNCTION /FAIL  never called: /'
    failures=$((failures + uncalled))
fi

missed=$(grep -c '^LINE ' "$outdir/all")

if [ "$missed" -eq 0 ]; then
    echo "OK    every line runs in some test"
else
    grep '^LINE ' "$outdir/all" | sed 's/^LINE /FAIL  never run: /'
    failures=$((failures + missed))
fi

echo
echo "artifacts in $outdir"

[ "$failures" -gt 125 ] && failures=125
exit "$failures"
