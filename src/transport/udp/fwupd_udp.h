#ifndef FWUPD_UDP_H
#define FWUPD_UDP_H

/*------------------------------------------------------------------------------
 * Szallitas: a darabprotokoll 2. valtozata UDP-n (docs/protokoll.md,
 * "UDP-keretezes", D-008). Az eszkoz kezdemenyez: a szervernek poll-t kuld,
 * a szerver a felado cimere valaszol (info, data).
 *
 * Datagram: FWU <fajta> <tipus>/<eszkozazonosito>[ <tartalom>]
 *
 * A kozos szallitasi feluletet (fwupd_transport.h, D-004) valositja meg; a
 * kapcsolatot a projekt adja (fwupd_udp_port.h).
 *----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Global
 *----------------------------------------------------------------------------*/
#include "fwupd_defs.h"
#include "fwupd_util.h"
#include "fwupd_v2.h"
#include "fwupd_transport.h"
#include "fwupd_core.h"
#include "fwupd_port.h"
#include "fwupd_udp_port.h"

/* poll, ha nincs letoltes (a szerver valasza az info) */
#ifndef fwupdT_POLL_MS
#define fwupdT_POLL_MS        (60000UL)
#endif
#ifndef fwupdUDP_STEP_DONE
#define fwupdUDP_STEP_DONE    (0)
#endif
/* a leghosszabb fogadott datagram: a leghosszabb data (fwupdCHUNK_MAX
 * Base64-ben) vagy info, a keret es a mezok */
#define fwupdudpDATA_MAX      ((((fwupdCHUNK_MAX + 2UL) / 3UL) * 4UL) + 80UL + (sizeof fwupdTYPE) + fwupdDEVICE_ID_MAX)
#define fwupdudpINFO_MAX      (fwupdINFO_MAX + 32UL + (sizeof fwupdTYPE) + fwupdDEVICE_ID_MAX)

typedef struct {
  uint32_t ulRx;       /* elfogadott datagram */
  uint32_t ulFmtErr;   /* nem FWU, rossz keret, ismeretlen fajta */
  uint32_t ulNotMine;  /* mas tipus vagy eszkozazonosito */
  uint32_t ulBusy;     /* data foglalt darabpuffernel (eldobva, a req ujrakeri) */
  uint32_t ulPolls;    /* elkuldott poll */
  uint32_t ulTxFail;   /* a port nem vette at (kesobb ujra) */
} fwupd_udp_stat_t;

#ifdef THIS_IS_FWUPD_UDP
/*------------------------------------------------------------------------------
 * Constants
 *----------------------------------------------------------------------------*/
/* "FWU <fajta> <tipus>/<id> " + a leghosszabb kimeno tartalom (status vagy req) */
#define fwupdudpTX_MAX        (240UL + (sizeof fwupdTYPE) + fwupdHW_ID_MAX + (2UL * fwupdDEVICE_ID_MAX) + (2UL * fwupdWIN_BYTES))

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/
static char caTx[fwupdudpTX_MAX];
static E_BOOL_T ePollDue;        /* poll kell (indulas, kapcsolat, fwupdT_POLL_MS) */
static uint32_t ulLastPoll;
static E_BOOL_T eStatusDoneDue;  /* status ment ki: a kovetkezo lepesben vFwupdV2StatusDone() */
static fwupd_udp_stat_t xUdp;

/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
static void prvvStepDone(void);
static E_BOOL_T prveSend(const char *pc_kind, const char *pc_content);
static E_BOOL_T prveIs(const uint8_t *puc_s, uint32_t ul_len, const char *pc_word);
static E_BOOL_T prveIsMe(const uint8_t *puc_s, uint32_t ul_len);
static void prvvSendNext(void);
void vFwupdUdpReceive(const uint8_t *puc_data, uint32_t ul_len);
void vFwupdTransportTask(void);
void vFwupdTransportAbort(void);
const fwupd_udp_stat_t *pxFwupdUdpStat(void);
void vFwupdTransportStatusText(fwupd_txt_t *px_txt);
E_BOOL_T eFwupdTransportInit(void);

#endif /* defined THIS_IS_FWUPD_UDP */

#ifndef THIS_IS_FWUPD_UDP
/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
/* Egy datagram a szerver felol (a projekt veteli visszahivasabol). Az adat a
 * hivas idejere ervenyes. */
void vFwupdUdpReceive(const uint8_t *puc_data, uint32_t ul_len);
const fwupd_udp_stat_t *pxFwupdUdpStat(void);

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/

#endif /* not defined THIS_IS_FWUPD_UDP */

#endif /* not defined FWUPD_UDP_H */
