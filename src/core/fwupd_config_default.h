#ifndef FWUPD_CONFIG_DEFAULT_H
#define FWUPD_CONFIG_DEFAULT_H

/*------------------------------------------------------------------------------
 * Alapertekek: ami a projekt fwupd_config.h-jaban nincs megadva.
 *----------------------------------------------------------------------------*/

#include "fwupd_config.h"

#ifndef fwupdTYPE
#error "fwupd: a fwupdTYPE kotelezo (fwupd_config.h)"
#endif
#ifndef fwupdTOPIC_ROOT
#define fwupdTOPIC_ROOT       "fw"        /* a topicfa gyokere: <gyoker>/<tipus>/... (docs/protokoll_mqtt.md) */
#endif
#ifndef fwupdSTORE_SIZE
#error "fwupd: a fwupdSTORE_SIZE kotelezo (fwupd_config.h)"
#endif
#ifndef fwupdCHUNK_MIN
#define fwupdCHUNK_MIN        (32UL)
#endif
#ifndef fwupdCHUNK_MAX
#define fwupdCHUNK_MAX        (1024UL)
#endif
#ifndef fwupdWIN_BYTES
#define fwupdWIN_BYTES        (64UL)
#endif
#ifndef fwupdT_REQ_MS
#define fwupdT_REQ_MS         (10000UL)
#endif
#ifndef fwupdT_DLSTAT_MS
#define fwupdT_DLSTAT_MS      (5000UL)
#endif
#ifndef fwupdT_NOPROGRESS_MS
#define fwupdT_NOPROGRESS_MS  (60000UL)
#endif
#ifndef fwupdT_SUBWAIT_MS
#define fwupdT_SUBWAIT_MS     (5000UL)
#endif
#ifndef fwupdT_IDLEWAIT_MS
#define fwupdT_IDLEWAIT_MS    (2000UL)
#endif
#ifndef fwupdT_REBOOT_MS
#define fwupdT_REBOOT_MS      (3000UL)
#endif
#ifndef fwupdT_RUNSTAT_MS
#define fwupdT_RUNSTAT_MS     (600000UL)
#endif
#ifdef fwupdCLIENT_ID_MAX
#error "fwupd: a fwupdCLIENT_ID_MAX helyett fwupdDEVICE_ID_MAX (D-002)"
#endif
#ifndef fwupdDEVICE_ID_MAX
#define fwupdDEVICE_ID_MAX    (64UL)      /* az eszkozazonosito leghosszabb alakja (status topic, req id=) */
#endif
#ifndef fwupdHW_ID_MAX
#define fwupdHW_ID_MAX        (64UL)      /* a hardverazonosito leghosszabb alakja (status hw=) */
#endif
#ifndef fwupdVER_MAX
#define fwupdVER_MAX          (47UL)      /* a bejelentett verzio (info v=) leghosszabb alakja */
#endif
#ifndef fwupdBAD_MAX
#define fwupdBAD_MAX          (4UL)       /* a tiltolista hossza */
#endif
#ifndef fwupdVERIFY_STEP
#define fwupdVERIFY_STEP      (fwupdCHUNK_MAX) /* az alairas-ellenorzes lepese (bajt) */
#endif

#if (fwupdCHUNK_MIN < 32UL) or (fwupdCHUNK_MAX > 1024UL) or (fwupdCHUNK_MIN > fwupdCHUNK_MAX)
#error "fwupd: 32 <= fwupdCHUNK_MIN <= fwupdCHUNK_MAX <= 1024"
#endif
#if (fwupdWIN_BYTES < 1UL) or (fwupdWIN_BYTES > 64UL)
#error "fwupd: 1 <= fwupdWIN_BYTES <= 64"
#endif

#define fwupdMAP_BYTES        ((fwupdSTORE_SIZE / fwupdCHUNK_MIN + 7UL) / 8UL)

#endif /* not defined FWUPD_CONFIG_DEFAULT_H */
