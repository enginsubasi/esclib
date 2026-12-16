#!/bin/sh
#
# Static checks over the esclib tree.
#
# Run from the repository root:
#     sh scripts/check.sh
#
# Seven things are checked, and all seven are rules the tree already holds:
#
#   1. Warnings.   Every .c under src/ and drv/ compiles clean under
#                  -Wall -Wextra. A new warning is a regression here, not
#                  background noise. STRICT=1 adds -Wconversion and its
#                  neighbours, which the tree is also clean under.
#   2. Headers.    Every header is independently includable and all of them
#                  coexist in one translation unit. This is what catches a
#                  duplicate include guard or a clashing typedef.
#   3. Symbols.    Every exported symbol is referenced by at least one test,
#                  and every exported symbol carries its module prefix.
#   4. Storage.    No module holds static state of its own. The caller owns
#                  every buffer, so a module's .data and .bss must both be
#                  empty — a writable static is the rule being broken.
#   5. Init.       Every field of a driver is written by its Init.
#   6. Comments.   Every function has the comment block codingReference.md
#                  describes, and it agrees with the signature and with what
#                  the function writes.
#   7. Licence.    Every file a project would copy says what licence it is under.
#
# Like run_tests.sh this needs no maintenance: the file lists come from the
# tree and the include directories come from the layout, so adding a module
# requires no edit here.
#
# Environment:
#     CC     compiler to use, default arm-none-eabi-gcc, falling back to gcc.
#            Any compiler works; the sources are never executed by this script.
#     STRICT set to 1 to add -Wconversion -Wsign-conversion -Wshadow
#            -Wdouble-promotion -Wcast-qual. Every one of those was clean
#            across the tree on 15/09/2026, which is why it is a gate rather
#            than an aspiration. The eight warnings it found were all one
#            pattern — an array length converted to float for a divide — and
#            they are written out now rather than left implicit.
#     NM   symbol lister, default derived from CC.
#     SIZE section sizer, default derived from CC.
#
# Exit status is the number of checks that failed.

if [ ! -d inc ] || [ ! -d src ]; then
    echo "run from the repository root (no inc/ or src/ here)" >&2
    exit 126
fi

if [ -z "$CC" ]; then
    if command -v arm-none-eabi-gcc >/dev/null 2>&1; then
        CC=arm-none-eabi-gcc
    else
        CC=gcc
    fi
fi

# arm-none-eabi-gcc -> arm-none-eabi-nm, gcc -> nm, /path/to/gcc -> /path/to/nm
if [ -z "$NM" ]; then
    NM=$(printf '%s' "$CC" | sed 's/gcc$/nm/')
    command -v "$NM" >/dev/null 2>&1 || NM=nm
fi

if [ -z "$SIZE" ]; then
    SIZE=$(printf '%s' "$CC" | sed 's/gcc$/size/')
    command -v "$SIZE" >/dev/null 2>&1 || SIZE=size
fi

STRICT=${STRICT:-0}

if [ "$STRICT" = "1" ]; then
    WARNFLAGS="-Wall -Wextra -Wconversion -Wsign-conversion -Wshadow -Wdouble-promotion -Wcast-qual"
else
    WARNFLAGS="-Wall -Wextra"
fi

outdir=$(mktemp -d 2>/dev/null || echo /tmp/esclib_check.$$)
mkdir -p "$outdir/objs"

failed=0

echo "using CC=$CC NM=$NM SIZE=$SIZE"
echo "warning flags: $WARNFLAGS"
echo

# ---------------------------------------------------------------------------
# 1. Warnings
# ---------------------------------------------------------------------------
echo "== warnings =="

warned=0
compiled=0

for f in src/*/*.c drv/*.c; do
    [ -f "$f" ] || continue

    m=$(basename "$(dirname "$f")")
    inc="inc/$m"
    [ -d "$inc" ] || inc="drv"

    obj="$outdir/objs/$(basename "$f" .c).o"

    if $CC -c $WARNFLAGS -I"$inc" -Idrv "$f" -o "$obj" 2>"$outdir/cc.err"; then
        compiled=$((compiled + 1))
    else
        echo "COMPILE FAIL  $f"
        sed 's/^/    /' "$outdir/cc.err"
        warned=$((warned + 1))
        continue
    fi

    if [ -s "$outdir/cc.err" ]; then
        echo "WARNINGS  $f"
        sed 's/^/    /' "$outdir/cc.err"
        warned=$((warned + 1))
    fi
done

if [ "$warned" -eq 0 ]; then
    echo "OK  $compiled files, no warnings"
else
    echo "FAIL  $warned of $((compiled + warned)) files"
    failed=$((failed + 1))
fi
echo

# ---------------------------------------------------------------------------
# 2. Header coexistence
# ---------------------------------------------------------------------------
echo "== headers =="

idirs=""
for d in inc/*/ drv/; do
    [ -d "$d" ] || continue
    idirs="$idirs -I${d%/}"
done

hcount=0
: > "$outdir/allhdr.c"
for h in inc/*/*.h drv/*.h; do
    [ -f "$h" ] || continue
    echo "#include \"$(basename "$h")\"" >> "$outdir/allhdr.c"
    hcount=$((hcount + 1))
done
echo "int main ( void ) { return ( 0 ); }" >> "$outdir/allhdr.c"

if $CC -c $WARNFLAGS $idirs "$outdir/allhdr.c" -o "$outdir/allhdr.o" 2>"$outdir/hdr.err" \
   && [ ! -s "$outdir/hdr.err" ]; then
    echo "OK  $hcount headers coexist in one translation unit"
else
    echo "FAIL  headers do not coexist"
    sed 's/^/    /' "$outdir/hdr.err"
    failed=$((failed + 1))
fi
echo

# ---------------------------------------------------------------------------
# 3. Exported symbols
# ---------------------------------------------------------------------------
echo "== symbols =="

$NM "$outdir"/objs/*.o 2>/dev/null | grep ' T ' | awk '{print $3}' | sort -u > "$outdir/syms.txt"
symcount=$(wc -l < "$outdir/syms.txt" | tr -d ' ')

cat test/*/*.c > "$outdir/alltests.c" 2>/dev/null

# Module prefixes, taken from the source file names rather than from a list.
# A header and its source share a name, and the prefix is that name with the
# known group renames applied.
: > "$outdir/prefixes.txt"
for f in src/*/*.c drv/*.c; do
    [ -f "$f" ] || continue
    n=$(basename "$f" .c)
    case "$n" in
        basicmath)   n=math ;;
        basicarray)  n=array ;;
        basicmatrix) n=matrix ;;
        statistic)   n=stat ;;
        circBuf)     n=circBuf ;;
        hc595_drv)   n=hc595 ;;
        hc597_drv)   n=hc597 ;;
        dcmotor)     n=dcMotor ;;
        matrixlib)   n=matrix ;;
    esac
    echo "$n" >> "$outdir/prefixes.txt"
done

uncalled=0
unprefixed=0

while read -r s; do
    [ -n "$s" ] || continue

    if ! grep -q "\\b$s\\b" "$outdir/alltests.c" 2>/dev/null; then
        echo "UNCALLED    $s"
        uncalled=$((uncalled + 1))
    fi

    hit=0
    while read -r p; do
        case "$s" in
            "$p"*) hit=1 ;;
        esac
    done < "$outdir/prefixes.txt"

    if [ "$hit" -eq 0 ]; then
        echo "UNPREFIXED  $s"
        unprefixed=$((unprefixed + 1))
    fi
done < "$outdir/syms.txt"

if [ "$uncalled" -eq 0 ] && [ "$unprefixed" -eq 0 ]; then
    echo "OK  $symcount exported symbols, all tested and all prefixed"
else
    echo "FAIL  $uncalled untested, $unprefixed unprefixed, of $symcount"
    failed=$((failed + 1))
fi
echo

# ---------------------------------------------------------------------------
# 4. Static storage
# ---------------------------------------------------------------------------
echo "== storage =="

# "The caller owns all storage. The module never allocates and never holds
# static state of its own." That rule is stated in rules.md and until now
# nothing checked it. A writable static shows up as .data when it has an
# initializer and .bss when it does not, so both being empty is the whole
# test. A read only table is .rodata and counts as code, which is why crc16
# may carry one and still pass here.
statefull=0
objcount=0

for o in "$outdir"/objs/*.o; do
    [ -f "$o" ] || continue

    objcount=$((objcount + 1))

    line=$($SIZE "$o" 2>/dev/null | tail -1)
    dataSize=$(printf '%s' "$line" | awk '{print $2}')
    bssSize=$(printf '%s' "$line" | awk '{print $3}')

    [ -n "$dataSize" ] || dataSize=0
    [ -n "$bssSize" ] || bssSize=0

    if [ "$dataSize" -ne 0 ] || [ "$bssSize" -ne 0 ]; then
        echo "STATIC STATE  $(basename "$o" .o): data $dataSize, bss $bssSize"
        statefull=$((statefull + 1))
    fi
done

if [ "$statefull" -eq 0 ]; then
    echo "OK  $objcount modules, none holds static state"
else
    echo "FAIL  $statefull of $objcount modules hold static state"
    failed=$((failed + 1))
fi
echo

# ---------------------------------------------------------------------------
# 5. Init
# ---------------------------------------------------------------------------
echo "== init =="

# Every field of a driver is written by its Init. A field that is not holds
# whatever the caller's memory held, and a test is poor at noticing: the driver
# is usually a stack local and the stack is usually zero. Deleting each of the
# 323 assignments in turn on 15/12/2026, the tests missed 70 of them, so this
# reads the source instead.
#
# The compiler strips the comments, and nothing is expanded. An Init that hands
# the rest to another function of the same driver, as goertzelInit does to
# goertzelReset, is read together with it.
$CC -E -P -fpreprocessed -dD -x c inc/*/*.h drv/*.h src/*/*.c drv/*.c 2>/dev/null |
    tr -d '\r' > "$outdir/stripped.txt"

awk '
    function word( s )
    {
        gsub ( /\[[^]]*\]/, "", s )
        gsub ( /[^A-Za-z0-9_]+/, " ", s )
        sub ( / +$/, "", s )
        sub ( /^.* /, "", s )
        return s
    }

    function structure( s,   body, name, parts, n, i, list )
    {
        name = word( substr ( s, index ( s, "}" ) + 1 ) )
        body = substr ( s, index ( s, "{" ) + 1 )
        body = substr ( body, 1, index ( body, "}" ) - 1 )
        n = split ( body, parts, ";" )
        list = ""

        for ( i = 1; i < n; ++i )
        {
            if ( match ( parts[ i ], /\( *\* *[A-Za-z0-9_]+ *\)/ ) )
            {
                list = list " " word( substr ( parts[ i ], RSTART, RLENGTH ) )
            }
            else
            {
                list = list " " word( parts[ i ] )
            }
        }

        fields[ name ] = list
    }

    function routine( s,   name, args )
    {
        name = word( substr ( s, 1, index ( s, "(" ) - 1 ) )
        args = substr ( s, index ( s, "(" ) + 1 )
        sub ( /^ *const /, "", args )

        if ( match ( args, /^ *[A-Za-z0-9_]+ *\* *(const +)?driver *[,)]/ ) )
        {
            sub ( /^ */, "", args )
            sub ( /[^A-Za-z0-9_].*$/, "", args )
            order[ ++count ] = name
            type[ name ] = args
            body[ name ] = substr ( s, index ( s, "{" ) )
        }
    }

    /^#/ || /^ *extern "C"/ { next }

    { text = text " " $0 }

    # The brace that closes extern "C" opened nothing here.
    /^}/ && index ( text, "{" ) == 0 { text = ""; next }

    /^}/ {
        # Anything before the last statement that ended ahead of this block is
        # a prototype, not part of it.
        head = substr ( text, 1, index ( text, "{" ) - 1 )
        sub ( /^.*;/, "", head )
        text = head substr ( text, index ( text, "{" ) )

        if ( text ~ /^ *typedef struct/ ) { structure( text ) }
        else if ( $0 == "}" ) { routine( text ) }
        text = ""
        next
    }

    END {
        for ( i = 1; i <= count; ++i )
        {
            name = order[ i ]
            if ( name !~ /Init/ || ! ( type[ name ] in fields ) ) { continue }

            whole = body[ name ]
            for ( j = 1; j <= count; ++j )
            {
                other = order[ j ]
                if ( other != name && type[ other ] == type[ name ] &&
                     body[ name ] ~ ( "[^A-Za-z0-9_]" other " *\\( *driver" ) )
                {
                    whole = whole body[ other ]
                }
            }

            ++inits
            n = split ( fields[ type[ name ] ], list, " " )
            total += n
            for ( k = 1; k <= n; ++k )
            {
                # An element written through a pointer is not the pointer
                # written, so a subscript does not count.
                if ( whole !~ ( "driver->" list[ k ] " *=[^=]" ) )
                {
                    print "NOT WRITTEN  " name " leaves " type[ name ] "." list[ k ]
                }
            }
        }
        print "read " inits + 0 " Init functions and " total + 0 " fields"
    }
' "$outdir/stripped.txt" > "$outdir/init.txt"
unwritten=$(grep -c 'NOT WRITTEN' "$outdir/init.txt")
inits=$(sed -n 's/^read \([0-9]*\) Init.*/\1/p' "$outdir/init.txt")
total=$(sed -n 's/^read .* and \([0-9]*\) fields/\1/p' "$outdir/init.txt")

if [ "$unwritten" -eq 0 ] && [ "${inits:-0}" -gt 0 ]; then
    echo "OK  $inits Init functions write every one of their $total fields"
else
    grep 'NOT WRITTEN' "$outdir/init.txt"
    echo "FAIL  $unwritten field(s) left unwritten, over ${inits:-0} Init functions"
    failed=$((failed + 1))
fi
echo

# ---------------------------------------------------------------------------
# 6. Comments
# ---------------------------------------------------------------------------
echo "== comments =="

# Every function, static ones included, opens with the comment block that
# codingReference.md describes, and the block agrees with the signature under
# it. A parameter renamed in the code and not in the comment is the usual way a
# reference goes wrong, and nobody reads the two side by side.
#
# The directions are checked against what the function does as well as against
# its types. A pointer marked [in] that is not const has to be storage the
# function only keeps: the first run found eight buffers, over six Init
# functions, that were cleared and called an input.
for f in src/*/*.c drv/*.c; do
    tr -d '\r' < "$f" | awk -v file="$f" '
    function say( what ) { print "WRONG  " file ": " name ": " what }

    # A parameter is the last word of its declaration, or the name inside the
    # brackets of a function pointer.
    function last( s )
    {
        if ( match ( s, /\( *\* *[A-Za-z0-9_]+ *\)/ ) ) { s = substr ( s, RSTART, RLENGTH ) }
        gsub ( /\[[^]]*\]/, "", s )
        gsub ( /[^A-Za-z0-9_]+/, " ", s )
        sub ( / +$/, "", s )
        sub ( /^.* /, "", s )
        return s
    }

    function arguments( s,   i, c, depth, part )
    {
        wanted = 0
        depth = 0
        part = ""
        for ( i = 1; i <= length ( s ); ++i )
        {
            c = substr ( s, i, 1 )
            if ( c == "(" ) { ++depth }
            if ( c == ")" ) { --depth }
            if ( c == "," && depth == 0 ) { want[ ++wanted ] = part; part = "" }
            else { part = part c }
        }
        if ( part !~ /^ *(void)? *$/ ) { want[ ++wanted ] = part }
    }

    function writes( p,   kept )
    {
        kept = ""
        if ( match ( body, "driver->[A-Za-z0-9_]+ *= *" p " *;" ) )
        {
            kept = substr ( body, RSTART + 8, RLENGTH - 8 )
            sub ( /[^A-Za-z0-9_].*$/, "", kept )
        }
        if ( body ~ ( "[^A-Za-z0-9_>]" p "\\[[^]]*\\][.A-Za-z0-9_]* *=[^=]" ) ) { return 1 }
        if ( kept != "" && body ~ ( "driver->" kept "\\[[^]]*\\][.A-Za-z0-9_]* *=[^=]" ) ) { return 1 }
        return ( kept == "" )
    }

    function judge(   s, i, p, d, pointer )
    {
        ++functions
        name = substr ( head, 1, index ( head, "(" ) - 1 )
        result = name
        name = last( name )
        sub ( /[^A-Za-z0-9_]*[A-Za-z0-9_]+ *$/, "", result )
        sub ( /^ *(static +)?/, "", result )

        s = substr ( head, index ( head, "(" ) + 1 )
        sub ( /\) *$/, "", s )
        arguments( s )

        if ( block == 0 ) { say( "has no comment block above it" ); return }
        if ( tags !~ /^ @brief / ) { say( "the block does not open with @brief" ) }
        if ( brief !~ /\.$/ ) { say( "@brief is not a sentence ending in a period" ) }
        if ( odd != "" ) { say( "uses" odd ", which is not in the tag set" ) }

        if ( got != wanted ) { say( "documents " got + 0 " parameter(s) and takes " wanted ) }

        for ( i = 1; i <= got && i <= wanted; ++i )
        {
            ++parameters
            p = last( want[ i ] )
            d = way[ i ]
            pointer = ( want[ i ] ~ /\*/ && want[ i ] !~ /\( *\*/ )

            if ( p != called[ i ] ) { say( "parameter " i " is " p " and is documented as " called[ i ] ) }
            else if ( d != "in" && d != "out" && d != "in,out" ) { say( p " has no direction" ) }
            else if ( ! pointer && d != "in" ) { say( p " is a value and is marked [" d "]" ) }
            else if ( pointer && want[ i ] ~ /^ *const / && d != "in" ) { say( p " is const and is marked [" d "]" ) }
            else if ( pointer && want[ i ] !~ /^ *const / && d == "in" && writes( p ) ) { say( p " is written and is marked [in]" ) }
            else if ( p == "driver" && name ~ /Init/ && d != "out" ) { say( "driver is marked [" d "] in an Init" ) }
            else if ( p == "driver" && name !~ /Init/ && d == "out" ) { say( "driver is marked [out] outside an Init" ) }
        }

        if ( result == "void" && returns > 0 ) { say( "returns nothing and has a @return" ) }
        if ( result != "void" && returns != 1 ) { say( "returns a value and has " returns + 0 " @return" ) }
    }

    function forget( )
    {
        block = 0; tags = ""; odd = ""; got = 0; returns = 0; brief = ""; open = 0
        head = ""
    }

    inside == 1 {
        body = body "\n" $0
        if ( $0 == "}" ) { inside = 0; judge( ); forget( ) }
        next
    }

    /^\/\*\*/ { forget( ); comment = 1; block = 1; next }

    comment == 1 {
        if ( $1 == "*" && $2 ~ /^@/ )
        {
            tag = $2
            sub ( /\[.*$/, "", tag )
            tags = tags " " tag " "
            open = 0
            if ( tag == "@brief" ) { brief = $NF; open = 1 }
            else if ( tag == "@return" ) { ++returns }
            else if ( tag == "@param" )
            {
                ++got
                way[ got ] = $2
                sub ( /^@param\[?/, "", way[ got ] )
                sub ( /\]$/, "", way[ got ] )
                called[ got ] = $3
            }
            else if ( tag != "@note" ) { odd = odd " " tag }
        }
        else if ( NF < 2 ) { open = 0 }
        else if ( open == 1 ) { brief = $NF }

        if ( $0 ~ /\*\/ *$/ ) { comment = 0 }
        next
    }

    $0 == "{" && head ~ /\(/ { inside = 1; body = ""; next }
    NF == 0 || /^#/ || /;/ || /^\/[\/*]/ || /^ \*/ { forget( ); next }
    { head = head " " $0 }

    END { print "read " functions + 0 " " parameters + 0 }
    '
done > "$outdir/comments.txt"
wrong=$(grep -c '^WRONG' "$outdir/comments.txt")
functions=$(awk '/^read/ { n += $2 } END { print n + 0 }' "$outdir/comments.txt")
parameters=$(awk '/^read/ { n += $3 } END { print n + 0 }' "$outdir/comments.txt")

if [ "$wrong" -eq 0 ] && [ "$functions" -gt 0 ]; then
    echo "OK  $functions functions are documented as they are written, $parameters parameters"
else
    grep '^WRONG' "$outdir/comments.txt" | sed 's/^WRONG  //'
    echo "FAIL  $wrong comment(s) disagree with the code, over $functions functions"
    failed=$((failed + 1))
fi
echo

# ---------------------------------------------------------------------------
# 7. Licence
# ---------------------------------------------------------------------------
echo "== licence =="

# A module is used by copying its pair out of this tree, and LICENSE does not
# travel with it. So the first two lines of each file name the holder and the
# licence, in the form a licence scanner reads. template/ is held to it as well,
# because that is where the next module comes from.
holder='/* SPDX-FileCopyrightText: Engin Subasi, github.com/enginsubasi */'
licence='/* SPDX-License-Identifier: GPL-3.0-only */'
count=0
bad=0
for f in inc/*/*.h src/*/*.c drv/*.h drv/*.c template/inc/*.h template/src/*.c; do
    count=$((count + 1))
    if [ "$(head -n 2 "$f" | tr -d '\r')" != "$holder
$licence" ]; then
        echo "$f does not open with the two licence lines"
        bad=$((bad + 1))
    fi
done

if [ "$bad" -eq 0 ]; then
    echo "OK  $count files name their licence"
else
    echo "FAIL  $bad of $count file(s) do not name their licence"
    failed=$((failed + 1))
fi
echo

echo "artifacts in $outdir"

if [ "$failed" -eq 0 ]; then
    echo "all checks passed"
else
    echo "$failed check(s) failed"
fi

exit "$failed"
