/* SPDX-FileCopyrightText: Engin Subasi, github.com/enginsubasi */
/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef CIRCBUF_H_
#define CIRCBUF_H_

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
    uint32_t* buffer;
    uint32_t capacity;
    uint32_t rp;
    uint32_t wp;
    uint8_t behaviour;
    uint8_t status;
} circBufu32_t;

typedef struct
{
    uint8_t* buffer;
    uint32_t capacity;
    uint32_t rp;
    uint32_t wp;
    uint8_t behaviour;
    uint8_t status;
} circBufu8_t;

typedef struct
{
    int32_t* buffer;
    uint32_t capacity;
    uint32_t rp;
    uint32_t wp;
    uint8_t behaviour;
    uint8_t status;
} circBufi32_t;

/* ENUMS */

enum BUFFERSTATUS
{
    BS_EMPTY            = 0,
    BS_NOTEMPTY         = 1,
    BS_FULL             = 2,
};

enum BUFFERBEHAVIOUR
{
    BB_OVERWRITE        = 0,
    BB_STOP             = 1,
};

/* EXTERNS */

/* FUNCTION PROTOTYPES */

uint8_t circBufInitu32 ( circBufu32_t* driver, uint32_t* buffer, uint32_t capacity, uint8_t behaviour );
uint32_t circBufGetLengthu32 ( const circBufu32_t* const driver );
uint8_t circBufGetStatusu32 ( const circBufu32_t* const driver );
uint8_t circBufAddu32 ( circBufu32_t* driver, uint32_t data );
uint8_t circBufReadu32 ( circBufu32_t* driver, uint32_t* data );


uint8_t circBufInitu8 ( circBufu8_t* driver, uint8_t* buffer, uint32_t capacity, uint8_t behaviour );
uint32_t circBufGetLengthu8 ( const circBufu8_t* const driver );
uint8_t circBufGetStatusu8 ( const circBufu8_t* const driver );
uint8_t circBufAddu8 ( circBufu8_t* driver, uint8_t data );
uint8_t circBufReadu8 ( circBufu8_t* driver, uint8_t* data );


uint8_t circBufIniti32 ( circBufi32_t* driver, int32_t* buffer, uint32_t capacity, uint8_t behaviour );
uint32_t circBufGetLengthi32 ( const circBufi32_t* const driver );
uint8_t circBufGetStatusi32 ( const circBufi32_t* const driver );
uint8_t circBufAddi32 ( circBufi32_t* driver, int32_t data );
uint8_t circBufReadi32 ( circBufi32_t* driver, int32_t* data );
#ifdef __cplusplus
}
#endif

#endif /* CIRCBUF_H_ */
