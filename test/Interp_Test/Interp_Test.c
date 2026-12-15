/*
 * Table interpolation module test.
 *
 * Asserts rather than printing values for a human to compare, so it needs no
 * output.txt and returns non zero when any check fails.
 *
 * initCase pins the regression this module is most exposed to: a table with
 * two equal x entries. Init must refuse it, because the interpolation divides
 * by the difference between two neighbouring x values. If that reached the
 * arithmetic, interpCalculatei32 would divide by zero and interpCalculate
 * would hand the caller an inf or a nan with nothing downstream to limit it.
 * Every other case in this file passes with that check removed.
 */

#include <stdio.h>
#include <stddef.h>

#include "interp.h"

#define SENTINEL32  0xA5A5A5A5u

static uint32_t failures = 0;

static void check ( const char* what, uint8_t condition )
{
    if ( condition == TRUE )
    {
        printf ( "  PASS  %s\n", what );
    }
    else
    {
        printf ( "  FAIL  %s\n", what );
        ++failures;
    }
}

/*
 * The float variants are compared with a tolerance rather than for equality,
 * the same way ArrayMatrix_Test and ComplexMath_Test do it.
 */
static uint8_t nearly ( float got, float wanted )
{
    uint8_t retVal = FALSE;
    float diff = 0;

    diff = got - wanted;

    if ( diff < 0 )
    {
        diff = -diff;
    }

    if ( diff < 0.0001f )
    {
        retVal = TRUE;
    }
    else
    {
        retVal = FALSE;
    }

    return ( retVal );
}

/*
 * A rejected Init must leave the driver exactly as it found it, so the caller
 * cannot half initialize an interpolator by ignoring the return value.
 *
 * The sentinel for the two pointers is the address of a real array rather
 * than an integer cast to a pointer. A cast would either warn on a 64 bit
 * host or need a width the library does not otherwise use.
 */
static const float sentinelTable[ 2 ] = { 0.0f, 0.0f };
static const int32_t sentinelTablei32[ 2 ] = { 0, 0 };

static void fillSentinel ( interp_t* driver )
{
    driver->xTable = sentinelTable;
    driver->yTable = sentinelTable;
    driver->length = SENTINEL32;
}

static uint8_t isSentinel ( const interp_t* const driver )
{
    uint8_t retVal = FALSE;

    if ( ( driver->xTable == sentinelTable ) &&
         ( driver->yTable == sentinelTable ) &&
         ( driver->length == SENTINEL32 ) )
    {
        retVal = TRUE;
    }
    else
    {
        retVal = FALSE;
    }

    return ( retVal );
}

static void fillSentineli32 ( interpi32_t* driver )
{
    driver->xTable = sentinelTablei32;
    driver->yTable = sentinelTablei32;
    driver->length = SENTINEL32;
}

static uint8_t isSentineli32 ( const interpi32_t* const driver )
{
    uint8_t retVal = FALSE;

    if ( ( driver->xTable == sentinelTablei32 ) &&
         ( driver->yTable == sentinelTablei32 ) &&
         ( driver->length == SENTINEL32 ) )
    {
        retVal = TRUE;
    }
    else
    {
        retVal = FALSE;
    }

    return ( retVal );
}

/* ------------------------------------------------------------- the tables */

/*
 * An NTC shaped curve: x ascends, y descends. The descent is what catches a
 * sign error in the slope, and a table is allowed to look like this because
 * only x has to ascend.
 */
static const float fallingX[ 4 ] = {   0.0f, 10.0f, 20.0f, 40.0f };
static const float fallingY[ 4 ] = { 100.0f, 80.0f, 50.0f,  0.0f };

/* ------------------------------------------------------------- Init guards */

static void initCase ( void )
{
    interp_t driver;
    interpi32_t driveri32;
    static const float descending[ 3 ] = { 10.0f, 5.0f, 0.0f };
    static const float duplicate[ 4 ] = { 0.0f, 10.0f, 10.0f, 20.0f };
    static const int32_t duplicatei32[ 4 ] = { 0, 10, 10, 20 };
    static const float yAny[ 4 ] = { 0.0f, 1.0f, 2.0f, 3.0f };
    static const int32_t yAnyi32[ 4 ] = { 0, 1, 2, 3 };

    printf ( "interp Init guards\n" );

    fillSentinel ( &driver );

    check ( "a NULL driver is rejected",
            ( uint8_t ) ( interpInit ( NULL, fallingX, fallingY, 4u ) == FALSE ) );

    check ( "a NULL x table is rejected",
            ( uint8_t ) ( interpInit ( &driver, NULL, fallingY, 4u ) == FALSE ) );
    check ( "and the driver was left alone", isSentinel ( &driver ) );

    check ( "a NULL y table is rejected",
            ( uint8_t ) ( interpInit ( &driver, fallingX, NULL, 4u ) == FALSE ) );
    check ( "and the driver was left alone", isSentinel ( &driver ) );

    check ( "a length of zero is rejected",
            ( uint8_t ) ( interpInit ( &driver, fallingX, fallingY, 0u ) == FALSE ) );
    check ( "a length of one is rejected, one point spans no interval",
            ( uint8_t ) ( interpInit ( &driver, fallingX, fallingY, 1u ) == FALSE ) );
    check ( "and the driver was left alone", isSentinel ( &driver ) );

    check ( "a descending x table is rejected",
            ( uint8_t ) ( interpInit ( &driver, descending, yAny, 3u ) == FALSE ) );
    check ( "and the driver was left alone", isSentinel ( &driver ) );

    /*
     * The pinned regression. A repeated x makes the divisor zero, and nothing
     * downstream of the division would catch it.
     */
    check ( "a duplicated x is rejected, it would zero the divisor",
            ( uint8_t ) ( interpInit ( &driver, duplicate, yAny, 4u ) == FALSE ) );
    check ( "and the driver was left alone", isSentinel ( &driver ) );

    check ( "a two entry table is the shortest accepted",
            interpInit ( &driver, fallingX, fallingY, 2u ) );
    check ( "a well formed table is accepted",
            interpInit ( &driver, fallingX, fallingY, 4u ) );
    check ( "and the x table was stored",
            ( uint8_t ) ( driver.xTable == fallingX ) );
    check ( "and the y table was stored",
            ( uint8_t ) ( driver.yTable == fallingY ) );
    check ( "and the length was stored", ( uint8_t ) ( driver.length == 4u ) );

    fillSentineli32 ( &driveri32 );

    check ( "the i32 Init rejects a NULL driver",
            ( uint8_t ) ( interpIniti32 ( NULL, duplicatei32, yAnyi32, 4u ) == FALSE ) );
    check ( "the i32 Init rejects either table missing and a length of one",
            ( uint8_t ) ( ( interpIniti32 ( &driveri32, NULL, yAnyi32, 4u ) == FALSE ) &&
                          ( interpIniti32 ( &driveri32, yAnyi32, NULL, 4u ) == FALSE ) &&
                          ( interpIniti32 ( &driveri32, yAnyi32, yAnyi32, 1u ) == FALSE ) ) );
    check ( "the i32 Init rejects a duplicated x",
            ( uint8_t ) ( interpIniti32 ( &driveri32, duplicatei32, yAnyi32, 4u ) == FALSE ) );
    check ( "and the i32 driver was left alone", isSentineli32 ( &driveri32 ) );
}

/* ---------------------------------------------------- float compute path */

/*
 * At every table x the answer must be that x's own y exactly, including both
 * ends where the clamp takes over from the interpolation.
 */
static void nodeCase ( void )
{
    interp_t driver;

    printf ( "interp at the table nodes\n" );

    check ( "init", interpInit ( &driver, fallingX, fallingY, 4u ) );

    check ( "the first node", nearly ( interpCalculate ( &driver, 0.0f ), 100.0f ) );
    check ( "an interior node", nearly ( interpCalculate ( &driver, 10.0f ), 80.0f ) );
    check ( "the other interior node", nearly ( interpCalculate ( &driver, 20.0f ), 50.0f ) );
    check ( "the last node", nearly ( interpCalculate ( &driver, 40.0f ), 0.0f ) );
}

/*
 * Halfway between two nodes the answer is the mean of their y values, which
 * holds whichever way y runs. The slope here is negative throughout, so a
 * sign error in the interpolation shows up immediately.
 */
static void betweenCase ( void )
{
    interp_t driver;
    static const float risingX[ 3 ] = { -10.0f, 0.0f, 10.0f };
    static const float risingY[ 3 ] = {  -1.0f, 0.0f,  3.0f };

    printf ( "interp between the nodes\n" );

    check ( "init", interpInit ( &driver, fallingX, fallingY, 4u ) );

    check ( "halfway across the first interval is the mean of its ends",
            nearly ( interpCalculate ( &driver, 5.0f ), 90.0f ) );
    check ( "halfway across the last interval is the mean of its ends",
            nearly ( interpCalculate ( &driver, 30.0f ), 25.0f ) );
    check ( "a quarter of the way across the last interval",
            nearly ( interpCalculate ( &driver, 25.0f ), 37.5f ) );
    check ( "the interval widths differ and each is used on its own",
            nearly ( interpCalculate ( &driver, 15.0f ), 65.0f ) );

    check ( "init an ascending y table",
            interpInit ( &driver, risingX, risingY, 3u ) );

    check ( "a rising slope on the far interval",
            nearly ( interpCalculate ( &driver, 5.0f ), 1.5f ) );
    check ( "a rising slope on the near interval, across zero",
            nearly ( interpCalculate ( &driver, -5.0f ), -0.5f ) );
}

/*
 * Past either end the value is held at the end rather than extrapolated, and
 * interpInRange is the separate question of whether that happened. Clamping
 * is an answer here, not an error, which is why interpCalculate returns the
 * value directly and the range question is asked apart from it.
 */
static void clampCase ( void )
{
    interp_t driver;

    printf ( "interp clamping and range\n" );

    check ( "init", interpInit ( &driver, fallingX, fallingY, 4u ) );

    check ( "below the first x the first y is held",
            nearly ( interpCalculate ( &driver, -5.0f ), 100.0f ) );
    check ( "far below the first x the first y is still held",
            nearly ( interpCalculate ( &driver, -1000.0f ), 100.0f ) );
    check ( "above the last x the last y is held",
            nearly ( interpCalculate ( &driver, 100.0f ), 0.0f ) );

    check ( "the first x is in range",
            ( uint8_t ) ( interpInRange ( &driver, 0.0f ) == TRUE ) );
    check ( "the last x is in range, the endpoints are included",
            ( uint8_t ) ( interpInRange ( &driver, 40.0f ) == TRUE ) );
    check ( "an interior x is in range",
            ( uint8_t ) ( interpInRange ( &driver, 20.0f ) == TRUE ) );
    check ( "just below the first x is out of range",
            ( uint8_t ) ( interpInRange ( &driver, -0.1f ) == FALSE ) );
    check ( "just above the last x is out of range",
            ( uint8_t ) ( interpInRange ( &driver, 40.1f ) == FALSE ) );
}

/* -------------------------------------------------- integer compute path */

/*
 * The integer variant is for parts with no FPU, the same reason emaf carries
 * an i32 width. It behaves like the float one at the nodes, between them and
 * past the ends.
 */
static void integerCase ( void )
{
    interpi32_t driver;
    static const int32_t xTable[ 4 ] = {   0, 10, 20, 40 };
    static const int32_t yTable[ 4 ] = { 100, 80, 50,  0 };

    printf ( "interp integer path\n" );

    check ( "init", interpIniti32 ( &driver, xTable, yTable, 4u ) );

    check ( "the first node", ( uint8_t ) ( interpCalculatei32 ( &driver, 0 ) == 100 ) );
    check ( "an interior node", ( uint8_t ) ( interpCalculatei32 ( &driver, 20 ) == 50 ) );
    check ( "the last node", ( uint8_t ) ( interpCalculatei32 ( &driver, 40 ) == 0 ) );

    check ( "halfway across the first interval",
            ( uint8_t ) ( interpCalculatei32 ( &driver, 5 ) == 90 ) );
    check ( "halfway across the last interval",
            ( uint8_t ) ( interpCalculatei32 ( &driver, 30 ) == 25 ) );

    check ( "below the first x the first y is held",
            ( uint8_t ) ( interpCalculatei32 ( &driver, -5 ) == 100 ) );
    check ( "above the last x the last y is held",
            ( uint8_t ) ( interpCalculatei32 ( &driver, 1000 ) == 0 ) );

    check ( "the first x is in range",
            ( uint8_t ) ( interpInRangei32 ( &driver, 0 ) == TRUE ) );
    check ( "the last x is in range",
            ( uint8_t ) ( interpInRangei32 ( &driver, 40 ) == TRUE ) );
    check ( "one below the first x is out of range",
            ( uint8_t ) ( interpInRangei32 ( &driver, -1 ) == FALSE ) );
    check ( "one above the last x is out of range",
            ( uint8_t ) ( interpInRangei32 ( &driver, 41 ) == FALSE ) );
}

/*
 * Two things only the integer path can get wrong.
 *
 * The division rounds to nearest rather than truncating toward zero. Both
 * tables below put the exact answer on a half, and truncation and rounding
 * disagree there by one in each direction.
 *
 * The intermediates are all int64_t, subtractions included. The wide table
 * spans nearly the whole int32_t range, so its denominator alone is
 * 4000000000 and overflows an int32_t before the multiply is even reached.
 */
static void integerEdgeCase ( void )
{
    interpi32_t driver;
    static const int32_t halfX[ 2 ] = { 0, 2 };
    static const int32_t halfUp[ 2 ] = { 0, 1 };
    static const int32_t halfDown[ 2 ] = { 0, -1 };
    static const int32_t wideX[ 2 ] = { -2000000000, 2000000000 };
    static const int32_t wideY[ 2 ] = { 0, 1000 };
    static const int32_t broadX[ 2 ] = { -1600000000, 1600000000 };
    static const int32_t broadY[ 2 ] = { 1600000000, -1600000000 };
    static const int32_t fullX[ 2 ] = { -2147483647 - 1, 2147483647 };
    static const int32_t fullY[ 2 ] = { 2147483647, -2147483647 - 1 };

    printf ( "interp integer rounding and width\n" );

    check ( "init a table whose midpoint answer is one half",
            interpIniti32 ( &driver, halfX, halfUp, 2u ) );
    check ( "a positive half rounds away from zero, it does not truncate",
            ( uint8_t ) ( interpCalculatei32 ( &driver, 1 ) == 1 ) );

    check ( "init the same table with a descending y",
            interpIniti32 ( &driver, halfX, halfDown, 2u ) );
    check ( "a negative half rounds away from zero too",
            ( uint8_t ) ( interpCalculatei32 ( &driver, 1 ) == -1 ) );

    check ( "init a table spanning nearly the whole int32 range",
            interpIniti32 ( &driver, wideX, wideY, 2u ) );
    check ( "the midpoint is exact, so the intermediates were not 32 bit",
            ( uint8_t ) ( interpCalculatei32 ( &driver, 0 ) == 500 ) );

    /*
     * Both axes as wide as int32_t allows. The numerator is then just under
     * 2^64, which fits in uint64_t and not in int64_t: past the middle of this
     * table the answer used to come back from the other end of it.
     */
    check ( "init a table as wide as int32 on both axes",
            interpIniti32 ( &driver, fullX, fullX, 2u ) );
    check ( "y equal to x holds near the top of it",
            ( uint8_t ) ( ( interpCalculatei32 ( &driver, 2147483646 ) == 2147483646 ) &&
                          ( interpCalculatei32 ( &driver, 2000000000 ) == 2000000000 ) ) );
    check ( "and near the bottom and the middle",
            ( uint8_t ) ( ( interpCalculatei32 ( &driver, -2000000000 ) == -2000000000 ) &&
                          ( interpCalculatei32 ( &driver, 1 ) == 1 ) ) );

    /*
     * The same thing at 3.2e9, where the product wraps by an amount that is
     * nowhere near a multiple of 2^32. At the full width above it nearly is,
     * so the error there can be as small as one.
     */
    check ( "init a table 3.2e9 wide on both axes",
            interpIniti32 ( &driver, broadX, broadX, 2u ) );
    check ( "y equal to x holds near the top of that one",
            ( uint8_t ) ( interpCalculatei32 ( &driver, 1500000000 ) == 1500000000 ) );
    check ( "init it descending",
            interpIniti32 ( &driver, broadX, broadY, 2u ) );
    check ( "and y equal to minus x holds there",
            ( uint8_t ) ( interpCalculatei32 ( &driver, 1500000000 ) == -1500000000 ) );

    check ( "init the full width table descending",
            interpIniti32 ( &driver, fullX, fullY, 2u ) );
    check ( "y equal to minus one less x holds there too",
            ( uint8_t ) ( ( interpCalculatei32 ( &driver, 2147483646 ) == -2147483647 ) &&
                          ( interpCalculatei32 ( &driver, -2000000000 ) == 1999999999 ) ) );
}

int main ( void )
{
    initCase ( );

    printf ( "\n" );
    nodeCase ( );
    printf ( "\n" );
    betweenCase ( );
    printf ( "\n" );
    clampCase ( );

    printf ( "\n" );
    integerCase ( );
    printf ( "\n" );
    integerEdgeCase ( );

    printf ( "\n" );

    if ( failures == 0 )
    {
        printf ( "all checks passed\n" );
    }
    else
    {
        printf ( "%lu check(s) failed\n", ( unsigned long ) failures );
    }

    return ( ( failures == 0 ) ? 0 : 1 );
}
