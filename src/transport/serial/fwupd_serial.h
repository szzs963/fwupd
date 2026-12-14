#ifndef FWUPD_SERIAL_H
#define FWUPD_SERIAL_H

/*------------------------------------------------------------------------------
 * Szallitas: a darabprotokoll 2. valtozata soros vonalon, "FWU" sorokban
 * (docs/protokoll_serial.md, D-006). Az eszkoz oldala: passziv, a
 * gazda (kozvetito) vezerel, minden kerdesre pontosan egy valasz.
 *
 * A kozos szallitasi feluletet (fwupd_transport.h, D-004) valositja meg; a
 * vonalat a projekt adja (fwupd_serial_port.h).
 *
 * CLI-s porton (a konzollal kozos vonal) a projekt fwupd_config.h-jaban
 * fwupdSERIAL_CLI: ekkor a feladat nem olvas a vonalrol (a
 * ulFwupdSerialPortRead() nem kell), a sorokat az FWU CLI-parancs adja at
 * (eFwupdSerialLine()); a valasz a vonalra megy (eFwupdSerialPortSend()).
 *
 * A vonal es a konzol egyszerre (D-012): fwupdSERIAL_CLI_CMD. A szallitas a
 * vonalrol olvas (ulFwupdSerialPortRead()), es a mysc-port FWU CLI-parancsa is
 * ad sorokat (eFwupdSerialLine()). Az eFwupdSerialSrc() megmondja, honnan jott
 * az utolso sor: a projekt eFwupdSerialPortSend()-je es eFwupdSerialPortTxDone()-
 * ja oda kuld, illetve azt figyeli. Egyszerre egy gazda frissit.
 *
 * Az eszkozazonositot a gazda adja (FWU id); a projekt fwupd_config.h-jaban:
 *   const char* pcFwupdSerialDeviceId(void);
 *   #define fwupdDEVICE_ID()  pcFwupdSerialDeviceId()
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
#include "fwupd_serial_port.h"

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

#if defined(fwupdSERIAL_CLI) and defined(fwupdSERIAL_CLI_CMD)
#error "fwupd: a fwupdSERIAL_CLI es a fwupdSERIAL_CLI_CMD kozul csak az egyik (D-012)"
#endif

/* Honnan jott az utolso feldolgozott sor (a valasz utja, D-012). */
typedef enum {
  E_FWUPD_SERIAL_SRC_LINE = 0,  /* a vonalrol (ulFwupdSerialPortRead()) */
  E_FWUPD_SERIAL_SRC_CLI        /* kivulrol (eFwupdSerialLine(): az FWU CLI-parancs) */
} E_FWUPD_SERIAL_SRC_T;

typedef struct {
  uint32_t ulLines;    /* feldolgozott (ervenyes) sor */
  uint32_t ulCrcErr;   /* rossz CRC */
  uint32_t ulFmtErr;   /* nem FWU-sor, rossz keret, ismeretlen fajta, rossz id */
  uint32_t ulOverflow; /* tul hosszu sor */
  uint32_t ulBusy;     /* busy valasz */
  uint32_t ulNoId;     /* noid valasz */
  uint32_t ulTxBusy;   /* kerdes, mikozben az elozo valasz meg ment: a valasz kimenete utan kezelve */
} fwupd_serial_stat_t;

#ifdef THIS_IS_FWUPD_SERIAL
/*------------------------------------------------------------------------------
 * Constants
 *----------------------------------------------------------------------------*/
/* "FWU <fajta> " + a leghosszabb kimeno tartalom (status vagy req) + "*" + 8 + CR LF */
#define fwupdserialTX_MAX     (240UL + fwupdHW_ID_MAX + fwupdDEVICE_ID_MAX + (2UL * fwupdWIN_BYTES))
#define fwupdserialREAD_STEP  (64UL)

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/
#ifndef fwupdSERIAL_CLI
static uint8_t ucaRx[fwupdSERIAL_LINE_MAX + 1UL];
static uint32_t ulRxLen;
static E_BOOL_T eRxOverflow;
static uint8_t ucaRd[fwupdserialREAD_STEP];  /* a porttol olvasott, meg fel nem dolgozott bajtok */
static uint32_t ulRdLen;
static uint32_t ulRdPos;
static E_BOOL_T eLineDue;        /* egy egesz sor var, mert az elozo valasz meg megy */
static uint32_t ulLineLen;
#endif
static char caTx[fwupdserialTX_MAX];
static char caId[fwupdDEVICE_ID_MAX + 1UL];
static E_BOOL_T eGrant;          /* a torles egy lepese mehet (a valasz kiment) */
static E_BOOL_T eStatusDoneDue;  /* status ment ki: a kimenete utan vFwupdV2StatusDone() */
static E_FWUPD_SERIAL_SRC_T eSrc;  /* az utolso sor forrasa (D-012) */

static fwupd_serial_stat_t xSer;

/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
static E_BOOL_T prveErasing(void);
static E_BOOL_T prveQuiet(void);
static E_BOOL_T prveSendLine(const char* pc_kind, const char* pc_content);
static void prvvReplyNext(void);
static E_BOOL_T prveIs(const uint8_t* puc_s, uint32_t ul_len, const char* pc_word);
static E_BOOL_T prveSetId(const uint8_t* puc_v, uint32_t ul_len);
static void prvvHandleLine(const uint8_t* puc_l, uint32_t ul_len);
void vFwupdTransportTask(void);
E_BOOL_T eFwupdSerialLine(const uint8_t* puc_line, uint32_t ul_len);
E_FWUPD_SERIAL_SRC_T eFwupdSerialSrc(void);
void vFwupdTransportAbort(void);
const char* pcFwupdSerialDeviceId(void);
const fwupd_serial_stat_t* pxFwupdSerialStat(void);
void vFwupdTransportStatusText(fwupd_txt_t* px_txt);
E_BOOL_T eFwupdTransportInit(void);

#endif /* defined THIS_IS_FWUPD_SERIAL */

#ifndef THIS_IS_FWUPD_SERIAL
/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
/* Az eszkozazonosito, amelyet a gazda adott ("", amig nem adott). */
const char* pcFwupdSerialDeviceId(void);
/* Egy beerkezett FWU-sor kivulrol: CLI-s porton az FWU parancs adja at
 * (fwupdSERIAL_CLI). A teljes sor az "FWU " elotaggal, CR LF nelkul. Hamis,
 * ha az elozo valasz meg megy: a hivo kesobb ismetli. */
E_BOOL_T eFwupdSerialLine(const uint8_t* puc_line, uint32_t ul_len);
/* Honnan jott az utolso feldolgozott sor: a valasz oda megy (D-012;
 * fwupdSERIAL_CLI_CMD mellett a projekt Send / TxDone portja dont vele). */
E_FWUPD_SERIAL_SRC_T eFwupdSerialSrc(void);
const fwupd_serial_stat_t* pxFwupdSerialStat(void);

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/

#endif /* not defined THIS_IS_FWUPD_SERIAL */

#endif /* not defined FWUPD_SERIAL_H */
