#ifndef FWUPD_CORE_H
#define FWUPD_CORE_H

/*------------------------------------------------------------------------------
 * A frissites magja, a szallitastol fuggetlenul: a bejelentett kep elbiralasa,
 * a tar torlese, a darabok beirasa es nyilvantartasa, az ellenorzes (a kep
 * azonositoja + Ed25519), a tiltolista, az ujrainditas.
 *
 * A szallitas (pl. src/transport/mqtt/fwupd_mqtt.c) hivja: a bejelentest az
 * eFwupdCoreOffer()-rel adja at, a darabot a pucFwupdCoreChunkBuf() pufferbe
 * dekodolja, es az eFwupdCoreChunkPut()-tal adja at; a feladatabol hivja a
 * eFwupdCoreStep()-et, es az esemenyei szerint jelent.
 *----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Global
 *----------------------------------------------------------------------------*/
#include "fwupd_defs.h"
#include "fwupd_port.h"
#include "fwupd_util.h"

typedef enum {
  E_FWUPD_ST_INIT = 0,   /* indulas: ha a tar elavult, torles */
  E_FWUPD_ST_IDLE,       /* nincs letoltes */
  E_FWUPD_ST_ERASE,      /* a tar torlese a letoltes elott */
  E_FWUPD_ST_DL,         /* letoltes: a szallitas darabokat ad */
  E_FWUPD_ST_VERIFY,     /* a kep ellenorzese */
  E_FWUPD_ST_BADERASE,   /* rossz kep: a tar torlese (kulonben a bootloader telepitene) */
  E_FWUPD_ST_REBOOT      /* jo kep: a szallitas jelent, utana ujrainditas */
} E_FWUPD_ST_T;

/* A bejelentes elbiralasa */
typedef enum {
  E_FWUPD_OFFER_IGNORE = 0, /* tiltott kep, vagy most nem valthatunk (torles, ellenorzes) */
  E_FWUPD_OFFER_OWN,        /* a futo program: nincs teendo (egy folyo letoltes megszakad) */
  E_FWUPD_OFFER_SAME,       /* ezt toltjuk mar (az alairas a legujabb bejelentese) */
  E_FWUPD_OFFER_START,      /* uj kep: torles, utana letoltes */
  E_FWUPD_OFFER_RESUME,     /* felbehagyott letoltes folytatasa (torles nelkul) */
  E_FWUPD_OFFER_BAD_LEN,    /* rossz kep: tiltolistara kerult */
  E_FWUPD_OFFER_BAD_CHUNK,
  E_FWUPD_OFFER_BAD_SIG     /* nincs alairas */
} E_FWUPD_OFFER_T;

/* Egy darab atadasa */
typedef enum {
  E_FWUPD_CHUNK_OK = 0,     /* elfogadva, a beiras elindul */
  E_FWUPD_CHUNK_BAD,        /* rossz index vagy hossz, vagy nem letoltes allapot */
  E_FWUPD_CHUNK_DUP         /* mar megvan */
} E_FWUPD_CHUNK_T;

/* A lepes esemenyei: a szallitas ezek szerint jelent */
typedef enum {
  E_FWUPD_EV_NONE = 0,
  E_FWUPD_EV_DL,            /* a torles kesz: a letoltes indulhat */
  E_FWUPD_EV_ABORT,         /* a letoltes megszakadt (iras- vagy torleshiba; ok: pcFwupdCoreWhy) */
  E_FWUPD_EV_PROGRESS,      /* egy darab beirva */
  E_FWUPD_EV_VERIFY,        /* minden darab megvan, ellenorzes */
  E_FWUPD_EV_BAD_MD5,       /* a kep azonositoja rossz */
  E_FWUPD_EV_BAD_SIG,       /* az alairas rossz */
  E_FWUPD_EV_REBOOT         /* jo kep: st=reboot, utana vFwupdCoreRebootSent() */
} E_FWUPD_EV_T;

/* A bejelentes adatai */
typedef struct {
  uint8_t ucaId[16];
  uint8_t ucaSig[64];
  E_BOOL_T eHasSig;
  uint32_t ulLen;
  uint32_t ulChunk;
  char caVer[fwupdVER_MAX + 1UL];
} fwupd_offer_t;

/* Szamlalok (a konzolhoz) */
typedef struct {
  uint32_t ulChunks;    /* elfogadott darab */
  uint32_t ulDup;
  uint32_t ulBadChunk;
  uint32_t ulBusy;      /* a puffer foglalt volt */
  uint32_t ulWriteErr;
  uint32_t ulAborts;
  uint32_t ulBadImages;
} fwupd_core_stat_t;

#ifdef THIS_IS_FWUPD_CORE
/*------------------------------------------------------------------------------
 * Constants
 *----------------------------------------------------------------------------*/
static const char* const pcaStateName[] = {
  "init", "idle", "erase", "dl", "verify", "baderase", "reboot"
};

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/
static E_FWUPD_ST_T eState;
static uint32_t ulStateTime;
static E_BOOL_T (*eQuietFn)(void);
static void (*vStepDoneFn)(void);

/* a futo program */
static uint8_t ucaOwnId[16];
static E_BOOL_T eOwnIdOk;

/* a cel-kep */
static E_BOOL_T eTgtValid;     /* a tar erre a celra torolve, a bitterkep ervenyes */
static uint8_t ucaTgtId[16];
static uint8_t ucaTgtSig[64];
static char caTgtVer[fwupdVER_MAX + 1UL];
static uint32_t ulTgtLen;
static uint32_t ulTgtChunk;
static uint32_t ulTgtChunks;
static uint8_t ucaGot[fwupdMAP_BYTES];
static uint32_t ulGotBytes;
static uint32_t ulGotChunks;

/* a darab (a szallitas dekodolja bele; amig a beiras tart, foglalt) */
static uint8_t ucaChunk[fwupdCHUNK_MAX];
static E_BOOL_T eChunkFull;
static uint32_t ulChunkIdx;
static uint32_t ulChunkLen;

/* torles, ellenorzes */
static E_BOOL_T eEraseStarted;   /* indulaskori torles: nem var csendre */
static E_BOOL_T eQuietWait;      /* a torles lepese csendre var ulQuietSince ota */
static uint32_t ulQuietSince;
static E_FWUPD_ST_T eAfterErase;
#ifdef fwupdSTALE_INVALIDATE
static E_BOOL_T eInvalidateOnly;  /* indulaskori torles: csak a tar ervenytelenitese (D-011) */
#endif
static uint32_t ucVerifyStep;
static uint32_t ulVerifyPos;
static E_BOOL_T eRebootSent;

/* tiltolista: az MD5, es ha a hiba az alairase, az alairas is; igy egy rossz
 * alairasu bejelentes nem tiltja a jo alairasu, azonos kepet */
typedef enum {
  E_BAD_EMPTY = 0,
  E_BAD_ANY,        /* a kep maga rossz (md5, len, chunk): minden alairassal */
  E_BAD_UNSIGNED,   /* alairas nelkuli bejelentes */
  E_BAD_SIG         /* ez az alairas rossz */
} E_BAD_KIND_T;
typedef struct {
  E_BAD_KIND_T eKind;
  uint8_t ucaId[16];
  uint8_t ucaSig[64];
} fwupd_bad_t;
static fwupd_bad_t xaBad[fwupdBAD_MAX];
static uint32_t ulBadNext;
static uint8_t ucaIdFail[16];
static uint32_t ulIdFailCnt;

static fwupd_core_stat_t xStat;
static char caWhy[12];

/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
static void prvvSetState(E_FWUPD_ST_T e_state);
static void prvvSetWhy(const char* pc_why);
static void prvvSetGot(uint32_t ul_idx);
static E_BOOL_T prveIsBad(const uint8_t* puc_id, const uint8_t* puc_sig);
static void prvvAddBad(E_BAD_KIND_T e_kind, const uint8_t* puc_id, const uint8_t* puc_sig);
static void prvvRejectTarget(const uint8_t* puc_id, const char* pc_why);
static E_BOOL_T prveChunkOk(uint32_t ul_chunk);
E_FWUPD_OFFER_T eFwupdCoreOffer(const fwupd_offer_t* px_offer);
void vFwupdCoreAbort(const char* pc_why);
void vFwupdCoreRebootSent(void);
uint8_t* pucFwupdCoreChunkBuf(void);
uint32_t ulFwupdCoreChunkLen(uint32_t ul_idx);
E_BOOL_T eFwupdCoreHave(uint32_t ul_idx);
E_FWUPD_CHUNK_T eFwupdCoreChunkPut(uint32_t ul_idx, uint32_t ul_len);
static E_FWUPD_RES_T prveWriteStep(void);
static E_FWUPD_RES_T prveVerifyStep(E_BOOL_T* pe_sigBad);
static E_FWUPD_RES_T prveEraseStep(void);
E_FWUPD_EV_T eFwupdCoreStep(void);
E_FWUPD_ST_T eFwupdCoreState(void);
const char* pcFwupdCoreStateName(void);
const uint8_t* pucFwupdCoreTargetId(void);
const char* pcFwupdCoreTargetVer(void);
E_BOOL_T eFwupdCoreTargetValid(void);
uint32_t ulFwupdCoreLen(void);
uint32_t ulFwupdCoreChunk(void);
uint32_t ulFwupdCoreChunkCount(void);
uint32_t ulFwupdCoreGotBytes(void);
uint32_t ulFwupdCoreGotChunks(void);
const char* pcFwupdCoreWhy(void);
const fwupd_core_stat_t* pxFwupdCoreStat(void);
E_BOOL_T eFwupdCoreOwnId(uint8_t* puc_id);
void vFwupdCoreSetQuietFn(E_BOOL_T (*e_quiet)(void));
void vFwupdCoreSetStepDoneFn(void (*v_done)(void));
E_BOOL_T eFwupdCoreStartupDone(void);
void vFwupdCoreInit(void);

#endif /* defined THIS_IS_FWUPD_CORE */

#ifndef THIS_IS_FWUPD_CORE
/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
void vFwupdCoreInit(void);
/* A torles elott a szallitas ezzel jelzi, hogy a kapcsolat csendes (ptrNULL: mindig). */
void vFwupdCoreSetQuietFn(E_BOOL_T (*e_quiet)(void));
/* A torles egy csendre vart lepese utan hivja (ptrNULL: semmi); a projekt
 * ezzel jelezheti, hogy az allas veget ert (pl. UDP-szallitas, D-008). */
void vFwupdCoreSetStepDoneFn(void (*v_done)(void));
/* Igaz, ha a mag elhagyta az indulast, es az indulaskori torles (az elavult
 * tar, csendre varas nelkul) is veget ert, ha volt. A projekt eddig tarthatja
 * vissza, amit a torles zavarna (pl. LAN-kartya: RDY, GOOSE; D-008). */
E_BOOL_T eFwupdCoreStartupDone(void);

E_FWUPD_OFFER_T eFwupdCoreOffer(const fwupd_offer_t* px_offer);
void vFwupdCoreAbort(const char* pc_why);
E_FWUPD_EV_T eFwupdCoreStep(void);
void vFwupdCoreRebootSent(void);

/* A darab puffere (fwupdCHUNK_MAX bajt); ptrNULL, ha nem letoltes allapot
 * vagy a puffer foglalt (az elozo darab beirasa tart). */
uint8_t* pucFwupdCoreChunkBuf(void);
/* A pufferbe dekodolt darab atadasa; a CRC-t a szallitas ellenorizte. */
E_FWUPD_CHUNK_T eFwupdCoreChunkPut(uint32_t ul_idx, uint32_t ul_len);
/* Az ul_idx. darab elvart hossza (0, ha nincs ilyen darab). */
uint32_t ulFwupdCoreChunkLen(uint32_t ul_idx);
E_BOOL_T eFwupdCoreHave(uint32_t ul_idx);

E_FWUPD_ST_T eFwupdCoreState(void);
const char* pcFwupdCoreStateName(void);
const uint8_t* pucFwupdCoreTargetId(void);
const char* pcFwupdCoreTargetVer(void);
E_BOOL_T eFwupdCoreTargetValid(void);
uint32_t ulFwupdCoreLen(void);
uint32_t ulFwupdCoreChunk(void);
uint32_t ulFwupdCoreChunkCount(void);
uint32_t ulFwupdCoreGotBytes(void);
uint32_t ulFwupdCoreGotChunks(void);
E_BOOL_T eFwupdCoreOwnId(uint8_t* puc_id);
const char* pcFwupdCoreWhy(void);
const fwupd_core_stat_t* pxFwupdCoreStat(void);

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/

#endif /* not defined THIS_IS_FWUPD_CORE */

#endif /* not defined FWUPD_CORE_H */
