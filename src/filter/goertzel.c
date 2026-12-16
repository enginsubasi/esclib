/* SPDX-FileCopyrightText: Engin Subasi, github.com/enginsubasi */
/* SPDX-License-Identifier: GPL-3.0-only */
/**
  ******************************************************************************
  *
  * @file      goertzel.c
  * @author    Engin Subasi <enginsubasi@gmail.com>, github.com/enginsubasi
  * @version   0.2.1
  * @date      15/09/2026
  *
  * @brief     Amplitude of one frequency, measured over a block of samples.
  *
  * @par Device
  * Generic
  *
  * @par History
  * 15/09/2026 Created. @n
  * 15/12/2026 goertzelIniti16, goertzelIterationi16, goertzelIsReadyi16, @n
  *            goertzelGetPoweri16, goertzelGetMagnitudei16 and @n
  *            goertzelReseti16 added, for a part with no FPU. @n
  * 16/12/2026 Licence lines added. No code change. @n
  *
  * @note      This is the other half of biquad's notch. A notch removes a tone
  *            and this measures one: how much 50 Hz is riding on the load cell,
  *            whether the 1633 Hz column tone of a DTMF digit is present, how
  *            far a resonance has drifted. Nothing else in this library answers
  *            that question — a filter tells you what is left after it, not how
  *            much of one frequency went in.
  *
  * @note      The reason this rather than an FFT. An FFT gives every bin and
  *            costs a scratch buffer, a twiddle table and N log N operations to
  *            do it. Goertzel gives one bin for two multiplies and two adds a
  *            sample, with no buffer at all, which is the right shape whenever
  *            the frequency of interest is known in advance — and in an
  *            embedded system it nearly always is. A handful of these in
  *            parallel is still cheaper than one FFT, which is exactly how a
  *            DTMF receiver is built.
  *
  * @note      It is block based rather than continuous, and that is inherent
  *            rather than a simplification: the recurrence accumulates and only
  *            means anything once the whole block has gone through it. The
  *            block finishes inside goertzelIteration and the state is reloaded
  *            there, so a result the main loop fails to collect costs that
  *            result and never the phase — the same rule softtimer's periodic
  *            reload follows.
  *
  * @note      Choosing the block length is the caller's one real decision, and
  *            it is a three way trade. The block has to span at least one
  *            period of the tone for the answer to mean anything, so
  *            blockLength is never usefully below sampleRate divided by
  *            frequency. Longer blocks narrow the bin, which rejects
  *            neighbouring tones better, and they also make the answer slower
  *            and less able to follow a tone that comes and goes. And the
  *            answer is exact only when frequency times blockLength divided by
  *            sampleRate is a whole number, because the block then holds a
  *            whole number of cycles and the bin sits exactly on the tone;
  *            otherwise the usual spectral leakage of a DFT bin applies and the
  *            reading falls low by up to about 36 percent in the worst case.
  *            Picking blockLength to make that ratio an integer costs nothing
  *            and removes the whole effect.
  *
  * @note      The float variant has a limit at low frequencies, and it is the
  *            coefficient. Near two, single precision has no room to say which
  *            small angle it means, and both state words grow as one over the
  *            sine of it. Measured: at 50 Hz sampled at 8 kHz a tone of one
  *            count on 20000 of dc, over 1600 samples, reads as anything from
  *            nothing to one depending on its phase, and at 1 Hz sampled at 48
  *            kHz the coefficient rounds to two exactly, which is dc. Sample
  *            slower, or take the integer variant.
  *
  * @note      The integer variant takes **int16_t**, for rms's reason: the
  *            type is the precondition. The state after n samples cannot pass
  *            the largest sample times n ( n + 1 ) / 2, whatever the signal and
  *            whatever the frequency, because the recurrence weighs a sample k
  *            steps old by sin ( k w ) / sin ( w ) and that never passes k.
  *            With samples of 2^15, a block of at most 65536 and sixteen
  *            fraction bits that is 2^62, so an int64_t holds it and nothing
  *            has to be checked or scaled while it runs. It stops short of
  *            that, at 2^61.5, because the smallest angle a Q30 coefficient can
  *            name is 2^-15 and a block at that angle turns through two
  *            radians, and the half bit is what lets twice a state word fit as
  *            well. The block bound is what goertzelIniti16 enforces. A wider
  *            sample would have to be paid for with a shorter block, which is
  *            why there is no i32 variant.
  *
  * @note      Its coefficient is **Q30 and not Q16**, the one scale in this
  *            library that is not 65536. 2 cos ( w ) never leaves the range
  *            from minus two to two, which is exactly what an int32_t holds in
  *            Q30, and the bits are needed: at 50 Hz sampled at 8 kHz a Q16
  *            coefficient reads an amplitude of ten on 2048 of dc up to ten
  *            percent out, depending on the phase, and the Q30 one within a
  *            hundredth of a percent.
  *            The last bit moves the frequency measured, by at most
  *            blockLength / ( 1.3e10 sin ( w ) ) of a bin, which is below a
  *            hundredth of one anywhere but at a hertz or two.
  *
  * @note      As with biquad's and fir's, the coefficient is a constant in
  *            nearly every use and the compiler works it out:
  *
  *                ( int32_t ) ( 2.0 * cos ( w ) * 1073741824.0 )
  *
  *            with w two pi times the frequency over the sample rate. A caller
  *            who has to make it at run time with no FPU can multiply
  *            cordicCos by 32768, which is the Q16 coefficient above with its
  *            limits, good for a DTMF tone and not for mains at a fast rate.
  *
  * @note      Rounding inside the recurrence is worth at most one Q16 count in
  *            the result at any frequency: an error made at one step is the
  *            same as having been handed a sample wrong by that much. The end
  *            of the block takes the real and imaginary parts apart rather than
  *            using s1^2 + s2^2 - c s1 s2, whose terms cancel at low
  *            frequencies and would not fit 64 bits either. The sum of the two
  *            squares does fit, short of 2^64 by 2^32 with the largest input
  *            there is, because no angle a Q30 coefficient can name adds even
  *            two samples quite in phase.
  *
  ******************************************************************************
  */

#include <math.h>
#include <stddef.h>

#include "goertzel.h"

/*
 * Kept local and single precision, for the reason biquad.c gives: the double
 * M_PI would promote the design arithmetic to double and drag the software
 * double routines in with it on a single precision part.
 */
#define GOERTZEL_PI     3.14159265358979323846f

/*
 * The longest block the integer variant takes. See the banner for where it
 * comes from.
 */
#define GOERTZEL_I16_BLOCK_MAX  65536u

/* Two in the Q30 the integer coefficient is written in. */
#define GOERTZEL_Q30_TWO        0x80000000u

/* One in the Q16 the integer state carries. */
#define GOERTZEL_Q16_ONE        65536

/**
 * @brief   Initializes the detector for one frequency and block length.
 * @param[out] driver       Detector state to initialize.
 * @param[in]  sampleRate   Rate goertzelIteration will be called at, in hertz.
 * @param[in]  frequency    Frequency to measure, in hertz.
 * @param[in]  blockLength  Samples per measurement.
 * @return  TRUE on success, FALSE when driver is NULL, when the frequencies do
 *          not describe a measurable tone, or when blockLength is below two.
 * @note    frequency must stay below half the sample rate, rejected here for
 *          the reason biquad rejects it: above Nyquist the tone is
 *          indistinguishable from its alias and the answer would be about a
 *          frequency the caller did not ask for.
 * @note    blockLength below two is rejected because the recurrence carries two
 *          state words and there is nothing for the second to hold. A block
 *          that is merely too short for the tone is not rejected: it gives a
 *          leaky but real answer rather than a broken one, and only the caller
 *          knows whether that is what it wants. The file banner gives the rule
 *          for choosing one.
 * @note    The coefficient is taken at the frequency asked for, not at the
 *          nearest exact bin. That keeps the reading about the tone the caller
 *          named; the price is the leakage the banner describes when the block
 *          does not hold a whole number of cycles.
 * @note    The scale normalizes the result so that a sine of amplitude one
 *          reads one, whatever the block length. Without it the raw bin grows
 *          with the block and a threshold would have to be recomputed every
 *          time the block length changed.
 */
uint8_t goertzelInit ( goertzel_t* driver, float sampleRate, float frequency, uint32_t blockLength )
{
    uint8_t retVal = FALSE;
    float omega = 0;
    float n = 0;

    if ( ( driver != NULL ) && ( sampleRate > 0 ) && ( frequency > 0 ) &&
            ( frequency < ( sampleRate / 2.0f ) ) && ( blockLength >= 2u ) )
    {
        omega = ( 2.0f * GOERTZEL_PI * frequency ) / sampleRate;

        driver->coeff = 2.0f * cosf ( omega );

        /*
         * The raw bin of a sine of amplitude A over N samples has magnitude
         * A * N / 2, so its square is A * A * N * N / 4. Dividing the square
         * by that puts the reported power at A * A.
         */
        n = ( float ) blockLength;
        driver->scale = 4.0f / ( n * n );

        driver->blockLength = blockLength;

        goertzelReset ( driver );

        retVal = TRUE;
    }
    else
    {
        retVal = FALSE;
    }

    return ( retVal );
}

/**
 * @brief   Feeds one sample into the detector.
 * @param[in,out] driver   Detector state.
 * @param[in]     newData  New sample.
 * @note    Call at the sample rate the detector was initialized for. Like every
 *          other filter here it has no clock, and an irregular period moves the
 *          frequency it is actually measuring.
 * @note    The block completes inside this function: the result is computed,
 *          the ready flag raised and the state cleared for the next block, all
 *          before returning. A caller that never reads the result loses that
 *          result and nothing else, and the blocks stay on their original
 *          boundaries — the same reason softtimer reloads inside its tick
 *          rather than at the read.
 * @note    The squared magnitude is s1 squared plus s2 squared minus the
 *          coefficient times both, which is exact arithmetic that cannot be
 *          negative. In single precision it can come out very slightly below
 *          zero on a block that held almost no signal, and the square root of
 *          that is a nan which would then sit in the output forever. It is
 *          clamped at zero rather than left to propagate.
 */
void goertzelIteration ( goertzel_t* driver, float newData )
{
    float s0 = 0;
    float squared = 0;

    s0 = newData + ( driver->coeff * driver->s1 ) - driver->s2;

    driver->s2 = driver->s1;
    driver->s1 = s0;

    ++driver->count;

    if ( driver->count >= driver->blockLength )
    {
        squared = ( driver->s1 * driver->s1 ) + ( driver->s2 * driver->s2 ) -
                    ( driver->coeff * driver->s1 * driver->s2 );

        if ( squared < 0.0f )
        {
            squared = 0.0f;
        }
        else
        {
            /* Intentionally blank */
        }

        driver->power = squared * driver->scale;

        driver->s1 = 0.0f;
        driver->s2 = 0.0f;
        driver->count = 0;
        driver->ready = TRUE;
    }
    else
    {
        /* Intentionally blank */
    }
}

/**
 * @brief   Reports whether a block has completed since this was last called,
 *          and clears the flag.
 * @param[in,out] driver  Detector state.
 * @return  TRUE when a new result is waiting, FALSE otherwise.
 * @note    This is an accessor that writes, so it takes a non const driver and
 *          is documented [in,out]. bininpGetRisingValue is the other one in
 *          this library and it is the same idea: an event flag that is not
 *          cleared by reading it would read TRUE forever after the first block.
 * @note    Reading the result is separate, so a caller can take the power, the
 *          magnitude, or both, without the flag depending on which.
 */
uint8_t goertzelIsReady ( goertzel_t* driver )
{
    uint8_t retVal = FALSE;

    retVal = driver->ready;

    driver->ready = FALSE;

    return ( retVal );
}

/**
 * @brief   Gets the power of the measured frequency in the last completed
 *          block.
 * @param[in] driver  Detector state.
 * @return  Squared amplitude, so a sine of amplitude one reads one.
 * @note    This is the one to compare a threshold against. It is the square of
 *          goertzelGetMagnitude and needs no square root, which on a part with
 *          no FPU is the difference between a few cycles and a few hundred.
 *          Square the threshold once instead.
 * @note    Zero until the first block completes.
 */
float goertzelGetPower ( const goertzel_t* const driver )
{
    return ( driver->power );
}

/**
 * @brief   Gets the amplitude of the measured frequency in the last completed
 *          block.
 * @param[in] driver  Detector state.
 * @return  Amplitude in the same units as the samples, so a sine of amplitude
 *          one reads one.
 * @note    A square root of goertzelGetPower, computed on every call rather
 *          than stored, because a caller comparing against a threshold should
 *          be using the power and never paying for this at all.
 * @note    Zero until the first block completes.
 */
float goertzelGetMagnitude ( const goertzel_t* const driver )
{
    return ( sqrtf ( driver->power ) );
}

/**
 * @brief   Abandons the block in progress and starts a new one.
 * @param[in,out] driver  Detector state.
 * @note    For a discontinuity the detector should not average across — a gain
 *          change, a channel switch, an input that was disconnected. The
 *          partial block is worthless after one and would otherwise contribute
 *          to the next result.
 * @note    The last result is cleared too, rather than left standing. A stale
 *          power that goertzelGetPower keeps returning after a reset is a trap,
 *          and the ready flag is cleared with it so nothing reads the old value
 *          as new.
 * @note    This does not re-derive the coefficient, so the frequency and block
 *          length are untouched. Changing either is what goertzelInit is for.
 */
void goertzelReset ( goertzel_t* driver )
{
    driver->s1 = 0.0f;
    driver->s2 = 0.0f;
    driver->power = 0.0f;
    driver->count = 0;
    driver->ready = FALSE;
}

/**
 * @brief   Integer square root, rounded down.
 * @param[in] value  Value to take the root of.
 * @return  The largest integer whose square does not exceed value.
 * @note    This is rampSquareRoot duplicated, for the reason interp.c
 *          duplicates searchUpperBound's bracketing loop.
 */
static uint32_t goertzelSquareRoot ( uint64_t value )
{
    uint64_t root = 0u;
    uint64_t rest = value;
    uint64_t bit = ( ( uint64_t ) 1 ) << 62;

    while ( bit != 0u )
    {
        if ( rest >= ( root + bit ) )
        {
            rest = rest - ( root + bit );
            root = ( root >> 1 ) + bit;
        }
        else
        {
            root = root >> 1;
        }

        bit = bit >> 2;
    }

    return ( ( uint32_t ) root );
}

/**
 * @brief   Multiplies a state word by a Q30 factor.
 * @param[in] state   State word.
 * @param[in] factor  Q30 factor, minus two included.
 * @return  The product in the scale of state, rounded to nearest.
 * @note    The full product needs 94 bits, so the two halves of the state word
 *          are multiplied on their own. Each half's product fits 64 bits, and
 *          the sum is at most twice a state word, which the banner's bound
 *          leaves room for.
 * @note    Relies on an arithmetic right shift of a negative value, which
 *          every compiler this library is built with gives.
 */
static int64_t goertzelScale ( int64_t state, int32_t factor )
{
    int64_t high = 0;
    int64_t low = 0;

    high = ( state >> 32 ) * ( int64_t ) factor;
    low = ( ( int64_t ) ( uint32_t ) state ) * ( int64_t ) factor;

    return ( ( high * 4 ) + ( ( low + ( ( int64_t ) 1 << 29 ) ) >> 30 ) );
}

/**
 * @brief   Takes the magnitude of a signed word.
 * @param[in] value  Value, never the most negative one.
 * @return  Its distance from zero.
 */
static uint64_t goertzelMagnitude ( int64_t value )
{
    uint64_t retVal = 0u;

    if ( value < 0 )
    {
        retVal = ( uint64_t ) ( -value );
    }
    else
    {
        retVal = ( uint64_t ) value;
    }

    return ( retVal );
}

/**
 * @brief   Initializes the integer detector for one frequency and block
 *          length.
 * @param[out] driver       Detector state to initialize.
 * @param[in]  coeff        Twice the cosine of the angle the tone turns in one
 *                          sample, in Q30. The banner gives the line.
 * @param[in]  blockLength  Samples per measurement, 2 to 65536.
 * @return  TRUE on success, FALSE when driver is NULL, when blockLength is out
 *          of that range, or when coeff is exactly minus two.
 * @note    Minus two is half the sample rate, which goertzelInit rejects for
 *          being its own alias. Two, which is dc, cannot be written in Q30 and
 *          so needs no check.
 * @note    The sine the block end needs is worked out here from the
 *          coefficient, so a caller cannot hand in a pair that disagree.
 */
uint8_t goertzelIniti16 ( goertzeli16_t* driver, int32_t coeff, uint32_t blockLength )
{
    uint8_t retVal = FALSE;
    uint32_t below = 0u;
    uint32_t above = 0u;

    if ( ( driver != NULL ) && ( coeff != INT32_MIN ) &&
            ( blockLength >= 2u ) && ( blockLength <= GOERTZEL_I16_BLOCK_MAX ) )
    {
        driver->coeff = coeff;

        /*
         * 4 sin^2 is 4 - ( 2 cos )^2, which factors into two less the
         * coefficient times two plus it. Both are exact, and their product is
         * Q60, so its root is twice the sine in Q30. It is kept negative
         * because at a quarter of the sample rate it is exactly two, which
         * Q30 can only write with that sign, and only its square is ever used.
         */
        below = GOERTZEL_Q30_TWO - ( uint32_t ) coeff;
        above = GOERTZEL_Q30_TWO + ( uint32_t ) coeff;
        driver->sine = ( int32_t ) ( -( int64_t ) goertzelSquareRoot (
                                ( uint64_t ) below * ( uint64_t ) above ) );

        driver->blockLength = blockLength;

        goertzelReseti16 ( driver );

        retVal = TRUE;
    }
    else
    {
        retVal = FALSE;
    }

    return ( retVal );
}

/**
 * @brief   Turns a completed block's state into its power.
 * @param[in,out] driver  Detector state.
 * @note    Kept apart from goertzelIterationi16 so the per sample path is
 *          plainly the few lines it is.
 */
static void goertzelFinishi16 ( goertzeli16_t* driver )
{
    uint64_t re = 0u;
    uint64_t im = 0u;

    /*
     * The bin is s1 - s2 ( cos - j sin ), and twice it over the block length
     * is the amplitude, in the Q16 the state carries. Twice is what the
     * coefficient and the stored sine hold already.
     */
    re = goertzelMagnitude ( ( driver->s1 * 2 ) - goertzelScale ( driver->s2, driver->coeff ) );
    im = goertzelMagnitude ( goertzelScale ( driver->s2, driver->sine ) );

    re = re / driver->blockLength;
    im = im / driver->blockLength;

    driver->power = ( re * re ) + ( im * im );
}

/**
 * @brief   Feeds one sample into the integer detector.
 * @param[in,out] driver   Detector state.
 * @param[in]     newData  New sample.
 * @note    Two multiplies and a few 64 bit additions. The divides are at the
 *          block end.
 * @note    The block completes and reloads in here, as in goertzelIteration.
 */
void goertzelIterationi16 ( goertzeli16_t* driver, int16_t newData )
{
    int64_t s0 = 0;

    s0 = goertzelScale ( driver->s1, driver->coeff ) - driver->s2;
    s0 = s0 + ( ( int64_t ) newData * GOERTZEL_Q16_ONE );

    driver->s2 = driver->s1;
    driver->s1 = s0;

    ++driver->count;

    if ( driver->count >= driver->blockLength )
    {
        goertzelFinishi16 ( driver );

        driver->s1 = 0;
        driver->s2 = 0;
        driver->count = 0u;
        driver->ready = TRUE;
    }
    else
    {
        /* Intentionally blank */
    }
}

/**
 * @brief   Reports whether a block has completed since this was last called,
 *          and clears the flag.
 * @param[in,out] driver  Detector state.
 * @return  TRUE when a new result is waiting, FALSE otherwise.
 * @note    Writes to the driver, as goertzelIsReady does.
 */
uint8_t goertzelIsReadyi16 ( goertzeli16_t* driver )
{
    uint8_t retVal = FALSE;

    retVal = driver->ready;

    driver->ready = FALSE;

    return ( retVal );
}

/**
 * @brief   Gets the power of the measured frequency in the last completed
 *          block.
 * @param[in] driver  Detector state.
 * @return  Squared amplitude in Q32, which is the square of the Q16 amplitude.
 * @note    The one to compare with a threshold, and here the difference is a
 *          64 bit root. The threshold is the wanted amplitude in Q16, squared
 *          once as a uint64_t.
 * @note    Zero until the first block completes.
 */
uint64_t goertzelGetPoweri16 ( const goertzeli16_t* const driver )
{
    return ( driver->power );
}

/**
 * @brief   Gets the amplitude of the measured frequency in the last completed
 *          block.
 * @param[in] driver  Detector state.
 * @return  Amplitude in Q16 of the sample's units, rounded down.
 * @note    Unsigned because it is never negative and because a full scale
 *          sample gives up to 65536, which int32_t cannot hold in Q16.
 * @note    The root is taken on every call, for goertzelGetMagnitude's reason.
 * @note    Zero until the first block completes.
 */
uint32_t goertzelGetMagnitudei16 ( const goertzeli16_t* const driver )
{
    return ( goertzelSquareRoot ( driver->power ) );
}

/**
 * @brief   Abandons the block in progress and starts a new one.
 * @param[in,out] driver  Detector state.
 * @note    Drops the standing result and its flag too, as goertzelReset does
 *          and for its reason.
 */
void goertzelReseti16 ( goertzeli16_t* driver )
{
    driver->s1 = 0;
    driver->s2 = 0;
    driver->power = 0u;
    driver->count = 0u;
    driver->ready = FALSE;
}
