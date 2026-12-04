#include "fwupd_core.h"
#include "fwupd_port.h"
#include "fwupd_util.h"

/*------------------------------------------------------------------------------
 * Allapot
 *----------------------------------------------------------------------------*/
static const char * const pcaStateName[] = {
  "init", "idle", "erase", "dl", "verify", "baderase", "reboot"
};

static E_FWUPD_ST_T eState;
static uint32_t ulStateTime;
static E_BOOL_T (*eQuietFn)(void);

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
 * Segedek
 *----------------------------------------------------------------------------*/
static void prvvSetState(E_FWUPD_ST_T e_state) {
  eState = e_state;
  ulStateTime = ulFwupdPortMs();
}
/*----------------------------------------------------------------------------*/

static void prvvSetWhy(const char *pc_why) {
  uint32_t ul_I;

  ul_I = 0UL;
  while ((ul_I < ((sizeof caWhy) - 1UL)) and (pc_why[ul_I] not_eq (char)CHAR_CODE_NULL)) {
    caWhy[ul_I] = pc_why[ul_I];
    ul_I++;
  }
  caWhy[ul_I] = (char)CHAR_CODE_NULL;
}
/*----------------------------------------------------------------------------*/

static void prvvSetGot(uint32_t ul_idx) {
  ucaGot[ul_idx >> 3] or_eq (uint8_t)(1U << (ul_idx bitand 7UL));
}
/*----------------------------------------------------------------------------*/

/* puc_sig: a bejelentes alairasa, vagy ptrNULL, ha nincs */
static E_BOOL_T prveIsBad(const uint8_t *puc_id, const uint8_t *puc_sig) {
  uint32_t ul_I;
  fwupd_bad_t *px_B;

  for (ul_I = 0UL; ul_I < fwupdBAD_MAX; ul_I++) {
    px_B = ptr(xaBad[ul_I]);
    if ((px_B->eKind not_eq E_BAD_EMPTY) and (eFwupdBytesEq(px_B->ucaId, puc_id, 16UL) eq_eq E_BOOL_TRUE)) {
      if (px_B->eKind eq_eq E_BAD_ANY) { return E_BOOL_TRUE; } else { ; }
      if ((px_B->eKind eq_eq E_BAD_UNSIGNED) and (puc_sig eq_eq ptrNULL)) { return E_BOOL_TRUE; } else { ; }
      if ((px_B->eKind eq_eq E_BAD_SIG) and (puc_sig not_eq ptrNULL)
          and (eFwupdBytesEq(px_B->ucaSig, puc_sig, 64UL) eq_eq E_BOOL_TRUE)) { return E_BOOL_TRUE; } else { ; }
    } else { ; }
  }
  return E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

/* puc_sig csak E_BAD_SIG-nel kell */
static void prvvAddBad(E_BAD_KIND_T e_kind, const uint8_t *puc_id, const uint8_t *puc_sig) {
  uint32_t ul_I;
  fwupd_bad_t *px_B;

  if (prveIsBad(puc_id, (e_kind eq_eq E_BAD_UNSIGNED) ? (const uint8_t *)ptrNULL : puc_sig) eq_eq E_BOOL_TRUE) {
    if (e_kind not_eq E_BAD_ANY) { return; } else { ; }
  } else { ; }
  px_B = ptr(xaBad[ulBadNext]);
  px_B->eKind = e_kind;
  vFwupdBytesCopy(px_B->ucaId, puc_id, 16UL);
  for (ul_I = 0UL; ul_I < 64UL; ul_I++) { px_B->ucaSig[ul_I] = (e_kind eq_eq E_BAD_SIG) ? puc_sig[ul_I] : 0U; }
  ulBadNext = (ulBadNext + 1UL) % fwupdBAD_MAX;
}
/*----------------------------------------------------------------------------*/

/* Rossz bejelentes: a cel (a jelenteshez) az uj kep, de nem ervenyes. */
static void prvvRejectTarget(const uint8_t *puc_id, const char *pc_why) {
  eTgtValid = E_BOOL_FALSE;
  vFwupdBytesCopy(ucaTgtId, puc_id, 16UL);
  prvvSetWhy(pc_why);
}
/*----------------------------------------------------------------------------*/

static E_BOOL_T prveChunkOk(uint32_t ul_chunk) {
  uint32_t ul_C;

  for (ul_C = 32UL; ul_C <= 1024UL; ul_C <<= 1) {
    if ((ul_C eq_eq ul_chunk) and (ul_C >= fwupdCHUNK_MIN) and (ul_C <= fwupdCHUNK_MAX)) { return E_BOOL_TRUE; } else { ; }
  }
  return E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * A bejelentes
 *----------------------------------------------------------------------------*/
E_FWUPD_OFFER_T eFwupdCoreOffer(const fwupd_offer_t *px_offer) {
  uint32_t ul_I;
  E_BOOL_T e_Dl;

  e_Dl = (eState eq_eq E_FWUPD_ST_DL) ? E_BOOL_TRUE : E_BOOL_FALSE;
  /* a futo program: nincs teendo (egy folyo letoltes megszakad: visszalepes) */
  if ((eOwnIdOk eq_eq E_BOOL_TRUE) and (eFwupdBytesEq(px_offer->ucaId, ucaOwnId, 16UL) eq_eq E_BOOL_TRUE)) {
    if (e_Dl eq_eq E_BOOL_TRUE) { vFwupdCoreAbort("own"); } else { ; }
    return E_FWUPD_OFFER_OWN;
  } else { ; }
  if (prveIsBad(px_offer->ucaId, (px_offer->eHasSig eq_eq E_BOOL_TRUE) ? px_offer->ucaSig : (const uint8_t *)ptrNULL) eq_eq E_BOOL_TRUE) {
    return E_FWUPD_OFFER_IGNORE;
  } else { ; }
  /* mar ezt toltjuk; az alairas a legujabb bejelentese (ugyanaz a kep ujra
   * alairva is erkezhet: a regi alairassal a jo kep tiltolistara kerulne) */
  if (((e_Dl eq_eq E_BOOL_TRUE) or (eState eq_eq E_FWUPD_ST_ERASE))
      and (eFwupdBytesEq(px_offer->ucaId, ucaTgtId, 16UL) eq_eq E_BOOL_TRUE)) {
    if (px_offer->eHasSig eq_eq E_BOOL_TRUE) {
      vFwupdBytesCopy(ucaTgtSig, px_offer->ucaSig, 64UL);
      vFwupdBytesCopy((uint8_t *)caTgtVer, (const uint8_t *)px_offer->caVer, (uint32_t)(sizeof caTgtVer));
    } else { ; }
    return E_FWUPD_OFFER_SAME;
  } else { ; }
  /* torles, ellenorzes, ujrainditas kozben nem valtunk */
  if ((eState not_eq E_FWUPD_ST_IDLE) and (e_Dl not_eq E_BOOL_TRUE)) { return E_FWUPD_OFFER_IGNORE; } else { ; }
  /* mas kep jott, mint amit toltunk */
  if (e_Dl eq_eq E_BOOL_TRUE) { vFwupdCoreAbort("newimg"); } else { ; }
  if ((px_offer->ulLen eq_eq 0UL) or (px_offer->ulLen > fwupdSTORE_SIZE)) {
    prvvRejectTarget(px_offer->ucaId, "len");
    prvvAddBad(E_BAD_ANY, px_offer->ucaId, (const uint8_t *)ptrNULL);
    return E_FWUPD_OFFER_BAD_LEN;
  } else { ; }
  if (prveChunkOk(px_offer->ulChunk) not_eq E_BOOL_TRUE) {
    prvvRejectTarget(px_offer->ucaId, "chunk");
    prvvAddBad(E_BAD_ANY, px_offer->ucaId, (const uint8_t *)ptrNULL);
    return E_FWUPD_OFFER_BAD_CHUNK;
  } else { ; }
  /* alairas nelkuli kepet nem toltunk le (D-009) */
  if (px_offer->eHasSig not_eq E_BOOL_TRUE) {
    prvvRejectTarget(px_offer->ucaId, "sig");
    prvvAddBad(E_BAD_UNSIGNED, px_offer->ucaId, (const uint8_t *)ptrNULL);
    return E_FWUPD_OFFER_BAD_SIG;
  } else { ; }
  vFwupdBytesCopy((uint8_t *)caTgtVer, (const uint8_t *)px_offer->caVer, (uint32_t)(sizeof caTgtVer));
  /* Folytathato: ugyanaz a kep, ugyanazzal a darabmerettel es alairassal, a tar
   * erre van torolve, es a bitterkep a RAM-ban. */
  if ((eTgtValid eq_eq E_BOOL_TRUE) and (eFwupdBytesEq(px_offer->ucaId, ucaTgtId, 16UL) eq_eq E_BOOL_TRUE)
      and (px_offer->ulLen eq_eq ulTgtLen) and (px_offer->ulChunk eq_eq ulTgtChunk)
      and (eFwupdBytesEq(px_offer->ucaSig, ucaTgtSig, 64UL) eq_eq E_BOOL_TRUE)) {
    eChunkFull = E_BOOL_FALSE;
    prvvSetState(E_FWUPD_ST_DL);
    return E_FWUPD_OFFER_RESUME;
  } else { ; }
  vFwupdBytesCopy(ucaTgtId, px_offer->ucaId, 16UL);
  vFwupdBytesCopy(ucaTgtSig, px_offer->ucaSig, 64UL);
  eTgtValid = E_BOOL_FALSE;
  ulTgtLen = px_offer->ulLen;
  ulTgtChunk = px_offer->ulChunk;
  ulTgtChunks = (ulTgtLen + ulTgtChunk - 1UL) / ulTgtChunk;
  for (ul_I = 0UL; ul_I < fwupdMAP_BYTES; ul_I++) { ucaGot[ul_I] = 0U; }
  ulGotBytes = 0UL;
  ulGotChunks = 0UL;
  eEraseStarted = E_BOOL_FALSE;
  eQuietWait = E_BOOL_FALSE;
  eAfterErase = E_FWUPD_ST_DL;
  prvvSetState(E_FWUPD_ST_ERASE);
  return E_FWUPD_OFFER_START;
}
/*----------------------------------------------------------------------------*/

/* A letoltes abbahagyasa (a bitterkep marad: ugyanarra a kepre folytathato). */
void vFwupdCoreAbort(const char *pc_why) {
  if (eState not_eq E_FWUPD_ST_DL) { return; } else { ; }
  /* a folyo beiras felbeszakadna: a reszben irt terulet csak torlessel javithato */
  if (eChunkFull eq_eq E_BOOL_TRUE) { eTgtValid = E_BOOL_FALSE; } else { ; }
  eChunkFull = E_BOOL_FALSE;
  xStat.ulAborts++;
  prvvSetWhy(pc_why);
  prvvSetState(E_FWUPD_ST_IDLE);
}
/*----------------------------------------------------------------------------*/

void vFwupdCoreRebootSent(void) {
  eRebootSent = E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Darabok
 *----------------------------------------------------------------------------*/
uint8_t *pucFwupdCoreChunkBuf(void) {
  if (eState not_eq E_FWUPD_ST_DL) { return (uint8_t *)ptrNULL; } else { ; }
  if (eChunkFull eq_eq E_BOOL_TRUE) { xStat.ulBusy++; return (uint8_t *)ptrNULL; } else { ; }
  return ucaChunk;
}
/*----------------------------------------------------------------------------*/

uint32_t ulFwupdCoreChunkLen(uint32_t ul_idx) {
  if ((ulTgtChunk eq_eq 0UL) or (ul_idx >= ulTgtChunks)) { return 0UL; } else { ; }
  return ((ul_idx + 1UL) < ulTgtChunks) ? ulTgtChunk : (ulTgtLen - (ul_idx * ulTgtChunk));
}
/*----------------------------------------------------------------------------*/

E_BOOL_T eFwupdCoreHave(uint32_t ul_idx) {
  if (ul_idx >= ulTgtChunks) { return E_BOOL_FALSE; } else { ; }
  return ((ucaGot[ul_idx >> 3] bitand (uint8_t)(1U << (ul_idx bitand 7UL))) not_eq 0U) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

E_FWUPD_CHUNK_T eFwupdCoreChunkPut(uint32_t ul_idx, uint32_t ul_len) {
  if ((eState eq_eq E_FWUPD_ST_DL) and (eFwupdCoreHave(ul_idx) eq_eq E_BOOL_TRUE)) { xStat.ulDup++; return E_FWUPD_CHUNK_DUP; } else { ; }
  if ((eState not_eq E_FWUPD_ST_DL) or (eChunkFull eq_eq E_BOOL_TRUE)
      or (ul_len eq_eq 0UL) or (ul_len not_eq ulFwupdCoreChunkLen(ul_idx))) { xStat.ulBadChunk++; return E_FWUPD_CHUNK_BAD; } else { ; }
  ulChunkIdx = ul_idx;
  ulChunkLen = ul_len;
  eChunkFull = E_BOOL_TRUE;
  xStat.ulChunks++;
  return E_FWUPD_CHUNK_OK;
}
/*----------------------------------------------------------------------------*/

/* A darab beirasa es visszaolvasasa. Visszateres: BUSY, amig tart; OK: kesz;
 * ERR: a beiras vagy a visszaolvasas hibas. */
static E_FWUPD_RES_T prveWriteStep(void) {
  E_FWUPD_RES_T e_Res;
  uint8_t uca_Rd[32];
  uint32_t ul_Pos;
  uint32_t ul_N;
  uint32_t ul_Ofs;

  ul_Ofs = ulChunkIdx * ulTgtChunk;
  e_Res = eFwupdPortWrite(ul_Ofs, ucaChunk, ulChunkLen);
  if (e_Res not_eq E_FWUPD_RES_OK) { return e_Res; } else { ; }
  for (ul_Pos = 0UL; ul_Pos < ulChunkLen; ul_Pos += ul_N) {
    ul_N = ulChunkLen - ul_Pos;
    if (ul_N > (uint32_t)(sizeof uca_Rd)) { ul_N = (uint32_t)(sizeof uca_Rd); } else { ; }
    vFwupdPortRead(ul_Ofs + ul_Pos, uca_Rd, ul_N);
    if (eFwupdBytesEq(uca_Rd, ptr(ucaChunk[ul_Pos]), ul_N) not_eq E_BOOL_TRUE) { return E_FWUPD_RES_ERR; } else { ; }
  }
  return E_FWUPD_RES_OK;
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Az ellenorzes: a kep azonositoja (a portolasi reteg szabalya), majd az
 * Ed25519 a teljes kepre, ahogy a tarban all (D-009).
 * Visszateres: BUSY, amig tart; OK: jo kep; ERR: rossz (eSigBad szerint).
 *----------------------------------------------------------------------------*/
static E_FWUPD_RES_T prveVerifyStep(E_BOOL_T *pe_sigBad) {
  E_FWUPD_RES_T e_Res;
  uint32_t ul_N;

  *pe_sigBad = E_BOOL_FALSE;
  if (ucVerifyStep eq_eq 0UL) {
    e_Res = eFwupdPortCheckId(ucaTgtId, ulTgtLen);
    if (e_Res not_eq E_FWUPD_RES_OK) { return e_Res; } else { ; }
    vFwupdPortSigStart(ucaTgtSig);
    ulVerifyPos = 0UL;
    ucVerifyStep = 1UL;
    return E_FWUPD_RES_BUSY;
  } else { ; }
  if (ulVerifyPos < ulTgtLen) {
    ul_N = ulTgtLen - ulVerifyPos;
    if (ul_N > fwupdVERIFY_STEP) { ul_N = fwupdVERIFY_STEP; } else { ; }
    if (ul_N > (uint32_t)(sizeof ucaChunk)) { ul_N = (uint32_t)(sizeof ucaChunk); } else { ; }
    vFwupdPortRead(ulVerifyPos, ucaChunk, ul_N);
    vFwupdPortSigAdd(ucaChunk, ul_N);
    ulVerifyPos += ul_N;
    return E_FWUPD_RES_BUSY;
  } else { ; }
  if (eFwupdPortSigFinish() not_eq E_BOOL_TRUE) { *pe_sigBad = E_BOOL_TRUE; return E_FWUPD_RES_ERR; } else { ; }
  return E_FWUPD_RES_OK;
}
/*----------------------------------------------------------------------------*/

/* A tar torlese; minden lepese (mysc: egy-egy szektor) elott csendes
 * kapcsolatot var (a torles alatt a CPU allhat, a soros vonalon bajtok
 * veszhetnek el; a soros szallitas igy a valasza kimenete utan enged egy
 * szektort, D-006), lepesenkent legfeljebb fwupdT_IDLEWAIT_MS-ig, utana
 * barhogy. Az indulaskori torles (eEraseStarted) nem var. */
static E_FWUPD_RES_T prveEraseStep(void) {
  E_FWUPD_RES_T e_Res;

  if ((eEraseStarted not_eq E_BOOL_TRUE) and (eQuietFn not_eq ptrNULL)) {
    if (eQuietWait not_eq E_BOOL_TRUE) { eQuietWait = E_BOOL_TRUE; ulQuietSince = ulFwupdPortMs(); } else { ; }
    if ((eQuietFn() not_eq E_BOOL_TRUE) and ((ulFwupdPortMs() - ulQuietSince) < fwupdT_IDLEWAIT_MS)) { return E_FWUPD_RES_BUSY; } else { ; }
    eQuietWait = E_BOOL_FALSE;
  } else { ; }
  e_Res = eFwupdPortErase();
  if (e_Res not_eq E_FWUPD_RES_BUSY) { eEraseStarted = E_BOOL_FALSE; eQuietWait = E_BOOL_FALSE; } else { ; }
  return e_Res;
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * A lepes (a szallitas feladatabol)
 *----------------------------------------------------------------------------*/
E_FWUPD_EV_T eFwupdCoreStep(void) {
  E_FWUPD_RES_T e_Res;
  E_BOOL_T e_SigBad;

  switch (eState) {
    case E_FWUPD_ST_INIT:
      /* Ha a tar elavult (mysc: a futo program all benne, egy frissites utan),
       * toroljuk: kulonben egy kesobbi SWD-s beiras utan a bootloader ezt
       * masolna vissza. */
      if (eFwupdPortStoreStale() eq_eq E_BOOL_TRUE) {
        eEraseStarted = E_BOOL_TRUE;
        eAfterErase = E_FWUPD_ST_IDLE;
        prvvSetState(E_FWUPD_ST_ERASE);
      } else { prvvSetState(E_FWUPD_ST_IDLE); }
      return E_FWUPD_EV_NONE;

    case E_FWUPD_ST_ERASE:
    case E_FWUPD_ST_BADERASE:
      e_Res = prveEraseStep();
      if (e_Res eq_eq E_FWUPD_RES_BUSY) { return E_FWUPD_EV_NONE; } else { ; }
      if (eState eq_eq E_FWUPD_ST_BADERASE) { eTgtValid = E_BOOL_FALSE; prvvSetState(E_FWUPD_ST_IDLE); return E_FWUPD_EV_NONE; } else { ; }
      if (e_Res not_eq E_FWUPD_RES_OK) {
        xStat.ulWriteErr++;
        prvvSetWhy("erase");
        eTgtValid = E_BOOL_FALSE;
        prvvSetState(E_FWUPD_ST_IDLE);
        return (eAfterErase eq_eq E_FWUPD_ST_DL) ? E_FWUPD_EV_ABORT : E_FWUPD_EV_NONE;
      } else { ; }
      if (eAfterErase eq_eq E_FWUPD_ST_DL) {
        eTgtValid = E_BOOL_TRUE;
        eChunkFull = E_BOOL_FALSE;
        prvvSetState(E_FWUPD_ST_DL);
        return E_FWUPD_EV_DL;
      } else { ; }
      prvvSetState(E_FWUPD_ST_IDLE);
      return E_FWUPD_EV_NONE;

    case E_FWUPD_ST_DL:
      if (eChunkFull eq_eq E_BOOL_TRUE) {
        e_Res = prveWriteStep();
        if (e_Res eq_eq E_FWUPD_RES_BUSY) { return E_FWUPD_EV_NONE; } else { ; }
        eChunkFull = E_BOOL_FALSE;
        if (e_Res not_eq E_FWUPD_RES_OK) {
          /* a reszben beirt teruletet csak torles javitja: elolrol */
          xStat.ulWriteErr++;
          eTgtValid = E_BOOL_FALSE;
          vFwupdCoreAbort("verify");
          return E_FWUPD_EV_ABORT;
        } else { ; }
        prvvSetGot(ulChunkIdx);
        ulGotBytes += ulChunkLen;
        ulGotChunks++;
        if (ulGotChunks >= ulTgtChunks) {
          ucVerifyStep = 0UL;
          prvvSetState(E_FWUPD_ST_VERIFY);
          return E_FWUPD_EV_VERIFY;
        } else { ; }
        return E_FWUPD_EV_PROGRESS;
      } else { ; }
      return E_FWUPD_EV_NONE;

    case E_FWUPD_ST_VERIFY:
      e_Res = prveVerifyStep(ptr(e_SigBad));
      if (e_Res eq_eq E_FWUPD_RES_BUSY) { return E_FWUPD_EV_NONE; } else { ; }
      if (e_Res eq_eq E_FWUPD_RES_OK) {
        ulIdFailCnt = 0UL;
        eRebootSent = E_BOOL_FALSE;
        prvvSetState(E_FWUPD_ST_REBOOT);
        return E_FWUPD_EV_REBOOT;
      } else { ; }
      /* Rossz kep: torles, kulonben a bootloader (ha az azonosito stimmel)
       * telepitene. */
      xStat.ulBadImages++;
      eEraseStarted = E_BOOL_FALSE;
  eQuietWait = E_BOOL_FALSE;
      prvvSetState(E_FWUPD_ST_BADERASE);
      if (e_SigBad eq_eq E_BOOL_TRUE) {
        /* rossz alairas: azonnal tiltva (az azonosito jo volt, atviteli hiba nem okozhatja) */
        prvvAddBad(E_BAD_SIG, ucaTgtId, ucaTgtSig);
        prvvSetWhy("sig");
        return E_FWUPD_EV_BAD_SIG;
      } else { ; }
      /* rossz azonosito: csak a masodik egymas utani hiba utan tiltva (az
       * elso lehet atviteli hiba, amelyet a CRC sem fogott meg) */
      if ((ulIdFailCnt not_eq 0UL) and (eFwupdBytesEq(ucaIdFail, ucaTgtId, 16UL) eq_eq E_BOOL_TRUE)) {
        prvvAddBad(E_BAD_ANY, ucaTgtId, (const uint8_t *)ptrNULL);
        ulIdFailCnt = 0UL;
      } else {
        vFwupdBytesCopy(ucaIdFail, ucaTgtId, 16UL);
        ulIdFailCnt = 1UL;
      }
      prvvSetWhy("md5");
      return E_FWUPD_EV_BAD_MD5;

    case E_FWUPD_ST_REBOOT:
      /* az st=reboot kimegy (vagy lejar az ido), utana ujrainditas */
      if ((eRebootSent eq_eq E_BOOL_TRUE) or ((ulFwupdPortMs() - ulStateTime) >= fwupdT_REBOOT_MS)) {
        vFwupdPortReset();
      } else { ; }
      return E_FWUPD_EV_NONE;

    case E_FWUPD_ST_IDLE:
      return E_FWUPD_EV_NONE;

    default:
      prvvSetState(E_FWUPD_ST_IDLE);
      return E_FWUPD_EV_NONE;
  }
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Lekerdezesek
 *----------------------------------------------------------------------------*/
E_FWUPD_ST_T eFwupdCoreState(void) { return eState; }
const char *pcFwupdCoreStateName(void) { return pcaStateName[eState]; }
const uint8_t *pucFwupdCoreTargetId(void) { return ucaTgtId; }
const char *pcFwupdCoreTargetVer(void) { return caTgtVer; }
E_BOOL_T eFwupdCoreTargetValid(void) { return eTgtValid; }
uint32_t ulFwupdCoreLen(void) { return ulTgtLen; }
uint32_t ulFwupdCoreChunk(void) { return ulTgtChunk; }
uint32_t ulFwupdCoreChunkCount(void) { return ulTgtChunks; }
uint32_t ulFwupdCoreGotBytes(void) { return ulGotBytes; }
uint32_t ulFwupdCoreGotChunks(void) { return ulGotChunks; }
const char *pcFwupdCoreWhy(void) { return (caWhy[0] not_eq (char)CHAR_CODE_NULL) ? caWhy : "-"; }
const fwupd_core_stat_t *pxFwupdCoreStat(void) { return ptr(xStat); }
/*----------------------------------------------------------------------------*/

E_BOOL_T eFwupdCoreOwnId(uint8_t *puc_id) {
  if (eOwnIdOk eq_eq E_BOOL_TRUE) { vFwupdBytesCopy(puc_id, ucaOwnId, 16UL); } else { ; }
  return eOwnIdOk;
}
/*----------------------------------------------------------------------------*/

void vFwupdCoreSetQuietFn(E_BOOL_T (*e_quiet)(void)) {
  eQuietFn = e_quiet;
}
/*----------------------------------------------------------------------------*/

void vFwupdCoreInit(void) {
  uint32_t ul_I;

  eState = E_FWUPD_ST_INIT;
  ulStateTime = ulFwupdPortMs();
  eTgtValid = E_BOOL_FALSE;
  eChunkFull = E_BOOL_FALSE;
  eEraseStarted = E_BOOL_FALSE;
  eQuietWait = E_BOOL_FALSE;
  eRebootSent = E_BOOL_FALSE;
  ulTgtLen = 0UL;
  ulTgtChunk = 0UL;
  ulTgtChunks = 0UL;
  ulGotBytes = 0UL;
  ulGotChunks = 0UL;
  for (ul_I = 0UL; ul_I < 16UL; ul_I++) { ucaTgtId[ul_I] = 0U; }
  ulBadNext = 0UL;
  for (ul_I = 0UL; ul_I < fwupdBAD_MAX; ul_I++) { xaBad[ul_I].eKind = E_BAD_EMPTY; }
  ulIdFailCnt = 0UL;
  caTgtVer[0] = (char)CHAR_CODE_NULL;
  caWhy[0] = (char)CHAR_CODE_NULL;
  eOwnIdOk = eFwupdPortOwnId(ucaOwnId);
}
/*----------------------------------------------------------------------------*/
