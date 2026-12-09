#ifndef FWUPD_V2_H
#define FWUPD_V2_H

/*------------------------------------------------------------------------------
 * A darabprotokoll 2. valtozatanak eszkozoldali menete, szallitastol
 * fuggetlenul (docs/protokoll.md, D-004): az info es a data ertelmezese, a
 * status es a req epitese, az ablak, a req ismetlese, a megszakitas
 * elorehaladas nelkul, a szamlalok es a konzolszoveg.
 *
 * A szallitas (src/transport/<t>/) csak keretez: az info es a data tartalmat
 * atadja (vFwupdV2Info, eFwupdV2Data), a feladatabol hivja a vFwupdV2Step()-et,
 * jelzi, ha a darabok utja kesz (vFwupdV2DlReady), es kikuldi, amit a
 * pcFwupdV2Status() / pcFwupdV2Req() ad.
 *
 * A projekt fwupd_config.h-jaban kotelezo (D-002), mindketto const char *-ot
 * ad, a [A-Za-z0-9_.-] halmazbol; amig valamelyik ures vagy hibas, sem status,
 * sem req nem keszul:
 *   fwupdDEVICE_ID()  az eszkozazonosito: a status topicban es a req id=
 *                     mezojeben (MasterGood: a fix IP)
 *   fwupdHW_ID()      a hardverazonosito: a status hw= mezoje (D-003)
 *----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Global
 *----------------------------------------------------------------------------*/
#include "fwupd_defs.h"
#include "fwupd_util.h"
#include "fwupd_core.h"
#include "fwupd_port.h"

#ifndef fwupdDEVICE_ID
#error "fwupd: a fwupdDEVICE_ID() kotelezo (fwupd_config.h, D-002)"
#endif
#ifndef fwupdHW_ID
#error "fwupd: a fwupdHW_ID() kotelezo (fwupd_config.h, D-002)"
#endif

#define fwupdPROTO           "2"
#define fwupdINFO_MAX        (300UL)   /* a leghosszabb elfogadott info */

typedef struct {
  uint32_t ulInfos;    /* beerkezett info */
  uint32_t ulInfoErr;  /* nem ertelmezheto info */
  uint32_t ulRx;       /* beerkezett data (letoltes kozben) */
  uint32_t ulFmtErr;   /* nem ertelmezheto data (mezok, Base64, hossz, index) */
  uint32_t ulCrcErr;
  uint32_t ulOther;    /* mas kep darabja (img) */
  uint32_t ulReqs;     /* elkuldott req */
  uint32_t ulTrunc;    /* csonka (el nem kuldott) req vagy status: hibas meretezes */
} fwupd_v2_stat_t;

/* Egy data atadasanak eredmenye */
typedef enum {
  E_FWUPD_V2_DATA_OK = 0,   /* feldolgozva (elfogadva, mar megvolt, vagy nem letoltes allapot) */
  E_FWUPD_V2_DATA_BUSY,     /* a darabpuffer foglalt (az elozo darab beirasa tart): nem fogadtam */
  E_FWUPD_V2_DATA_BAD       /* hibas vagy mas kep darabja: eldobva */
} E_FWUPD_V2_DATA_T;

#ifdef THIS_IS_FWUPD_V2
/*------------------------------------------------------------------------------
 * Constants
 *----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/
/* a beerkezett bejelentes (vFwupdV2Info masolja, a Step dolgozza fel) */
static char caInfo[fwupdINFO_MAX + 1UL];
static uint32_t ulInfoLen;
static E_BOOL_T eInfoNew;

/* letoltes */
static E_BOOL_T eDlRunning;      /* a darabok utja kesz, a req-ek mennek */
static uint32_t ulLastProgress;  /* az utolso beirt darab */
static uint32_t ulLastReqOrProg; /* az utolso req vagy beirt darab (a req ismetlesehez) */
static uint32_t ulLastDlStat;
static uint32_t ulWinFrom;       /* az aktualis ablak: [ulWinFrom, ulWinEnd) */
static uint32_t ulWinEnd;

/* kuldes */
static char caStatus[160UL + fwupdHW_ID_MAX];
static const char* pcInfoWhy = "-";   /* az utolso nem ertelmezheto info hibas mezoje */
static const char* pcInfoTry = "-";   /* az ertelmezes eppen vizsgalt mezoje */
static E_BOOL_T eStatusDue;
static E_BOOL_T eRebootQueued;   /* az st=reboot kuldese elindult */
/* "p=2 id=" 7, eszkozazonosito, " md5=" 5+32, " chunk=" 7+4, " from=" 6+10, " miss=" 6, bitterkep, lezaro */
static char caReq[80UL + fwupdDEVICE_ID_MAX + (2UL * fwupdWIN_BYTES)];
static E_BOOL_T eReqDue;
static E_BOOL_T eRunSent;
static uint32_t ulRunSentAt;
static E_BOOL_T eOwnInfoRun;   /* az indulas utani elso sajat info-ra mar ment st=run */

static fwupd_v2_stat_t xStat;

/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
static uint32_t prvulSince(uint32_t ul_t);
static void prvvPutLe(uint8_t* puc_p, uint32_t ul_v, uint32_t ul_n);
static E_BOOL_T prveIdOk(const char* pc_id, uint32_t ul_max);
E_BOOL_T eFwupdV2IdValid(const char* pc_id, uint32_t ul_max);
E_BOOL_T eFwupdV2IdsOk(void);
static void prvvStatus(const char* pc_st, const char* pc_why);
const char* pcFwupdV2Status(void);
void vFwupdV2StatusSent(void);
void vFwupdV2StatusDone(void);
static E_BOOL_T prveBuildReq(void);
static E_BOOL_T prveWindowDone(void);
const char* pcFwupdV2Req(void);
void vFwupdV2ReqSent(void);
static E_BOOL_T prveParseInfo(fwupd_offer_t* px_offer);
static void prvvOnInfoTask(void);
void vFwupdV2Info(const uint8_t* puc_data, uint32_t ul_len);
E_FWUPD_V2_DATA_T eFwupdV2Data(const uint8_t* puc_data, uint32_t ul_len);
E_BOOL_T eFwupdV2WantData(void);
void vFwupdV2DlReady(void);
E_BOOL_T eFwupdV2DlRunning(void);
void vFwupdV2Step(void);
const fwupd_v2_stat_t* pxFwupdV2Stat(void);
void vFwupdV2Trunc(void);
void vFwupdV2StatusText(fwupd_txt_t* px_txt, const char* pc_dlFlag);
void vFwupdV2Init(void);

#endif /* defined THIS_IS_FWUPD_V2 */

#ifndef THIS_IS_FWUPD_V2
/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
/* Egyszer, indulaskor (a mag inditasa is). */
void vFwupdV2Init(void);
/* A feladatbol, rendszeresen: a mag lepese, a bejelentes elbiralasa, az ido-
 * zitesek. */
void vFwupdV2Step(void);

/* Az info tartalma (a hivas idejere ervenyes; a Step dolgozza fel). */
void vFwupdV2Info(const uint8_t* puc_data, uint32_t ul_len);
/* A data tartalma: dekodolas a mag puffereben, ellenorzes, atadas. */
E_FWUPD_V2_DATA_T eFwupdV2Data(const uint8_t* puc_data, uint32_t ul_len);

/* Igaz, ha a mag darabokat var (a szallitas ekkor nyitja meg a darabok utjat,
 * pl. az MQTT-n a data-feliratkozast). */
E_BOOL_T eFwupdV2WantData(void);
/* A darabok utja kesz: indul a req (es az st=dl). */
void vFwupdV2DlReady(void);
/* Igaz, ha a darabok utja kesz, es a req-ek mennek. */
E_BOOL_T eFwupdV2DlRunning(void);

/* Igaz, ha mindket azonosito ervenyes (D-002). */
E_BOOL_T eFwupdV2IdsOk(void);
/* Igaz, ha pc_id ervenyes azonosito: 1..ul_max karakter az [A-Za-z0-9_.-]
 * halmazbol (lezaro nullaval). */
E_BOOL_T eFwupdV2IdValid(const char* pc_id, uint32_t ul_max);

/* A kuldesre varo status tartalma, vagy ptrNULL. A szallitas a kuldes
 * elfogadasakor a vFwupdV2StatusSent()-et, a kiment uzenet utan a
 * vFwupdV2StatusDone()-t hivja (az st=reboot utan ekkor indul ujra). */
const char* pcFwupdV2Status(void);
void vFwupdV2StatusSent(void);
void vFwupdV2StatusDone(void);
/* A kuldesre varo req tartalma (a hivaskor epul), vagy ptrNULL; az
 * elfogadasakor vFwupdV2ReqSent(). */
const char* pcFwupdV2Req(void);
void vFwupdV2ReqSent(void);

const fwupd_v2_stat_t* pxFwupdV2Stat(void);
/* A szallitas csonka uzenete (pl. a status topic nem fer el): trunc= szamlalo. */
void vFwupdV2Trunc(void);
/* Allapot a konzolhoz (tobb sor, CR LF-fel elvalasztva); pc_dlFlag a
 * szallitas jelzese az allapot utan (pl. "/run", "/sub", ""). */
void vFwupdV2StatusText(fwupd_txt_t* px_txt, const char* pc_dlFlag);

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/

#endif /* not defined THIS_IS_FWUPD_V2 */

#endif /* not defined FWUPD_V2_H */
