# Coding Reference

## if and switch Statements

### if
    if ( ( a > b ) || ( c == d ) )
    {
        // Code to be executed.
    }
    else if ( ( e > f ) && ( g == h ) )
    {
        // Code to be executed.
    }
    else
    {
        // Code to be executed.
    }
    
### switch
    switch ( expression )
    {
        case val1:
            // Code to be executed.
        break;
        
        case val2:
            // Code to be executed.
        break;
        
        default:
            // Code to be executed.
        break;
    }

## Loop Statements

### for
    for ( i = 0; i < DEF_SIZE; ++i )
    {
        // Code to be executed.
    }

    for ( i = 0; i < DEF_SIZE; ++i )
    {
        // Code to be executed.
        
        if ( a == b )
        {
            // Only one break expression is acceptable.
            break;
        }
    }

### while
    while ( loopControl == TRUE )
    {
        // Code to be executed.
    }

### do-while
    do
    {
        // Code to be executed.
    } while ( loopControl == TRUE );
    
## array

### Initialization of an array
    uint8_t ar [ SIZE_OF_AR ] = { 0, 0, 0 };

### Allowed Operations on arrays
    Index op. ar [ 2 ] = 5;

### Forbidden Operations on arrays
    Increment on the pointer ++ar;

## API Rules

### Naming
Every exported function starts with its module prefix. C has no namespace and
this library is copied into other projects, so an unprefixed global is a latent
link clash.

    math    basicmath       array   basicarray
    stat    statistic       matrix  basicmatrix
    sort    sort            logic   logic
    search  search          crc16, crc32 already carry theirs

Stateful modules use their own name: maf, emaf, pid, circBuf, comat, comstxetx,
bininp, hysteresis, complex, hc595, hc597, dcMotor.

Width-specific functions take a type suffix.

    mathCalculateMediani32 ( array, length )
    circBufAddu8 ( &driver, byte )

### Init returns a status
Every Init returns uint8_t, TRUE or FALSE, and validates before it writes. On
FALSE the driver is left untouched.

    uint8_t mafInit ( maf_t* driver, float* buffer, uint32_t length, float outputInit )
    {
        uint8_t retVal = FALSE;

        if ( ( driver != NULL ) && ( buffer != NULL ) && ( length != 0 ) )
        {
            /* ... */
            retVal = TRUE;
        }
        else
        {
            retVal = FALSE;
        }

        return ( retVal );
    }

Check the driver pointer, every caller owned pointer, every callback the module
will later call unchecked, and any size or range the module's own code depends
on. Use NULL from stddef.h, never a bare 0.

Range checks are not decoration. pidInit rejects a zero ts because pidControl
divides by it, and the resulting nan compares false against both output bounds,
so it passes through the limiter untouched. comatInit rejects an rxSize below
three because comatReceive stores a byte before it compares the index against
rxSize.

Validation happens at Init and nowhere else. mafIteration, circBufAddu32,
comatReceive, bininpUpdate and pidControl dereference driver without checking
it, on purpose: they run per sample or per byte, often from an ISR, and the
caller already got a yes or no from Init. Do not add per-call NULL checks to
that path.

The exception is a function that takes a new argument capable of breaking a
later invariant. pidChangeCoefficients returns a status because it can install
a zero ts, and pidChangeLimits because it can be handed a NULL driver.

complexInit and complexFromPolar sit outside this contract and return void.
complex_t is a value type, not a driver: it owns no caller storage and no
callbacks.

### const
A parameter the function never writes is declared const T* const. Callers on an
embedded target often hold their data in flash, and without this they have to
cast the qualifier away.

    uint16_t crc16 ( const uint8_t* const array, uint32_t size );
    float mathFindMax ( const float* const array, uint32_t length );

Accessors that only read take a const driver. bininpGetRisingValue,
bininpGetFallingValue, goertzelIsReady, goertzelIsReadyi16, rmsIsReady and
rmsIsReadyi16 do not:
each clears the flag it reports, so each is genuinely in,out.

## Doxygen Comments

### Function comment block
    /**
     * @brief   Adds one word to the circular buffer.
     * @param[in,out] driver  Buffer state.
     * @param[in]     data    Word to store.
     * @return  TRUE when the word was stored, FALSE when the buffer is
     *          full and the behaviour is BB_STOP.
     */
    uint8_t circBufAddu32 ( circBufu32_t* driver, uint32_t data )

### Rules
    A block opens with /** ; a /* block is invisible to Doxygen.
    The tag set is exactly @brief, @param[in], @param[out], @param[in,out], @return, @note.
    @brief is one sentence ending in a period.
    Every parameter carries an explicit direction.
    @return appears on non-void functions only, and never on a void one.
    @note only when it carries real information, otherwise omit it.
    static helpers are documented too, not only public functions.
    A value is [in]. A const pointer is [in]. Any other pointer is [out] or
    [in,out], unless the function only stores it and writes nothing through
    it, which is [in].
    sh scripts/check.sh checks all of this against the code.

### driver parameter direction
    xxxInit                                                     [out]
    xxxUpdate, xxxIteration, xxxControl, xxxReceive,
    xxxEvaluate, xxxAdd, xxxRead, xxxTimeoutCounter,
    xxxChange*                                                  [in,out]
    xxxGetValue, xxxGetOutput, xxxGetLength, xxxGetStatus       [in]

    Exception: bininpGetRisingValue, bininpGetFallingValue,
    goertzelIsReady, goertzelIsReadyi16, rmsIsReady and rmsIsReadyi16 are [in,out], not
    [in], because reading any of them clears the flag it reports. An
    event flag that survived being read would stay TRUE forever after
    the first event.

### File banner
    /* SPDX-FileCopyrightText: Engin Subasi, github.com/enginsubasi */
    /* SPDX-License-Identifier: GPL-3.0-only */
    /**
      ******************************************************************************
      *
      * @file      maf.c
      * @author    Engin Subasi <enginsubasi@gmail.com>, github.com/enginsubasi
      * @version   2.2.1
      * @date      26/04/2020
      *
      * @brief     Moving average filter.
      *
      * @par Device
      * Generic
      *
      * @par History
      * 26/04/2020 Created @n
      * 07/06/2020 Naming style changed @n
      * 24/08/2020 Data type changed from double to float. @n
      * 29/07/2026 The u32 variants declared by maf.h are implemented. @n
      *            They were missing, which broke linking for any caller @n
      *            that used them. @n
      *
      ******************************************************************************
      */

The two licence lines open every header as well. A module leaves this tree as a
pair of files, and `LICENSE` stays behind.

Documentation lives in `.c` files only; headers stay pure declarations.


