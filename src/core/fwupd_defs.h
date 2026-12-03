#ifndef FWUPD_DEFS_H
#define FWUPD_DEFS_H

/*------------------------------------------------------------------------------
 * Alaptipusok es jelolesek a csomaghoz.
 *
 * mysc-es projektben (fwupdMYSC definialva a fwupd_config.h-ban) a mysc
 * fejleceit hasznalja; mashol (pl. a trzj, vagy a gazdagepes proba) a
 * hianyzo jeloleseket itt definialja.
 *----------------------------------------------------------------------------*/

#include "fwupd_config.h"

#if defined(fwupdMYSC)
#include "common_headers.h"
#include "flash.h"   /* IFLASH_*: a tar helye es merete */
#else
#include <stdint.h>
#include <stddef.h>
#ifndef __cplusplus
#include <iso646.h>
#endif
#ifndef eq_eq
#define eq_eq  ==
#endif
#ifndef ptr
#define ptr(val)  &(val)
#endif
#ifndef ptrNULL
#define ptrNULL ((void *)0)
#endif
#ifndef CHAR_CODE_NULL
#define CHAR_CODE_NULL 0x00U
#endif
#ifndef fwupdHAVE_E_BOOL_T
typedef enum {
  E_BOOL_FALSE = 0U,
  E_BOOL_TRUE = 1U
} E_BOOL_T;
#endif
#endif /* fwupdMYSC */

#include "fwupd_config_default.h"

#endif /* not defined FWUPD_DEFS_H */
