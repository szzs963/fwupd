#ifndef FWUPD_SERIAL_H
#define FWUPD_SERIAL_H

/*------------------------------------------------------------------------------
 * Szallitas: a darabprotokoll 2. valtozata soros vonalon, "FWU" sorokban
 * (docs/protokoll.md, "Soros keretezes", D-006). Az eszkoz oldala: passziv, a
 * gazda (kozvetito) vezerel, minden kerdesre pontosan egy valasz.
 *
 * A kozos szallitasi feluletet (fwupd_transport.h, D-004) valositja meg; a
 * vonalat a projekt adja (fwupd_serial_port.h).
 *
 * Az eszkozazonositot a gazda adja (FWU id); a projekt fwupd_config.h-jaban:
 *   const char *pcFwupdSerialDeviceId(void);
 *   #define fwupdDEVICE_ID()  pcFwupdSerialDeviceId()
 *----------------------------------------------------------------------------*/

#include "fwupd_defs.h"
#include "fwupd_util.h"
#include "fwupd_v2.h"

/* A leghosszabb fogadott sor (a CR LF nelkul): a leghosszabb data
 * (fwupdCHUNK_MAX Base64-ben) vagy info, a keret es a mezok. */
#define fwupdserialDATA_LINE  ((((fwupdCHUNK_MAX + 2UL) / 3UL) * 4UL) + 80UL)
#define fwupdserialINFO_LINE  (fwupdINFO_MAX + 32UL)
#ifndef fwupdSERIAL_LINE_MAX
#define fwupdSERIAL_LINE_MAX  ((fwupdserialDATA_LINE > fwupdserialINFO_LINE) ? fwupdserialDATA_LINE : fwupdserialINFO_LINE)
#endif
#if (fwupdSERIAL_LINE_MAX < fwupdserialDATA_LINE) or (fwupdSERIAL_LINE_MAX < fwupdserialINFO_LINE)
#error "fwupd: a fwupdSERIAL_LINE_MAX kisebb a leghosszabb data- vagy info-sornal"
#endif

typedef struct {
  uint32_t ulLines;    /* feldolgozott (ervenyes) sor */
  uint32_t ulCrcErr;   /* rossz CRC */
  uint32_t ulFmtErr;   /* nem FWU-sor, rossz keret, ismeretlen fajta, rossz id */
  uint32_t ulOverflow; /* tul hosszu sor */
  uint32_t ulBusy;     /* busy valasz */
  uint32_t ulNoId;     /* noid valasz */
  uint32_t ulTxBusy;   /* kerdes, mikozben az elozo valasz meg ment: a valasz kimenete utan kezelve */
} fwupd_serial_stat_t;

/* Az eszkozazonosito, amelyet a gazda adott ("", amig nem adott). */
const char *pcFwupdSerialDeviceId(void);
const fwupd_serial_stat_t *pxFwupdSerialStat(void);

#endif /* not defined FWUPD_SERIAL_H */
