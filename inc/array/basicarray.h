/* SPDX-FileCopyrightText: Engin Subasi, github.com/enginsubasi */
/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef BASICARRAY_H_
#define BASICARRAY_H_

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

/* ENUMS */

/* EXTERNS */

/* FUNCTION PROTOTYPES */

void arrayLimitUpDw1D ( float* array, float upValue, float dwValue, uint32_t iSize );
void arrayLimitUpDw1Du32 ( uint32_t* array, uint32_t upValue, uint32_t dwValue, uint32_t iSize );
void arrayLimitUpDw1Di32 ( int32_t* array, int32_t upValue, int32_t dwValue, uint32_t iSize );

#ifdef __cplusplus
}
#endif

#endif /* BASICARRAY_H_ */
