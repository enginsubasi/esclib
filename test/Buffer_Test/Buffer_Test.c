/*
 * Covers circBuf, both widths.
 *
 * Asserts rather than printing values for a human to compare, so it needs no
 * output.txt and returns non zero on failure. CircularBufferTest already exists
 * and prints; this covers what that one does not reach, which is the whole u8
 * half of the module, both overflow behaviours and the status reporting.
 */

#include <stddef.h>
#include <stdio.h>

#include "circBuf.h"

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

/* --------------------------------------------------------------- u32 init */

static void initCase ( void )
{
    circBufu32_t driver;
    circBufu8_t driver8;
    uint32_t storage[ 4 ];
    uint8_t storage8[ 4 ];

    printf ( "circBufInit\n" );

    check ( "a NULL driver is rejected",
            ( uint8_t ) ( circBufInitu32 ( NULL, storage, 4u, BB_STOP ) == FALSE ) );
    check ( "a NULL buffer is rejected",
            ( uint8_t ) ( circBufInitu32 ( &driver, NULL, 4u, BB_STOP ) == FALSE ) );
    check ( "a zero capacity is rejected",
            ( uint8_t ) ( circBufInitu32 ( &driver, storage, 0u, BB_STOP ) == FALSE ) );
    check ( "a valid init succeeds",
            circBufInitu32 ( &driver, storage, 4u, BB_STOP ) );
    check ( "and the buffer starts empty",
            ( uint8_t ) ( circBufGetStatusu32 ( &driver ) == BS_EMPTY ) );
    check ( "with a length of zero",
            ( uint8_t ) ( circBufGetLengthu32 ( &driver ) == 0u ) );

    check ( "the u8 form rejects a NULL driver",
            ( uint8_t ) ( circBufInitu8 ( NULL, storage8, 4u, BB_STOP ) == FALSE ) );
    check ( "the u8 form rejects a NULL buffer",
            ( uint8_t ) ( circBufInitu8 ( &driver8, NULL, 4u, BB_STOP ) == FALSE ) );
    check ( "the u8 form rejects a zero capacity",
            ( uint8_t ) ( circBufInitu8 ( &driver8, storage8, 0u, BB_STOP ) == FALSE ) );
    check ( "and accepts a valid one",
            circBufInitu8 ( &driver8, storage8, 4u, BB_STOP ) );
    check ( "starting empty",
            ( uint8_t ) ( circBufGetStatusu8 ( &driver8 ) == BS_EMPTY ) );
}

/* ------------------------------------------------------ fill, drain, u32 */

static void fillDrainCase ( void )
{
    circBufu32_t driver;
    uint32_t storage[ 4 ];
    uint32_t value = 0;

    printf ( "circBuf fill and drain, BB_STOP\n" );

    check ( "Init", circBufInitu32 ( &driver, storage, 4u, BB_STOP ) );

    check ( "the first add succeeds", circBufAddu32 ( &driver, 10u ) );
    check ( "the buffer is no longer empty",
            ( uint8_t ) ( circBufGetStatusu32 ( &driver ) == BS_NOTEMPTY ) );
    check ( "and holds one word", ( uint8_t ) ( circBufGetLengthu32 ( &driver ) == 1u ) );

    check ( "second add", circBufAddu32 ( &driver, 20u ) );
    check ( "third add", circBufAddu32 ( &driver, 30u ) );
    check ( "the fourth add fills it", circBufAddu32 ( &driver, 40u ) );
    check ( "the status says so",
            ( uint8_t ) ( circBufGetStatusu32 ( &driver ) == BS_FULL ) );
    check ( "and the length is the capacity",
            ( uint8_t ) ( circBufGetLengthu32 ( &driver ) == 4u ) );

    /* BB_STOP refuses rather than dropping the oldest word. */
    check ( "a fifth add is refused",
            ( uint8_t ) ( circBufAddu32 ( &driver, 50u ) == FALSE ) );
    check ( "and the length did not change",
            ( uint8_t ) ( circBufGetLengthu32 ( &driver ) == 4u ) );

    check ( "the first read succeeds", circBufReadu32 ( &driver, &value ) );
    check ( "and returns the oldest word", ( uint8_t ) ( value == 10u ) );
    check ( "the buffer is no longer full",
            ( uint8_t ) ( circBufGetStatusu32 ( &driver ) == BS_NOTEMPTY ) );
    check ( "and one shorter", ( uint8_t ) ( circBufGetLengthu32 ( &driver ) == 3u ) );

    check ( "second read", circBufReadu32 ( &driver, &value ) );
    check ( "in order", ( uint8_t ) ( value == 20u ) );
    check ( "third read", circBufReadu32 ( &driver, &value ) );
    check ( "still in order", ( uint8_t ) ( value == 30u ) );
    check ( "fourth read", circBufReadu32 ( &driver, &value ) );
    check ( "the last word", ( uint8_t ) ( value == 40u ) );

    check ( "the buffer is empty again",
            ( uint8_t ) ( circBufGetStatusu32 ( &driver ) == BS_EMPTY ) );
    check ( "with a length of zero",
            ( uint8_t ) ( circBufGetLengthu32 ( &driver ) == 0u ) );

    value = 0xDEADu;
    check ( "reading an empty buffer reports failure",
            ( uint8_t ) ( circBufReadu32 ( &driver, &value ) == FALSE ) );
    check ( "and writes zero rather than leaving the caller's variable",
            ( uint8_t ) ( value == 0u ) );

    /* And it works again after being drained, which is where a stale pointer shows. */
    check ( "it accepts a new word after being drained",
            circBufAddu32 ( &driver, 99u ) );
    check ( "read it back", circBufReadu32 ( &driver, &value ) );
    check ( "with the right value", ( uint8_t ) ( value == 99u ) );
}

/* -------------------------------------------------------------- overwrite */

static void overwriteCase ( void )
{
    circBufu32_t driver;
    uint32_t storage[ 3 ];
    uint32_t value = 0;

    printf ( "circBuf BB_OVERWRITE\n" );

    check ( "Init", circBufInitu32 ( &driver, storage, 3u, BB_OVERWRITE ) );

    ( void ) circBufAddu32 ( &driver, 1u );
    ( void ) circBufAddu32 ( &driver, 2u );
    ( void ) circBufAddu32 ( &driver, 3u );

    check ( "the buffer is full", ( uint8_t ) ( circBufGetStatusu32 ( &driver ) == BS_FULL ) );

    /* Overwriting reports success, unlike BB_STOP, and drops the oldest word. */
    check ( "an add past full succeeds", circBufAddu32 ( &driver, 4u ) );
    check ( "and the buffer is still full",
            ( uint8_t ) ( circBufGetStatusu32 ( &driver ) == BS_FULL ) );
    check ( "with the capacity as its length",
            ( uint8_t ) ( circBufGetLengthu32 ( &driver ) == 3u ) );

    /*
     * The oldest word is the one that goes. What is left must still come out
     * oldest first, which is the part a wrong read pointer would break.
     */
    check ( "read one", circBufReadu32 ( &driver, &value ) );
    check ( "the dropped word is gone and 2 is now oldest",
            ( uint8_t ) ( value == 2u ) );
    check ( "read two", circBufReadu32 ( &driver, &value ) );
    check ( "then 3", ( uint8_t ) ( value == 3u ) );
    check ( "read three", circBufReadu32 ( &driver, &value ) );
    check ( "then the word that overwrote", ( uint8_t ) ( value == 4u ) );
    check ( "and the buffer is empty",
            ( uint8_t ) ( circBufGetStatusu32 ( &driver ) == BS_EMPTY ) );

    /* Wrapping many times must not drift the pointers. */
    check ( "Init again", circBufInitu32 ( &driver, storage, 3u, BB_OVERWRITE ) );

    {
        uint32_t i = 0;

        for ( i = 0; i < 100u; ++i )
        {
            ( void ) circBufAddu32 ( &driver, i );
        }
    }

    check ( "after a hundred writes the length is still the capacity",
            ( uint8_t ) ( circBufGetLengthu32 ( &driver ) == 3u ) );
    check ( "read one", circBufReadu32 ( &driver, &value ) );
    check ( "and the three newest words survived, oldest first",
            ( uint8_t ) ( value == 97u ) );
    check ( "read two", circBufReadu32 ( &driver, &value ) );
    check ( "second newest", ( uint8_t ) ( value == 98u ) );
    check ( "read three", circBufReadu32 ( &driver, &value ) );
    check ( "newest", ( uint8_t ) ( value == 99u ) );
}

/* -------------------------------------------------------------- the u8 half */

static void u8Case ( void )
{
    circBufu8_t driver;
    uint8_t storage[ 3 ];
    uint8_t value = 0;
    uint32_t i = 0;

    printf ( "circBuf u8\n" );

    check ( "Init with BB_STOP", circBufInitu8 ( &driver, storage, 3u, BB_STOP ) );

    check ( "add", circBufAddu8 ( &driver, 0x11u ) );
    check ( "length is one", ( uint8_t ) ( circBufGetLengthu8 ( &driver ) == 1u ) );
    check ( "status is not empty",
            ( uint8_t ) ( circBufGetStatusu8 ( &driver ) == BS_NOTEMPTY ) );

    check ( "add", circBufAddu8 ( &driver, 0x22u ) );
    check ( "add fills it", circBufAddu8 ( &driver, 0x33u ) );
    check ( "status is full", ( uint8_t ) ( circBufGetStatusu8 ( &driver ) == BS_FULL ) );
    check ( "an add past full is refused under BB_STOP",
            ( uint8_t ) ( circBufAddu8 ( &driver, 0x44u ) == FALSE ) );

    check ( "read", circBufReadu8 ( &driver, &value ) );
    check ( "oldest first", ( uint8_t ) ( value == 0x11u ) );
    check ( "read", circBufReadu8 ( &driver, &value ) );
    check ( "then the next", ( uint8_t ) ( value == 0x22u ) );
    check ( "read", circBufReadu8 ( &driver, &value ) );
    check ( "then the last", ( uint8_t ) ( value == 0x33u ) );
    check ( "empty again", ( uint8_t ) ( circBufGetStatusu8 ( &driver ) == BS_EMPTY ) );

    value = 0xAAu;
    check ( "reading empty reports failure",
            ( uint8_t ) ( circBufReadu8 ( &driver, &value ) == FALSE ) );
    check ( "and writes zero", ( uint8_t ) ( value == 0u ) );

    /* A byte buffer is the one most likely to see 0xFF, so check it round trips. */
    check ( "Init with BB_OVERWRITE", circBufInitu8 ( &driver, storage, 3u, BB_OVERWRITE ) );
    ( void ) circBufAddu8 ( &driver, 0x00u );
    ( void ) circBufAddu8 ( &driver, 0xFFu );
    check ( "read", circBufReadu8 ( &driver, &value ) );
    check ( "a zero byte survives", ( uint8_t ) ( value == 0x00u ) );
    check ( "read", circBufReadu8 ( &driver, &value ) );
    check ( "and so does 0xFF", ( uint8_t ) ( value == 0xFFu ) );

    check ( "Init once more", circBufInitu8 ( &driver, storage, 3u, BB_OVERWRITE ) );

    for ( i = 0; i < 50u; ++i )
    {
        ( void ) circBufAddu8 ( &driver, ( uint8_t ) i );
    }

    check ( "the u8 form wraps without drifting either",
            ( uint8_t ) ( circBufGetLengthu8 ( &driver ) == 3u ) );
    check ( "read", circBufReadu8 ( &driver, &value ) );
    check ( "and keeps the newest three", ( uint8_t ) ( value == 47u ) );
}

/* ------------------------------------------------------ the i32 width --- */

static void i32Case ( void )
{
    circBufi32_t driver;
    int32_t store[ 4 ];
    int32_t out = 0;
    uint32_t i = 0;
    uint8_t ok = TRUE;

    printf ( "circBuf i32 variant\n" );

    check ( "a NULL driver is rejected",
            ( uint8_t ) ( circBufIniti32 ( NULL, store, 4u, BB_STOP ) == FALSE ) );
    check ( "a NULL buffer is rejected",
            ( uint8_t ) ( circBufIniti32 ( &driver, NULL, 4u, BB_STOP ) == FALSE ) );
    check ( "a zero capacity is rejected",
            ( uint8_t ) ( circBufIniti32 ( &driver, store, 0u, BB_STOP ) == FALSE ) );
    check ( "a full init succeeds",
            circBufIniti32 ( &driver, store, 4u, BB_STOP ) );
    check ( "and it starts empty",
            ( uint8_t ) ( ( circBufGetStatusi32 ( &driver ) == BS_EMPTY ) &&
                          ( circBufGetLengthi32 ( &driver ) == 0u ) ) );

    /*
     * The whole reason this width exists. A ring of signed samples put through
     * the u32 buffer has to be cast on the way in and on the way out, and a
     * wrong cast there is silent: minus one comes back as four thousand
     * million and nothing says so.
     */
    check ( "add minus one", circBufAddi32 ( &driver, -1 ) );
    check ( "add the most negative value there is",
            circBufAddi32 ( &driver, -2147483647 - 1 ) );
    check ( "add the most positive", circBufAddi32 ( &driver, 2147483647 ) );
    check ( "add zero", circBufAddi32 ( &driver, 0 ) );

    check ( "the buffer is full",
            ( uint8_t ) ( ( circBufGetStatusi32 ( &driver ) == BS_FULL ) &&
                          ( circBufGetLengthi32 ( &driver ) == 4u ) ) );
    check ( "and BB_STOP refuses a fifth",
            ( uint8_t ) ( circBufAddi32 ( &driver, 7 ) == FALSE ) );

    check ( "minus one comes back as minus one, not as four thousand million",
            ( uint8_t ) ( ( circBufReadi32 ( &driver, &out ) == TRUE ) &&
                          ( out == -1 ) ) );
    check ( "and the most negative value survives",
            ( uint8_t ) ( ( circBufReadi32 ( &driver, &out ) == TRUE ) &&
                          ( out == ( -2147483647 - 1 ) ) ) );
    check ( "and the most positive",
            ( uint8_t ) ( ( circBufReadi32 ( &driver, &out ) == TRUE ) &&
                          ( out == 2147483647 ) ) );
    check ( "and zero",
            ( uint8_t ) ( ( circBufReadi32 ( &driver, &out ) == TRUE ) &&
                          ( out == 0 ) ) );

    check ( "the buffer is empty again",
            ( uint8_t ) ( circBufGetStatusi32 ( &driver ) == BS_EMPTY ) );
    check ( "and reading it reports nothing",
            ( uint8_t ) ( circBufReadi32 ( &driver, &out ) == FALSE ) );
    check ( "leaving the destination at zero", ( uint8_t ) ( out == 0 ) );

    /* Overwrite, which is the other behaviour and drops the oldest. */
    check ( "re-init for overwrite",
            circBufIniti32 ( &driver, store, 4u, BB_OVERWRITE ) );

    for ( i = 0; i < 6u; ++i )
    {
        ( void ) circBufAddi32 ( &driver, -( int32_t ) i );
    }

    check ( "six negatives into a ring of four leaves it full",
            ( uint8_t ) ( circBufGetLengthi32 ( &driver ) == 4u ) );

    ( void ) circBufReadi32 ( &driver, &out );
    check ( "and the oldest two were overwritten", ( uint8_t ) ( out == -2 ) );

    /*
     * A long run through every offset in the ring, with values that change
     * sign, which is where a width substitution done wrong would show.
     */
    check ( "re-init for the long run",
            circBufIniti32 ( &driver, store, 4u, BB_STOP ) );

    ok = TRUE;

    for ( i = 0; i < 200u; ++i )
    {
        int32_t sent = ( ( i % 2u ) == 0u ) ? ( int32_t ) i : -( int32_t ) i;

        if ( circBufAddi32 ( &driver, sent ) != TRUE )
        {
            ok = FALSE;
        }
        else
        {
            /* Intentionally blank. */
        }

        if ( ( circBufReadi32 ( &driver, &out ) != TRUE ) || ( out != sent ) )
        {
            ok = FALSE;
        }
        else
        {
            /* Intentionally blank. */
        }
    }

    check ( "two hundred round trips of alternating sign, through every offset",
            ok );
}

/*
 * Every width against the same queue written the obvious way: an array that
 * shifts down on a read. Short capacities, both behaviours, and a pattern of
 * adds and reads that takes the two indices through every relation they can
 * have, which is where a ring goes wrong: the length once the writer has
 * wrapped and the reader has not, and an overwrite that wraps either of them.
 */
static void modelCase ( void )
{
    circBufu32_t driveru32;
    circBufu8_t driveru8;
    circBufi32_t driveri32;
    uint32_t storeu32[ 5 ];
    uint8_t storeu8[ 5 ];
    int32_t storei32[ 5 ];
    uint32_t queue[ 5 ] = { 0 };
    uint32_t outu32 = 0;
    uint8_t outu8 = 0;
    int32_t outi32 = 0;
    uint32_t held = 0;
    uint32_t capacity = 0;
    uint32_t step = 0;
    uint32_t i = 0;
    uint32_t state = 1u;
    uint32_t next = 0;
    uint8_t behaviour = 0;
    uint8_t wanted = FALSE;
    uint8_t status = 0;
    uint8_t ok = TRUE;

    printf ( "circBuf, every width against a plain queue\n" );

    for ( behaviour = BB_OVERWRITE; behaviour <= BB_STOP; ++behaviour )
    {
        ok = TRUE;

        for ( capacity = 1u; capacity <= 5u; ++capacity )
        {
            ( void ) circBufInitu32 ( &driveru32, storeu32, capacity, behaviour );
            ( void ) circBufInitu8 ( &driveru8, storeu8, capacity, behaviour );
            ( void ) circBufIniti32 ( &driveri32, storei32, capacity, behaviour );
            held = 0;

            for ( step = 0; step < 2000u; ++step )
            {
                state = ( state * 1103515245u ) + 12345u;

                if ( ( ( state >> 16 ) % 5u ) < 3u )
                {
                    next = ( state >> 20 ) & 0x7Fu;
                    wanted = TRUE;

                    if ( ( held == capacity ) && ( behaviour == BB_STOP ) )
                    {
                        wanted = FALSE;
                    }
                    else
                    {
                        if ( held == capacity )
                        {
                            for ( i = 1u; i < held; ++i )
                            {
                                queue[ i - 1u ] = queue[ i ];
                            }
                            --held;
                        }

                        queue[ held ] = next;
                        ++held;
                    }

                    if ( ( circBufAddu32 ( &driveru32, next ) != wanted ) ||
                         ( circBufAddu8 ( &driveru8, ( uint8_t ) next ) != wanted ) ||
                         ( circBufAddi32 ( &driveri32, -( int32_t ) next ) != wanted ) )
                    {
                        ok = FALSE;
                    }
                }
                else
                {
                    wanted = ( uint8_t ) ( held != 0u );
                    next = 0;

                    if ( wanted == TRUE )
                    {
                        next = queue[ 0 ];
                        for ( i = 1u; i < held; ++i )
                        {
                            queue[ i - 1u ] = queue[ i ];
                        }
                        --held;
                    }

                    if ( ( circBufReadu32 ( &driveru32, &outu32 ) != wanted ) ||
                         ( circBufReadu8 ( &driveru8, &outu8 ) != wanted ) ||
                         ( circBufReadi32 ( &driveri32, &outi32 ) != wanted ) ||
                         ( outu32 != next ) || ( outu8 != next ) ||
                         ( outi32 != -( int32_t ) next ) )
                    {
                        ok = FALSE;
                    }
                }

                status = ( held == 0u ) ? BS_EMPTY :
                                ( ( held == capacity ) ? BS_FULL : BS_NOTEMPTY );

                if ( ( circBufGetLengthu32 ( &driveru32 ) != held ) ||
                     ( circBufGetLengthu8 ( &driveru8 ) != held ) ||
                     ( circBufGetLengthi32 ( &driveri32 ) != held ) ||
                     ( circBufGetStatusu32 ( &driveru32 ) != status ) ||
                     ( circBufGetStatusu8 ( &driveru8 ) != status ) ||
                     ( circBufGetStatusi32 ( &driveri32 ) != status ) )
                {
                    ok = FALSE;
                }
            }
        }

        check ( ( behaviour == BB_STOP ) ? "refusing the newest when full" :
                                           "dropping the oldest when full", ok );
    }
}

int main ( void )
{
    initCase ( );
    printf ( "\n" );
    fillDrainCase ( );
    printf ( "\n" );
    overwriteCase ( );
    printf ( "\n" );
    u8Case ( );
    printf ( "\n" );
    i32Case ( );
    printf ( "\n" );
    modelCase ( );

    printf ( "\n" );

    if ( failures == 0 )
    {
        printf ( "all checks passed\n" );
    }
    else
    {
        printf ( "%u check(s) failed\n", ( unsigned ) failures );
    }

    return ( ( failures == 0 ) ? 0 : 1 );
}
