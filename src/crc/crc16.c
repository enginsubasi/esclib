/* SPDX-FileCopyrightText: Engin Subasi, github.com/enginsubasi */
/* SPDX-License-Identifier: GPL-3.0-only */
/**
  ******************************************************************************
  *
  * @file      crc16.c
  * @author    Engin Subasi <enginsubasi@gmail.com>, github.com/enginsubasi
  * @version   1.2.1
  * @date      25/02/2020
  *
  * @brief     CRC16 Calculation functions.
  *
  * @par Device
  * Generic
  *
  * @par History
  * 25/02/2020 Created. @n
  * 10/07/2020 Naming changed. @n
  * 13/09/2020 Bug fix. @n
  * 18/09/2020 Bux fix. @n
  * 01/08/2026 Parameters that are only read are declared const, so a @n
  *            caller can pass data it holds in flash without casting @n
  *            the qualifier away. @n
  * 15/09/2026 The narrowing after the xor is written out. It was @n
  *            correct and implicit; -Wconversion is a gate now. @n
  * 16/09/2026 crc16Update and crc16AltUpdate added, so a caller who @n
  *            receives bytes one at a time can compute the check as @n
  *            they arrive rather than holding the payload. The table @n
  *            moved to file scope, where both forms share it. @n
  * 15/12/2026 crc16Ccitt and crc16CcittUpdate added, the 0x1021 @n
  *            polynomial, with no table and no loop over the bits. @n
  * 16/12/2026 Licence lines added. No code change. @n
  *
  * @note      Two polynomials, as in crc8.c, and neither stands in for the
  *            other. crc16 is 0x8005 reflected, the MODBUS one. crc16Ccitt is
  *            0x1021 most significant bit first, which is what XMODEM
  *            transfers, SD cards and a good many bootloaders and private
  *            links carry.
  *
  * @note      "CCITT" names at least four different CRCs over that polynomial,
  *            and a peer whose data sheet says only CCITT has not said enough.
  *            What tells them apart is the value each gives for the nine ASCII
  *            bytes "123456789":
  *
  *                0x29B1  CCITT-FALSE   seed 0xFFFF            crc16Ccitt
  *                0x31C3  XMODEM        seed 0x0000            crc16CcittUpdate
  *                0x2189  KERMIT        reflected, seed 0      not here
  *                0x906E  X-25          reflected, inverted    not here
  *
  *            The first two differ in the seed alone, so one Update serves
  *            both. The last two run the other way round and would be another
  *            function; nothing has asked for one yet.
  *
  * @note      crc16Ccitt has no table and no Alt. 0x1021 has three terms below
  *            its top one, so the effect of a whole byte folds into five
  *            shifts and five exclusive ors. The choice crc16 offers between
  *            512 bytes of flash and eight passes a byte does not arise.
  *
  ******************************************************************************
  */

#include "crc16.h"

/*
 * The table for the reflected 0xA001 polynomial, at file scope so that
 * crc16 and crc16Update share one copy of it. It is read only, so it
 * lands in .rodata and counts as code rather than as state.
 */
static const uint16_t crc16Table[ ] = {
       0x0000, 0xC0C1, 0xC181, 0x0140, 0xC301, 0x03C0, 0x0280, 0xC241,
       0xC601, 0x06C0, 0x0780, 0xC741, 0x0500, 0xC5C1, 0xC481, 0x0440,
       0xCC01, 0x0CC0, 0x0D80, 0xCD41, 0x0F00, 0xCFC1, 0xCE81, 0x0E40,
       0x0A00, 0xCAC1, 0xCB81, 0x0B40, 0xC901, 0x09C0, 0x0880, 0xC841,
       0xD801, 0x18C0, 0x1980, 0xD941, 0x1B00, 0xDBC1, 0xDA81, 0x1A40,
       0x1E00, 0xDEC1, 0xDF81, 0x1F40, 0xDD01, 0x1DC0, 0x1C80, 0xDC41,
       0x1400, 0xD4C1, 0xD581, 0x1540, 0xD701, 0x17C0, 0x1680, 0xD641,
       0xD201, 0x12C0, 0x1380, 0xD341, 0x1100, 0xD1C1, 0xD081, 0x1040,
       0xF001, 0x30C0, 0x3180, 0xF141, 0x3300, 0xF3C1, 0xF281, 0x3240,
       0x3600, 0xF6C1, 0xF781, 0x3740, 0xF501, 0x35C0, 0x3480, 0xF441,
       0x3C00, 0xFCC1, 0xFD81, 0x3D40, 0xFF01, 0x3FC0, 0x3E80, 0xFE41,
       0xFA01, 0x3AC0, 0x3B80, 0xFB41, 0x3900, 0xF9C1, 0xF881, 0x3840,
       0x2800, 0xE8C1, 0xE981, 0x2940, 0xEB01, 0x2BC0, 0x2A80, 0xEA41,
       0xEE01, 0x2EC0, 0x2F80, 0xEF41, 0x2D00, 0xEDC1, 0xEC81, 0x2C40,
       0xE401, 0x24C0, 0x2580, 0xE541, 0x2700, 0xE7C1, 0xE681, 0x2640,
       0x2200, 0xE2C1, 0xE381, 0x2340, 0xE101, 0x21C0, 0x2080, 0xE041,
       0xA001, 0x60C0, 0x6180, 0xA141, 0x6300, 0xA3C1, 0xA281, 0x6240,
       0x6600, 0xA6C1, 0xA781, 0x6740, 0xA501, 0x65C0, 0x6480, 0xA441,
       0x6C00, 0xACC1, 0xAD81, 0x6D40, 0xAF01, 0x6FC0, 0x6E80, 0xAE41,
       0xAA01, 0x6AC0, 0x6B80, 0xAB41, 0x6900, 0xA9C1, 0xA881, 0x6840,
       0x7800, 0xB8C1, 0xB981, 0x7940, 0xBB01, 0x7BC0, 0x7A80, 0xBA41,
       0xBE01, 0x7EC0, 0x7F80, 0xBF41, 0x7D00, 0xBDC1, 0xBC81, 0x7C40,
       0xB401, 0x74C0, 0x7580, 0xB541, 0x7700, 0xB7C1, 0xB681, 0x7640,
       0x7200, 0xB2C1, 0xB381, 0x7340, 0xB101, 0x71C0, 0x7080, 0xB041,
       0x5000, 0x90C1, 0x9181, 0x5140, 0x9301, 0x53C0, 0x5280, 0x9241,
       0x9601, 0x56C0, 0x5780, 0x9741, 0x5500, 0x95C1, 0x9481, 0x5440,
       0x9C01, 0x5CC0, 0x5D80, 0x9D41, 0x5F00, 0x9FC1, 0x9E81, 0x5E40,
       0x5A00, 0x9AC1, 0x9B81, 0x5B40, 0x9901, 0x59C0, 0x5880, 0x9841,
       0x8801, 0x48C0, 0x4980, 0x8941, 0x4B00, 0x8BC1, 0x8A81, 0x4A40,
       0x4E00, 0x8EC1, 0x8F81, 0x4F40, 0x8D01, 0x4DC0, 0x4C80, 0x8C41,
       0x4400, 0x84C1, 0x8581, 0x4540, 0x8701, 0x47C0, 0x4680, 0x8641,
       0x8201, 0x42C0, 0x4380, 0x8341, 0x4100, 0x81C1, 0x8081, 0x4040 };

/**
 * @brief   Calculates the MODBUS CRC16 of a byte array using a lookup table.
 * @param[in] array  Bytes to run the CRC over.
 * @param[in] size   Number of bytes.
 * @return  The CRC16 value, seeded with 0xFFFF.
 * @note    Trades 512 bytes of table space for speed. Use crc16Alt when
 *          code size matters more than throughput.
 */
uint16_t crc16 ( const uint8_t* const array, uint32_t size )
{

    uint8_t tempVal = 0;
    uint16_t crc = 0xFFFF;
    uint32_t i = 0;

    for ( i = 0; i < size; ++i )
    {
        tempVal = ( uint8_t ) ( array[ i ] ^ crc );

        crc >>= 8;
        crc ^= crc16Table[ tempVal ];
    }

    return ( crc );
}

/**
 * @brief   Calculates the MODBUS CRC16 of a byte array bit by bit.
 * @param[in] array  Bytes to run the CRC over.
 * @param[in] size   Number of bytes.
 * @return  The CRC16 value, seeded with 0xFFFF.
 * @note    Trades speed for code size: no lookup table, but each byte
 *          costs 8 conditional shifts instead of one table lookup. Use
 *          crc16 when throughput matters more than code size.
 */
uint16_t crc16Alt ( const uint8_t* const array, uint32_t size )
{
    uint32_t i = 0;         // Array index counter.
    uint8_t j = 0;          // Bit shift counter.

    uint16_t crc = 0xFFFF;  // CRC of array.

    /* Loop until size. */
    for ( i = 0 ; i < size ; ++i )
    {
        crc = crc ^ ( ( uint16_t ) array[ i ] );

        for ( j = 0 ; j < 8 ; ++j )
        {
            if ( crc & 0x0001 )
            {
                crc = ( crc >> 1 ) ^ 0xA001;
            }
            else
            {
                crc = ( crc >> 1 );
            }
        }
    }

    return ( crc );
}

/**
 * @brief   Takes one byte into a CRC16 that is being computed a piece at a
 *          time.
 *
 * @param[in]   crc     the value so far, CRC16_SEED before the first byte.
 * @param[in]   data    the byte.
 *
 * @return  The value including that byte.
 *
 * @note    CRC16_SEED run through this once per byte gives exactly what crc16
 *          gives over the same bytes, and the test checks that over every
 *          prefix of a buffer rather than at one length. This is the form a
 *          caller wants when the bytes arrive one at a time — a frame coming
 *          in on an interrupt, or a firmware image being checked as it is
 *          written — because the whole buffer form needs the whole buffer.
 *
 * @note    One table lookup, the same table crc16 uses. crc16AltUpdate is the
 *          bit by bit form for a caller who took crc16Alt to save the table.
 */
uint16_t crc16Update ( uint16_t crc, uint8_t data )
{
    uint16_t retVal = 0;
    uint8_t index = 0;

    index = ( uint8_t ) ( data ^ crc );
    retVal = ( uint16_t ) ( ( crc >> 8 ) ^ crc16Table[ index ] );

    return ( retVal );
}

/**
 * @brief   Takes one byte into a CRC16, computed bit by bit.
 *
 * @param[in]   crc     the value so far, CRC16_SEED before the first byte.
 * @param[in]   data    the byte.
 *
 * @return  The value including that byte.
 *
 * @note    The same value crc16Update gives, computed in eight shifts instead
 *          of one lookup. It is here so that a caller who copied crc16Alt out
 *          for its size can stream as well; the table costs 512 bytes and a
 *          firmware update on a small part is exactly where that matters.
 */
uint16_t crc16AltUpdate ( uint16_t crc, uint8_t data )
{
    uint16_t retVal = 0;
    uint8_t j = 0;

    retVal = ( uint16_t ) ( crc ^ ( ( uint16_t ) data ) );

    for ( j = 0; j < 8; ++j )
    {
        if ( ( retVal & 0x0001u ) != 0u )
        {
            retVal = ( uint16_t ) ( ( retVal >> 1 ) ^ 0xA001u );
        }
        else
        {
            retVal = ( uint16_t ) ( retVal >> 1 );
        }
    }

    return ( retVal );
}

/**
 * @brief   Calculates the CRC-16/CCITT-FALSE of a byte array.
 * @param[in] array  Bytes to run the CRC over.
 * @param[in] size   Number of bytes.
 * @return  The CRC16 value, seeded with 0xFFFF.
 * @note    Polynomial 0x1021, most significant bit first, no reflection and no
 *          final inversion. Catalogued as CRC-16/IBM-3740 and, more often, as
 *          CRC-16/CCITT-FALSE. Its check value, the CRC of the nine ASCII bytes
 *          "123456789", is 0x29B1.
 * @note    A buffer followed by its own CRC **high byte first** checks to zero.
 *          That is the opposite order to the one a MODBUS frame carries crc16
 *          in. comsafe transmits its check this way round and comstxetx the
 *          other, so over comstxetx a receiver compares rather than checking
 *          for zero, which is what that module does anyway.
 * @note    The signature is crc16's, so this goes into the same hooks. comsafe
 *          asks for a different algorithm from the transport underneath it,
 *          because two layers sharing one CRC share its blind spots; this over
 *          a link that carries crc16 is that pair.
 */
uint16_t crc16Ccitt ( const uint8_t* const array, uint32_t size )
{
    uint16_t crc = CRC16_CCITT_SEED;
    uint32_t i = 0;

    for ( i = 0; i < size; ++i )
    {
        crc = crc16CcittUpdate ( crc, array[ i ] );
    }

    return ( crc );
}

/**
 * @brief   Takes one byte into a CRC over the 0x1021 polynomial that is being
 *          computed a piece at a time.
 *
 * @param[in]   crc     the value so far, CRC16_CCITT_SEED or CRC16_XMODEM_SEED
 *                      before the first byte.
 * @param[in]   data    the byte.
 *
 * @return  The value including that byte.
 *
 * @note    From CRC16_CCITT_SEED this gives exactly what crc16Ccitt gives over
 *          the same bytes. From CRC16_XMODEM_SEED it gives CRC-16/XMODEM, whose
 *          check value is 0x31C3, which is what an XMODEM transfer and the data
 *          blocks of an SD card carry.
 *
 * @note    The byte meets the high half of the register and the quotient is
 *          that value folded once onto itself, which accounts for the top term
 *          of the polynomial reaching back into the same byte. The three shifts
 *          are then the three terms of 0x1021: twelve, five and none.
 *
 * @note    The quotient is held in sixteen bits although it only has eight, and
 *          that is not decoration. Shifted left by twelve as a byte it would be
 *          promoted to int first, which overflows a signed int where int is
 *          sixteen bits wide.
 */
uint16_t crc16CcittUpdate ( uint16_t crc, uint8_t data )
{
    uint16_t retVal = 0;
    uint16_t quotient = 0;

    quotient = ( uint16_t ) ( ( crc >> 8 ) ^ data );
    quotient = ( uint16_t ) ( quotient ^ ( quotient >> 4 ) );

    retVal = ( uint16_t ) ( crc << 8 );
    retVal = ( uint16_t ) ( retVal ^ ( uint16_t ) ( quotient << 12 ) );
    retVal = ( uint16_t ) ( retVal ^ ( uint16_t ) ( quotient << 5 ) );
    retVal = ( uint16_t ) ( retVal ^ quotient );

    return ( retVal );
}
