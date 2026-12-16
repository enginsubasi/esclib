/* SPDX-FileCopyrightText: Engin Subasi, github.com/enginsubasi */
/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef BININP_H_
#define BININP_H_

#ifdef __cplusplus
 extern "C" {
#endif

#include <stdint.h>

/* FUNCTION DEFINITIONS */

/* DEFINITIONS */

#ifndef TRUE
#define TRUE 1
#endif

#ifndef FALSE
#define FALSE 0
#endif

/* TYPEDEFS */

/* STRUCTURES */

typedef struct
{
    uint32_t filterCounter;
    uint32_t filterCount;
    
    uint8_t output;
    uint8_t rising;
    uint8_t falling;
} bininp_t;

/* ENUMS */

/* EXTERNS */

/* FUNCTION PROTOTYPES */

uint8_t bininpInit ( bininp_t* driver, uint32_t filterCount );
void bininpUpdate ( bininp_t* driver, uint8_t newData );
uint8_t bininpGetValue ( const bininp_t* const driver );
uint8_t bininpGetRisingValue ( bininp_t* driver );
uint8_t bininpGetFallingValue ( bininp_t* driver );

#ifdef __cplusplus
}
#endif

#endif /* BININP_H_ */

