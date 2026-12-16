/* SPDX-FileCopyrightText: Engin Subasi, github.com/enginsubasi */
/* SPDX-License-Identifier: GPL-3.0-only */
/**
  ******************************************************************************
  *
  * @file      pack.c
  * @author    Engin Subasi <enginsubasi@gmail.com>, github.com/enginsubasi
  * @version   0.2.1
  * @date      15/09/2026
  *
  * @brief     Multi byte values to and from a byte buffer, either endianness.
  *
  * @par Device
  * Generic
  *
  * @par History
  * 15/09/2026 Created. @n
  * 15/12/2026 packPutBitsU32be, packPutBitsU32le, packGetBitsU32be, @n
  *            packGetBitsU32le, packGetBitsI32be and packGetBitsI32le @n
  *            added, for fields that are not whole bytes. @n
  * 16/12/2026 Licence lines added. No code change. @n
  *
  * @note      This is the line every protocol in this tree leaves to its
  *            caller. comstxetx hands over a payload of bytes and comat a
  *            string of them; turning four of those into a reading is the
  *            caller's problem, and it is the problem that gets written by hand
  *            in every project and got wrong in a good half of them.
  *
  * @note      Nothing here casts a buffer pointer to a wider type. The obvious
  *            two liner, taking the address of a byte and reading it as a
  *            uint32_t, is wrong three ways at once: it assumes the machine's
  *            endianness matches the wire's, it assumes a byte four along is
  *            aligned for a word access, and it is a strict aliasing violation
  *            that a modern compiler is entitled to reorder around. A Cortex-M0
  *            faults on the second. These functions shift bytes, which has none
  *            of those properties and costs a handful of instructions.
  *
  * @note      There are no signed writers, and that is not an oversight.
  *            Converting a signed value to an unsigned one of the same width is
  *            fully defined in C — it wraps modulo two to the width — so
  *            packPutU16be with a cast at the call site is already correct and
  *            portable. The reverse is not: converting an out of range unsigned
  *            value to a signed type is implementation defined before C23, which
  *            is exactly why the signed readers exist and do the sign extension
  *            by arithmetic instead.
  *
  * @note      The 24 bit readers have no writers for the same kind of reason.
  *            Twenty four bit values come off converters — an HX711 load cell
  *            amplifier, an ADS1256, a 24 bit audio codec — and nothing sends
  *            them. Sign extending twenty four bits into thirty two is the
  *            single most reliably botched operation in this area, because
  *            there is no C type to do it for you.
  *
  * @note      No function here checks the buffer pointer or the index against a
  *            length. That matches crc16, checksum and every other stateless
  *            function in the library: they run per packet, the caller owns the
  *            buffer and knows its size, and a length argument that every call
  *            site passes correctly buys nothing. The index is a byte offset,
  *            and the value occupies index through index plus its width minus
  *            one.
  *
  * @note      The Bits functions take a **bit offset** and a width of one to
  *            thirty two, for a field that is not a whole number of bytes or
  *            does not start on one: two twelve bit samples packed into three
  *            bytes, an eighteen or twenty bit converter, a CAN signal. be and
  *            le here name the order of the bits and not only of the bytes, and
  *            the two go together in every format that uses them.
  *
  *                be  bit 0 is the top bit of the first byte, and the field
  *                    travels top bit first. A converter shifting out on SPI.
  *                le  bit 0 is the bottom bit of the first byte, and the field
  *                    travels bottom bit first. A CAN signal in Intel order, a
  *                    USB HID report.
  *
  *            On a byte boundary and at 16, 24 or 32 bits they agree with the
  *            readers above, which are what to use there. A Motorola CAN
  *            signal is be, but a DBC file numbers its bits another way: from
  *            the bottom of each byte, and giving the field's top bit. From
  *            that start bit s, the offset here is s with its low three bits
  *            inverted, s ^ 7.
  *
  * @note      They go a byte at a time, so they touch the bytes the field
  *            occupies and no other. The usual short version reads four or five
  *            bytes and shifts, which is fine until the field is the last thing
  *            in the buffer. A writer leaves every bit outside the field alone,
  *            and ignores any bit of the value above the width, so a negative
  *            value goes in through a cast here as well.
  *
  ******************************************************************************
  */

#include "pack.h"

/**
 * @brief   Writes a 16 bit value into a buffer, most significant byte first.
 * @param[out] buffer  Destination buffer.
 * @param[in]  index   Byte offset of the first of the two bytes.
 * @param[in]  value   Value to write.
 * @note    Big endian is network byte order, and is what MODBUS, most sensor
 *          registers and almost every published binary protocol use.
 * @note    Pass a signed value through a cast: the conversion to uint16_t is
 *          defined to wrap, so packPutU16be ( b, 0, ( uint16_t ) reading ) is
 *          correct for a negative reading.
 */
void packPutU16be ( uint8_t* const buffer, uint32_t index, uint16_t value )
{
    buffer[ index ]         = ( uint8_t ) ( ( value >> 8 ) & 0xFFu );
    buffer[ index + 1u ]    = ( uint8_t ) ( value & 0xFFu );
}

/**
 * @brief   Writes a 16 bit value into a buffer, least significant byte first.
 * @param[out] buffer  Destination buffer.
 * @param[in]  index   Byte offset of the first of the two bytes.
 * @param[in]  value   Value to write.
 * @note    Little endian is what a memory dump of an ARM or an x86 looks like,
 *          and what a protocol designed around one of those tends to use.
 */
void packPutU16le ( uint8_t* const buffer, uint32_t index, uint16_t value )
{
    buffer[ index ]         = ( uint8_t ) ( value & 0xFFu );
    buffer[ index + 1u ]    = ( uint8_t ) ( ( value >> 8 ) & 0xFFu );
}

/**
 * @brief   Writes a 32 bit value into a buffer, most significant byte first.
 * @param[out] buffer  Destination buffer.
 * @param[in]  index   Byte offset of the first of the four bytes.
 * @param[in]  value   Value to write.
 */
void packPutU32be ( uint8_t* const buffer, uint32_t index, uint32_t value )
{
    buffer[ index ]         = ( uint8_t ) ( ( value >> 24 ) & 0xFFu );
    buffer[ index + 1u ]    = ( uint8_t ) ( ( value >> 16 ) & 0xFFu );
    buffer[ index + 2u ]    = ( uint8_t ) ( ( value >> 8 ) & 0xFFu );
    buffer[ index + 3u ]    = ( uint8_t ) ( value & 0xFFu );
}

/**
 * @brief   Writes a 32 bit value into a buffer, least significant byte first.
 * @param[out] buffer  Destination buffer.
 * @param[in]  index   Byte offset of the first of the four bytes.
 * @param[in]  value   Value to write.
 */
void packPutU32le ( uint8_t* const buffer, uint32_t index, uint32_t value )
{
    buffer[ index ]         = ( uint8_t ) ( value & 0xFFu );
    buffer[ index + 1u ]    = ( uint8_t ) ( ( value >> 8 ) & 0xFFu );
    buffer[ index + 2u ]    = ( uint8_t ) ( ( value >> 16 ) & 0xFFu );
    buffer[ index + 3u ]    = ( uint8_t ) ( ( value >> 24 ) & 0xFFu );
}

/**
 * @brief   Reads a 16 bit value from a buffer, most significant byte first.
 * @param[in] buffer  Source buffer.
 * @param[in] index   Byte offset of the first of the two bytes.
 * @return  The value.
 * @note    Each byte is widened before it is shifted. Shifting a uint8_t left
 *          promotes it to int first, which is fine at eight bits and is not at
 *          twenty four, so the same form is written everywhere here rather than
 *          only where it matters.
 */
uint16_t packGetU16be ( const uint8_t* const buffer, uint32_t index )
{
    uint16_t retVal = 0;

    retVal = ( uint16_t ) ( ( ( uint16_t ) buffer[ index ] ) << 8 );
    retVal = ( uint16_t ) ( retVal | ( ( uint16_t ) buffer[ index + 1u ] ) );

    return ( retVal );
}

/**
 * @brief   Reads a 16 bit value from a buffer, least significant byte first.
 * @param[in] buffer  Source buffer.
 * @param[in] index   Byte offset of the first of the two bytes.
 * @return  The value.
 */
uint16_t packGetU16le ( const uint8_t* const buffer, uint32_t index )
{
    uint16_t retVal = 0;

    retVal = ( uint16_t ) ( ( ( uint16_t ) buffer[ index + 1u ] ) << 8 );
    retVal = ( uint16_t ) ( retVal | ( ( uint16_t ) buffer[ index ] ) );

    return ( retVal );
}

/**
 * @brief   Reads a 32 bit value from a buffer, most significant byte first.
 * @param[in] buffer  Source buffer.
 * @param[in] index   Byte offset of the first of the four bytes.
 * @return  The value.
 */
uint32_t packGetU32be ( const uint8_t* const buffer, uint32_t index )
{
    uint32_t retVal = 0;

    retVal = ( ( uint32_t ) buffer[ index ] ) << 24;
    retVal = retVal | ( ( ( uint32_t ) buffer[ index + 1u ] ) << 16 );
    retVal = retVal | ( ( ( uint32_t ) buffer[ index + 2u ] ) << 8 );
    retVal = retVal | ( ( uint32_t ) buffer[ index + 3u ] );

    return ( retVal );
}

/**
 * @brief   Reads a 32 bit value from a buffer, least significant byte first.
 * @param[in] buffer  Source buffer.
 * @param[in] index   Byte offset of the first of the four bytes.
 * @return  The value.
 */
uint32_t packGetU32le ( const uint8_t* const buffer, uint32_t index )
{
    uint32_t retVal = 0;

    retVal = ( ( uint32_t ) buffer[ index + 3u ] ) << 24;
    retVal = retVal | ( ( ( uint32_t ) buffer[ index + 2u ] ) << 16 );
    retVal = retVal | ( ( ( uint32_t ) buffer[ index + 1u ] ) << 8 );
    retVal = retVal | ( ( uint32_t ) buffer[ index ] );

    return ( retVal );
}

/**
 * @brief   Reads a signed 16 bit value from a buffer, most significant byte
 *          first.
 * @param[in] buffer  Source buffer.
 * @param[in] index   Byte offset of the first of the two bytes.
 * @return  The value, sign extended.
 * @note    The sign extension is done by subtraction rather than by casting the
 *          unsigned result to int16_t. That cast is implementation defined
 *          before C23 when the value does not fit, which is every negative one,
 *          and this library does not rely on what a particular compiler happens
 *          to do there. Subtracting 65536 from anything at or above 0x8000 is
 *          two's complement by arithmetic, defined everywhere.
 */
int16_t packGetI16be ( const uint8_t* const buffer, uint32_t index )
{
    int16_t retVal = 0;
    uint16_t raw = 0;

    raw = packGetU16be ( buffer, index );

    if ( raw < 0x8000u )
    {
        retVal = ( int16_t ) raw;
    }
    else
    {
        retVal = ( int16_t ) ( ( ( int32_t ) raw ) - 65536 );
    }

    return ( retVal );
}

/**
 * @brief   Reads a signed 16 bit value from a buffer, least significant byte
 *          first.
 * @param[in] buffer  Source buffer.
 * @param[in] index   Byte offset of the first of the two bytes.
 * @return  The value, sign extended.
 */
int16_t packGetI16le ( const uint8_t* const buffer, uint32_t index )
{
    int16_t retVal = 0;
    uint16_t raw = 0;

    raw = packGetU16le ( buffer, index );

    if ( raw < 0x8000u )
    {
        retVal = ( int16_t ) raw;
    }
    else
    {
        retVal = ( int16_t ) ( ( ( int32_t ) raw ) - 65536 );
    }

    return ( retVal );
}

/**
 * @brief   Reads a signed 32 bit value from a buffer, most significant byte
 *          first.
 * @param[in] buffer  Source buffer.
 * @param[in] index   Byte offset of the first of the four bytes.
 * @return  The value, sign extended.
 * @note    The subtraction is carried in int64_t, because the constant it
 *          subtracts does not fit in int32_t. This is the same reason
 *          interpCalculatei32 and mathMapi32 widen their intermediates.
 */
int32_t packGetI32be ( const uint8_t* const buffer, uint32_t index )
{
    int32_t retVal = 0;
    uint32_t raw = 0;

    raw = packGetU32be ( buffer, index );

    if ( raw < 0x80000000u )
    {
        retVal = ( int32_t ) raw;
    }
    else
    {
        retVal = ( int32_t ) ( ( ( int64_t ) raw ) - ( ( ( int64_t ) 1 ) << 32 ) );
    }

    return ( retVal );
}

/**
 * @brief   Reads a signed 32 bit value from a buffer, least significant byte
 *          first.
 * @param[in] buffer  Source buffer.
 * @param[in] index   Byte offset of the first of the four bytes.
 * @return  The value, sign extended.
 */
int32_t packGetI32le ( const uint8_t* const buffer, uint32_t index )
{
    int32_t retVal = 0;
    uint32_t raw = 0;

    raw = packGetU32le ( buffer, index );

    if ( raw < 0x80000000u )
    {
        retVal = ( int32_t ) raw;
    }
    else
    {
        retVal = ( int32_t ) ( ( ( int64_t ) raw ) - ( ( ( int64_t ) 1 ) << 32 ) );
    }

    return ( retVal );
}

/**
 * @brief   Reads a 24 bit value from a buffer, most significant byte first.
 * @param[in] buffer  Source buffer.
 * @param[in] index   Byte offset of the first of the three bytes.
 * @return  The value, in the low twenty four bits of a uint32_t.
 * @note    Twenty four bits is a converter width rather than a protocol width,
 *          which is why this reads and nothing here writes. An HX711, an
 *          ADS1256 and a 24 bit codec all produce three bytes per sample.
 */
uint32_t packGetU24be ( const uint8_t* const buffer, uint32_t index )
{
    uint32_t retVal = 0;

    retVal = ( ( uint32_t ) buffer[ index ] ) << 16;
    retVal = retVal | ( ( ( uint32_t ) buffer[ index + 1u ] ) << 8 );
    retVal = retVal | ( ( uint32_t ) buffer[ index + 2u ] );

    return ( retVal );
}

/**
 * @brief   Reads a 24 bit value from a buffer, least significant byte first.
 * @param[in] buffer  Source buffer.
 * @param[in] index   Byte offset of the first of the three bytes.
 * @return  The value, in the low twenty four bits of a uint32_t.
 */
uint32_t packGetU24le ( const uint8_t* const buffer, uint32_t index )
{
    uint32_t retVal = 0;

    retVal = ( ( uint32_t ) buffer[ index + 2u ] ) << 16;
    retVal = retVal | ( ( ( uint32_t ) buffer[ index + 1u ] ) << 8 );
    retVal = retVal | ( ( uint32_t ) buffer[ index ] );

    return ( retVal );
}

/**
 * @brief   Reads a signed 24 bit value from a buffer, most significant byte
 *          first.
 * @param[in] buffer  Source buffer.
 * @param[in] index   Byte offset of the first of the three bytes.
 * @return  The value, sign extended into a full int32_t.
 * @note    This is the function the module is really for. There is no
 *          twenty four bit type, so nothing in C sign extends this for you, and
 *          the hand written version that forgets to is the classic load cell
 *          bug: readings work perfectly until the tare goes slightly negative
 *          and the value jumps to sixteen million.
 * @note    The threshold is 0x800000 and the subtraction is 0x1000000, the same
 *          two's complement arithmetic the sixteen and thirty two bit readers
 *          use. Both fit in int32_t here, so no int64_t is needed.
 */
int32_t packGetI24be ( const uint8_t* const buffer, uint32_t index )
{
    int32_t retVal = 0;
    uint32_t raw = 0;

    raw = packGetU24be ( buffer, index );

    if ( raw < 0x800000u )
    {
        retVal = ( int32_t ) raw;
    }
    else
    {
        retVal = ( int32_t ) raw - 16777216;
    }

    return ( retVal );
}

/**
 * @brief   Reads a signed 24 bit value from a buffer, least significant byte
 *          first.
 * @param[in] buffer  Source buffer.
 * @param[in] index   Byte offset of the first of the three bytes.
 * @return  The value, sign extended into a full int32_t.
 */
int32_t packGetI24le ( const uint8_t* const buffer, uint32_t index )
{
    int32_t retVal = 0;
    uint32_t raw = 0;

    raw = packGetU24le ( buffer, index );

    if ( raw < 0x800000u )
    {
        retVal = ( int32_t ) raw;
    }
    else
    {
        retVal = ( int32_t ) raw - 16777216;
    }

    return ( retVal );
}

/**
 * @brief   Builds a mask of the lowest bits of a word.
 * @param[in] width  How many, 0 to 32.
 * @return  That many ones, at the bottom.
 * @note    Thirty two is on its own because shifting a 32 bit word by its full
 *          width is undefined, and gives one rather than zero on an x86.
 */
static uint32_t packMask ( uint32_t width )
{
    uint32_t retVal = 0xFFFFFFFFu;

    if ( width < 32u )
    {
        retVal = ( ( ( uint32_t ) 1u ) << width ) - 1u;
    }
    else
    {
        /* Intentionally blank */
    }

    return ( retVal );
}

/**
 * @brief   Works out how many bits of a field one byte holds.
 * @param[in] offset  Where in the byte the field goes on, 0 to 7.
 * @param[in] left    How many bits of the field are still to come.
 * @return  The smaller of what the byte has from there and what is left.
 */
static uint32_t packTake ( uint32_t offset, uint32_t left )
{
    uint32_t retVal = 8u - offset;

    if ( retVal > left )
    {
        retVal = left;
    }
    else
    {
        /* Intentionally blank */
    }

    return ( retVal );
}

/**
 * @brief   Sign extends a field.
 * @param[in] raw    The field, in the low bits.
 * @param[in] width  How many bits it has, 0 to 32.
 * @return  The value.
 * @note    The distance below minus one is taken in unsigned arithmetic, where
 *          it always fits, and only then negated. That is the subtraction the
 *          readers above do, in a form that needs no int64_t at any width.
 */
static int32_t packSignExtend ( uint32_t raw, uint32_t width )
{
    int32_t retVal = 0;
    uint32_t mask = packMask ( width );

    if ( raw > ( mask >> 1 ) )
    {
        retVal = -( ( int32_t ) ( mask - raw ) ) - 1;
    }
    else
    {
        retVal = ( int32_t ) raw;
    }

    return ( retVal );
}

/**
 * @brief   Writes a field of up to 32 bits, most significant bit first.
 * @param[in,out] buffer    Destination buffer. Bits outside the field are kept.
 * @param[in]     bitIndex  Offset of the field's top bit, counted from the top
 *                          bit of the first byte.
 * @param[in]     width     Bits in the field, 1 to 32. Zero writes nothing.
 * @param[in]     value     Value to write. Bits above width are ignored.
 * @note    This reads before it writes, unlike the whole byte writers, so the
 *          buffer has to hold something. Clear it once before filling it.
 */
void packPutBitsU32be ( uint8_t* const buffer, uint32_t bitIndex, uint8_t width, uint32_t value )
{
    uint32_t place = bitIndex;
    uint32_t left = width;
    uint32_t offset = 0u;
    uint32_t take = 0u;
    uint32_t shift = 0u;
    uint32_t mask = 0u;
    uint32_t kept = 0u;

    while ( left > 0u )
    {
        offset = place & 7u;
        take = packTake ( offset, left );
        shift = 8u - offset - take;
        mask = packMask ( take );
        left = left - take;

        kept = ( ( uint32_t ) buffer[ place >> 3 ] ) & ~( mask << shift );
        buffer[ place >> 3 ] = ( uint8_t ) ( kept | ( ( ( value >> left ) & mask ) << shift ) );

        place = place + take;
    }
}

/**
 * @brief   Writes a field of up to 32 bits, least significant bit first.
 * @param[in,out] buffer    Destination buffer. Bits outside the field are kept.
 * @param[in]     bitIndex  Offset of the field's bottom bit, counted from the
 *                          bottom bit of the first byte.
 * @param[in]     width     Bits in the field, 1 to 32. Zero writes nothing.
 * @param[in]     value     Value to write. Bits above width are ignored.
 */
void packPutBitsU32le ( uint8_t* const buffer, uint32_t bitIndex, uint8_t width, uint32_t value )
{
    uint32_t place = bitIndex;
    uint32_t left = width;
    uint32_t rest = value;
    uint32_t offset = 0u;
    uint32_t take = 0u;
    uint32_t mask = 0u;
    uint32_t kept = 0u;

    while ( left > 0u )
    {
        offset = place & 7u;
        take = packTake ( offset, left );
        mask = packMask ( take );
        left = left - take;

        kept = ( ( uint32_t ) buffer[ place >> 3 ] ) & ~( mask << offset );
        buffer[ place >> 3 ] = ( uint8_t ) ( kept | ( ( rest & mask ) << offset ) );

        rest = rest >> take;
        place = place + take;
    }
}

/**
 * @brief   Reads a field of up to 32 bits, most significant bit first.
 * @param[in] buffer    Source buffer.
 * @param[in] bitIndex  Offset of the field's top bit, counted from the top bit
 *                      of the first byte.
 * @param[in] width     Bits in the field, 1 to 32. Zero reads nothing.
 * @return  The field, in the low bits. Zero when width is zero.
 */
uint32_t packGetBitsU32be ( const uint8_t* const buffer, uint32_t bitIndex, uint8_t width )
{
    uint32_t retVal = 0u;
    uint32_t place = bitIndex;
    uint32_t left = width;
    uint32_t offset = 0u;
    uint32_t take = 0u;
    uint32_t part = 0u;

    while ( left > 0u )
    {
        offset = place & 7u;
        take = packTake ( offset, left );

        part = ( ( uint32_t ) buffer[ place >> 3 ] ) >> ( 8u - offset - take );
        retVal = ( retVal << take ) | ( part & packMask ( take ) );

        left = left - take;
        place = place + take;
    }

    return ( retVal );
}

/**
 * @brief   Reads a field of up to 32 bits, least significant bit first.
 * @param[in] buffer    Source buffer.
 * @param[in] bitIndex  Offset of the field's bottom bit, counted from the
 *                      bottom bit of the first byte.
 * @param[in] width     Bits in the field, 1 to 32. Zero reads nothing.
 * @return  The field, in the low bits. Zero when width is zero.
 */
uint32_t packGetBitsU32le ( const uint8_t* const buffer, uint32_t bitIndex, uint8_t width )
{
    uint32_t retVal = 0u;
    uint32_t place = bitIndex;
    uint32_t done = 0u;
    uint32_t offset = 0u;
    uint32_t take = 0u;
    uint32_t part = 0u;

    while ( done < width )
    {
        offset = place & 7u;
        take = packTake ( offset, width - done );

        part = ( ( uint32_t ) buffer[ place >> 3 ] ) >> offset;
        retVal = retVal | ( ( part & packMask ( take ) ) << done );

        done = done + take;
        place = place + take;
    }

    return ( retVal );
}

/**
 * @brief   Reads a signed field of up to 32 bits, most significant bit first.
 * @param[in] buffer    Source buffer.
 * @param[in] bitIndex  Offset of the field's top bit, counted from the top bit
 *                      of the first byte.
 * @param[in] width     Bits in the field, 1 to 32.
 * @return  The field, sign extended from its own top bit.
 */
int32_t packGetBitsI32be ( const uint8_t* const buffer, uint32_t bitIndex, uint8_t width )
{
    return ( packSignExtend ( packGetBitsU32be ( buffer, bitIndex, width ), width ) );
}

/**
 * @brief   Reads a signed field of up to 32 bits, least significant bit first.
 * @param[in] buffer    Source buffer.
 * @param[in] bitIndex  Offset of the field's bottom bit, counted from the
 *                      bottom bit of the first byte.
 * @param[in] width     Bits in the field, 1 to 32.
 * @return  The field, sign extended from its own top bit.
 */
int32_t packGetBitsI32le ( const uint8_t* const buffer, uint32_t bitIndex, uint8_t width )
{
    return ( packSignExtend ( packGetBitsU32le ( buffer, bitIndex, width ), width ) );
}
