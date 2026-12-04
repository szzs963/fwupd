#include "fwupd_mqtt.h"
#include "fwupd_transport.h"
#include "fwupd_core.h"
#include "fwupd_port.h"
#include "fwupd_mqtt_port.h"

/*------------------------------------------------------------------------------
 * Allapot
 *----------------------------------------------------------------------------*/
/* topicok */
static char caTopicInfo[48];
static char caTopicReq[48];
static char caTopicData[48];
static char caTopicStatus[16UL + (sizeof fwupdTYPE) + fwupdDEVICE_ID_MAX];
static fwupd_mqtt_sub_t xSubInfo;
static fwupd_mqtt_sub_t xSubData;

/* a beerkezett bejelentes (a visszahivas masolja, a feladat dolgozza fel) */
static char caInfo[fwupdINFO_MAX + 1UL];
static uint32_t ulInfoLen;
static E_BOOL_T eInfoNew;

/* letoltes */
static E_BOOL_T eDataSubAdded;   /* a feliratkozas kerve (ujrahivasa felesleges) */
static E_BOOL_T eDlRunning;      /* a feliratkozas megerositve, a req-ek mennek */
static uint32_t ulSubTime;
static uint32_t ulLastProgress;  /* az utolso beirt darab */
static uint32_t ulLastReqOrProg; /* az utolso req vagy beirt darab (a req ismetlesehez) */
static uint32_t ulLastDlStat;
static uint32_t ulWinFrom;       /* az aktualis ablak: [ulWinFrom, ulWinEnd) */
static uint32_t ulWinEnd;

/* kuldes */
static char caStatus[160UL + fwupdHW_ID_MAX];
static E_BOOL_T eStatusDue;
static E_BOOL_T eRebootQueued;   /* az st=reboot kuldese elindult */
/* "p=2 id=" 7, eszkozazonosito, " md5=" 5+32, " chunk=" 7+4, " from=" 6+10, " miss=" 6, bitterkep, lezaro */
static char caReq[80UL + fwupdDEVICE_ID_MAX + (2UL * fwupdWIN_BYTES)];
static E_BOOL_T eReqDue;
static E_BOOL_T eRunSent;
static uint32_t ulRunSentAt;

static fwupd_mqtt_stat_t xStat;

/*------------------------------------------------------------------------------
 * Segedek
 *----------------------------------------------------------------------------*/
/* Az ul_t ota eltelt ido, mindig friss oraval (a feladat elejen kiolvasott ido
 * regebbi lehet egy kozben feljegyzett idobelyegnel). */
static uint32_t prvulSince(uint32_t ul_t) {
  return ulFwupdPortMs() - ul_t;
}
/*----------------------------------------------------------------------------*/

static void prvvPutLe(uint8_t *puc_p, uint32_t ul_v, uint32_t ul_n) {
  uint32_t ul_I;

  for (ul_I = 0UL; ul_I < ul_n; ul_I++) { puc_p[ul_I] = (uint8_t)((ul_v >> (8UL * ul_I)) bitand 0xffUL); }
}
/*----------------------------------------------------------------------------*/

/* Igaz, ha pc_id ervenyes azonosito: 1..ul_max karakter a [A-Za-z0-9_.-]
 * halmazbol (a topicban es a mezokben ez megy at minden kliensen). */
static E_BOOL_T prveIdOk(const char *pc_id, uint32_t ul_max) {
  uint32_t ul_I;
  char c_C;

  if (pc_id eq_eq ptrNULL) { return E_BOOL_FALSE; } else { ; }
  for (ul_I = 0UL; pc_id[ul_I] not_eq (char)CHAR_CODE_NULL; ul_I++) {
    if (ul_I >= ul_max) { return E_BOOL_FALSE; } else { ; }
    c_C = pc_id[ul_I];
    if (((c_C >= 'A') and (c_C <= 'Z')) or ((c_C >= 'a') and (c_C <= 'z')) or ((c_C >= '0') and (c_C <= '9'))
        or (c_C eq_eq '_') or (c_C eq_eq '.') or (c_C eq_eq '-')) { ; } else { return E_BOOL_FALSE; }
  }
  return (ul_I > 0UL) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

/* Igaz, ha mindket azonosito ervenyes (D-002): addig sem status, sem req nem
 * megy ki (pl. a MasterGoodban az IP a WAN-kartya indulasa utan derul ki). */
static E_BOOL_T prveIdsOk(void) {
  if (prveIdOk(fwupdDEVICE_ID(), fwupdDEVICE_ID_MAX) not_eq E_BOOL_TRUE) { return E_BOOL_FALSE; } else { ; }
  return prveIdOk(fwupdHW_ID(), fwupdHW_ID_MAX);
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Allapotjelentes: p=2 st=... (QoS 0); egyszerre egy var kuldesre, az ujabb
 * felulirja.
 *----------------------------------------------------------------------------*/
static void prvvStatus(const char *pc_st, const char *pc_why) {
  fwupd_txt_t x_Txt;
  uint8_t uca_Own[16];
  uint32_t ul_Chunks;
  uint32_t ul_Got;

  /* azonositok nelkul nem jelentunk (a hw= mezo es a topic belole keszul) */
  if (prveIdsOk() not_eq E_BOOL_TRUE) { return; } else { ; }
  vFwupdTxtInit(ptr(x_Txt), caStatus, (uint32_t)(sizeof caStatus));
  vFwupdTxtStr(ptr(x_Txt), "p=" fwupdPROTO " st=");
  vFwupdTxtStr(ptr(x_Txt), pc_st);
  /* a hardverazonosito minden allapotban, az st= utan (D-003) */
  vFwupdTxtStr(ptr(x_Txt), " hw=");
  vFwupdTxtStr(ptr(x_Txt), fwupdHW_ID());
  if ((pc_st[0] eq_eq 'r') and (pc_st[1] eq_eq 'u')) {
    /* run: a futo program */
    vFwupdTxtStr(ptr(x_Txt), " v=");
    vFwupdTxtStr(ptr(x_Txt), pcFwupdPortVersion());
    vFwupdTxtStr(ptr(x_Txt), " md5=");
    if (eFwupdCoreOwnId(uca_Own) eq_eq E_BOOL_TRUE) { vFwupdTxtHex(ptr(x_Txt), uca_Own, 16UL); } else { vFwupdTxtStr(ptr(x_Txt), "unknown"); }
    eRunSent = E_BOOL_TRUE;
    ulRunSentAt = ulFwupdPortMs();
  } else {
    vFwupdTxtStr(ptr(x_Txt), " md5=");
    vFwupdTxtHex(ptr(x_Txt), pucFwupdCoreTargetId(), 16UL);
    if ((pc_st[0] eq_eq 'd') and (pc_st[1] eq_eq 'l')) {
      ul_Chunks = ulFwupdCoreChunkCount();
      ul_Got = ulFwupdCoreGotChunks();
      vFwupdTxtStr(ptr(x_Txt), " got="); vFwupdTxtDec(ptr(x_Txt), ulFwupdCoreGotBytes());
      vFwupdTxtStr(ptr(x_Txt), " len="); vFwupdTxtDec(ptr(x_Txt), ulFwupdCoreLen());
      vFwupdTxtStr(ptr(x_Txt), " miss="); vFwupdTxtDec(ptr(x_Txt), (ul_Chunks >= ul_Got) ? (ul_Chunks - ul_Got) : 0UL);
    } else { ; }
  }
  if (pc_why not_eq ptrNULL) { vFwupdTxtStr(ptr(x_Txt), " why="); vFwupdTxtStr(ptr(x_Txt), pc_why); } else { ; }
  if (x_Txt.eOverflow eq_eq E_BOOL_TRUE) { xStat.ulTrunc++; return; } else { ; }
  eStatusDue = E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

static void prvvStatusDone(uint32_t ul_result) {
  (void)ul_result;
  if (eRebootQueued eq_eq E_BOOL_TRUE) { vFwupdCoreRebootSent(); } else { ; }
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * req: p=2 id=<eszkozazonosito> md5=<cel> chunk=<n> from=<index> miss=<bitterkep>
 * Az ablak az elso hianyzo darabnal kezdodik, legfeljebb fwupdWIN_BYTES * 8
 * darab. Hamis, ha nincs hianyzo darab.
 *----------------------------------------------------------------------------*/
static E_BOOL_T prveBuildReq(void) {
  fwupd_txt_t x_Txt;
  uint32_t ul_N;
  uint32_t ul_From;
  uint32_t ul_Count;
  uint32_t ul_Idx;
  uint32_t ul_B;
  uint8_t uc_Miss;

  ul_N = ulFwupdCoreChunkCount();
  for (ul_From = 0UL; ul_From < ul_N; ul_From++) {
    if (eFwupdCoreHave(ul_From) not_eq E_BOOL_TRUE) { break; } else { ; }
  }
  if (ul_From >= ul_N) { return E_BOOL_FALSE; } else { ; }
  ul_Count = ul_N - ul_From;
  if (ul_Count > (fwupdWIN_BYTES * 8UL)) { ul_Count = fwupdWIN_BYTES * 8UL; } else { ; }
  ulWinFrom = ul_From;
  ulWinEnd = ul_From + ul_Count;
  vFwupdTxtInit(ptr(x_Txt), caReq, (uint32_t)(sizeof caReq));
  vFwupdTxtStr(ptr(x_Txt), "p=" fwupdPROTO " id=");
  vFwupdTxtStr(ptr(x_Txt), fwupdDEVICE_ID());
  vFwupdTxtStr(ptr(x_Txt), " md5=");
  vFwupdTxtHex(ptr(x_Txt), pucFwupdCoreTargetId(), 16UL);
  vFwupdTxtStr(ptr(x_Txt), " chunk="); vFwupdTxtDec(ptr(x_Txt), ulFwupdCoreChunk());
  vFwupdTxtStr(ptr(x_Txt), " from="); vFwupdTxtDec(ptr(x_Txt), ul_From);
  vFwupdTxtStr(ptr(x_Txt), " miss=");
  for (ul_Idx = ul_From; ul_Idx < ulWinEnd; ul_Idx += 8UL) {
    uc_Miss = 0U;
    for (ul_B = 0UL; ul_B < 8UL; ul_B++) {
      if (((ul_Idx + ul_B) < ulWinEnd) and (eFwupdCoreHave(ul_Idx + ul_B) not_eq E_BOOL_TRUE)) { uc_Miss or_eq (uint8_t)(1U << ul_B); } else { ; }
    }
    vFwupdTxtHex(ptr(x_Txt), ptr(uc_Miss), 1UL);
  }
  /* csonka kerest nem kuldunk (a szerver rossz ablakot kapna) */
  if (x_Txt.eOverflow eq_eq E_BOOL_TRUE) { xStat.ulTrunc++; return E_BOOL_FALSE; } else { ; }
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

/* Igaz, ha az aktualis ablak minden darabja megvan. */
static E_BOOL_T prveWindowDone(void) {
  uint32_t ul_Idx;

  for (ul_Idx = ulWinFrom; ul_Idx < ulWinEnd; ul_Idx++) {
    if (eFwupdCoreHave(ul_Idx) not_eq E_BOOL_TRUE) { return E_BOOL_FALSE; } else { ; }
  }
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

/* A status topic: fw/<tipus>/<eszkozazonosito>/status, minden kuldes elott,
 * mert az eszkozazonosito futas kozben derulhet ki. Hamis, ha nem fer el. */
static E_BOOL_T prveBuildStatusTopic(void) {
  fwupd_txt_t x_Txt;

  vFwupdTxtInit(ptr(x_Txt), caTopicStatus, (uint32_t)(sizeof caTopicStatus));
  vFwupdTxtStr(ptr(x_Txt), "fw/" fwupdTYPE "/"); vFwupdTxtStr(ptr(x_Txt), fwupdDEVICE_ID()); vFwupdTxtStr(ptr(x_Txt), "/status");
  if (x_Txt.eOverflow eq_eq E_BOOL_TRUE) { xStat.ulTrunc++; return E_BOOL_FALSE; } else { ; }
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

static void prvvSend(void) {
  if (eFwupdMqttPortIsConnected() not_eq E_BOOL_TRUE) { return; } else { ; }
  if (prveIdsOk() not_eq E_BOOL_TRUE) { return; } else { ; }
  /* indulas utan egyszer st=run */
  if ((eRunSent not_eq E_BOOL_TRUE) and (eStatusDue not_eq E_BOOL_TRUE) and (eFwupdCoreState() eq_eq E_FWUPD_ST_IDLE)) { prvvStatus("run", (const char *)ptrNULL); } else { ; }
  if (eStatusDue eq_eq E_BOOL_TRUE) {
    if (prveBuildStatusTopic() not_eq E_BOOL_TRUE) { eStatusDue = E_BOOL_FALSE; return; } else { ; }
    if (eFwupdMqttPortPublish(caTopicStatus, (const uint8_t *)caStatus, ulFwupdStrLen(caStatus), 0U, E_BOOL_FALSE, prvvStatusDone) eq_eq E_BOOL_TRUE) {
      eStatusDue = E_BOOL_FALSE;
      if (eFwupdCoreState() eq_eq E_FWUPD_ST_REBOOT) { eRebootQueued = E_BOOL_TRUE; } else { ; }
    } else { ; }
  }
  else if ((eReqDue eq_eq E_BOOL_TRUE) and (eDlRunning eq_eq E_BOOL_TRUE)) {
    if (prveBuildReq() not_eq E_BOOL_TRUE) { eReqDue = E_BOOL_FALSE; return; } else { ; }
    if (eFwupdMqttPortPublish(caTopicReq, (const uint8_t *)caReq, ulFwupdStrLen(caReq), 1U, E_BOOL_FALSE, (fwupd_mqtt_pub_done_t)ptrNULL) eq_eq E_BOOL_TRUE) {
      eReqDue = E_BOOL_FALSE;
      ulLastReqOrProg = ulFwupdPortMs();
      xStat.ulReqs++;
    } else { ; }
  } else { ; }
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * info: p=2 v=<verzio> md5=<32 hexa> len=<n> chunk=<n> [sig=<128 hexa>]
 *----------------------------------------------------------------------------*/
static E_BOOL_T prveParseInfo(fwupd_offer_t *px_offer) {
  fwupd_rd_t x_Rd;
  const char *pc_V;
  uint32_t ul_L;
  uint32_t ul_I;

  vFwupdRdInit(ptr(x_Rd), caInfo, ulInfoLen);
  if ((eFwupdRdField(ptr(x_Rd), "p", ptr(pc_V), ptr(ul_L)) not_eq E_BOOL_TRUE)
      or (ul_L not_eq 1UL) or (pc_V[0] not_eq fwupdPROTO[0])) { return E_BOOL_FALSE; } else { ; }
  if ((eFwupdRdField(ptr(x_Rd), "v", ptr(pc_V), ptr(ul_L)) not_eq E_BOOL_TRUE)
      or (ul_L >= (uint32_t)(sizeof px_offer->caVer))) { return E_BOOL_FALSE; } else { ; }
  for (ul_I = 0UL; ul_I < ul_L; ul_I++) { px_offer->caVer[ul_I] = pc_V[ul_I]; }
  for (; ul_I < (uint32_t)(sizeof px_offer->caVer); ul_I++) { px_offer->caVer[ul_I] = (char)CHAR_CODE_NULL; }
  if ((eFwupdRdField(ptr(x_Rd), "md5", ptr(pc_V), ptr(ul_L)) not_eq E_BOOL_TRUE)
      or (eFwupdParseHex(pc_V, ul_L, px_offer->ucaId, 16UL) not_eq E_BOOL_TRUE)) { return E_BOOL_FALSE; } else { ; }
  if ((eFwupdRdField(ptr(x_Rd), "len", ptr(pc_V), ptr(ul_L)) not_eq E_BOOL_TRUE)
      or (eFwupdParseDec(pc_V, ul_L, ptr(px_offer->ulLen)) not_eq E_BOOL_TRUE)) { return E_BOOL_FALSE; } else { ; }
  if ((eFwupdRdField(ptr(x_Rd), "chunk", ptr(pc_V), ptr(ul_L)) not_eq E_BOOL_TRUE)
      or (eFwupdParseDec(pc_V, ul_L, ptr(px_offer->ulChunk)) not_eq E_BOOL_TRUE)) { return E_BOOL_FALSE; } else { ; }
  px_offer->eHasSig = E_BOOL_FALSE;
  if (eFwupdRdField(ptr(x_Rd), "sig", ptr(pc_V), ptr(ul_L)) eq_eq E_BOOL_TRUE) {
    if (eFwupdParseHex(pc_V, ul_L, px_offer->ucaSig, 64UL) not_eq E_BOOL_TRUE) { return E_BOOL_FALSE; } else { ; }
    px_offer->eHasSig = E_BOOL_TRUE;
  } else {
    for (ul_I = 0UL; ul_I < 64UL; ul_I++) { px_offer->ucaSig[ul_I] = 0U; }
  }
  return eFwupdRdAtEnd(ptr(x_Rd));
}
/*----------------------------------------------------------------------------*/

static void prvvOnInfoTask(void) {
  fwupd_offer_t x_Offer;

  eInfoNew = E_BOOL_FALSE;
  if (prveParseInfo(ptr(x_Offer)) not_eq E_BOOL_TRUE) { xStat.ulInfoErr++; return; } else { ; }
  switch (eFwupdCoreOffer(ptr(x_Offer))) {
    case E_FWUPD_OFFER_OWN:
      if ((eFwupdCoreState() eq_eq E_FWUPD_ST_IDLE) and (prvulSince(ulRunSentAt) >= fwupdT_RUNSTAT_MS)) { prvvStatus("run", (const char *)ptrNULL); } else { ; }
      break;
    case E_FWUPD_OFFER_START:
      prvvStatus("erase", (const char *)ptrNULL);
      break;
    case E_FWUPD_OFFER_BAD_LEN:
      prvvStatus("bad", "len");
      break;
    case E_FWUPD_OFFER_BAD_CHUNK:
      prvvStatus("bad", "chunk");
      break;
    case E_FWUPD_OFFER_BAD_SIG:
      prvvStatus("bad", "sig");
      break;
    default:
      /* IGNORE, SAME, RESUME: a RESUME-ot a feliratkozas kezeli */
      break;
  }
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Visszahivasok (az MQTT-kliens feladatabol)
 *----------------------------------------------------------------------------*/
static void prvvOnInfo(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len) {
  uint32_t ul_I;

  (void)pc_topic;
  xStat.ulInfos++;
  if (ul_len > fwupdINFO_MAX) { xStat.ulInfoErr++; return; } else { ; }
  for (ul_I = 0UL; ul_I < ul_len; ul_I++) { caInfo[ul_I] = (char)puc_data[ul_I]; }
  caInfo[ul_len] = (char)CHAR_CODE_NULL;
  ulInfoLen = ul_len;
  eInfoNew = E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

/* data: p=2 img=<8 hexa> i=<index> crc=<8 hexa> d=<Base64>. A darab itt
 * dekodolodik a mag pufferebe; a beirast a mag lepese vegzi. */
static void prvvOnData(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len) {
  fwupd_rd_t x_Rd;
  const char *pc_V;
  uint32_t ul_L;
  uint8_t uca_Img[4];
  uint8_t uca_Crc[4];
  uint8_t uca_Hdr[22];
  uint32_t ul_Idx;
  uint32_t ul_Expect;
  uint32_t ul_DLen;
  uint32_t ul_Crc;
  uint8_t *puc_Buf;
  const char *pc_D;
  uint32_t ul_DTxt;
  const uint8_t *puc_Tgt;

  (void)pc_topic;
  if (eFwupdCoreState() not_eq E_FWUPD_ST_DL) { return; } else { ; }
  xStat.ulRx++;
  vFwupdRdInit(ptr(x_Rd), (const char *)puc_data, ul_len);
  if ((eFwupdRdField(ptr(x_Rd), "p", ptr(pc_V), ptr(ul_L)) not_eq E_BOOL_TRUE) or (ul_L not_eq 1UL) or (pc_V[0] not_eq fwupdPROTO[0])
      or (eFwupdRdField(ptr(x_Rd), "img", ptr(pc_V), ptr(ul_L)) not_eq E_BOOL_TRUE) or (eFwupdParseHex(pc_V, ul_L, uca_Img, 4UL) not_eq E_BOOL_TRUE)
      or (eFwupdRdField(ptr(x_Rd), "i", ptr(pc_V), ptr(ul_L)) not_eq E_BOOL_TRUE) or (eFwupdParseDec(pc_V, ul_L, ptr(ul_Idx)) not_eq E_BOOL_TRUE)
      or (eFwupdRdField(ptr(x_Rd), "crc", ptr(pc_V), ptr(ul_L)) not_eq E_BOOL_TRUE) or (eFwupdParseHex(pc_V, ul_L, uca_Crc, 4UL) not_eq E_BOOL_TRUE)
      or (eFwupdRdField(ptr(x_Rd), "d", ptr(pc_D), ptr(ul_DTxt)) not_eq E_BOOL_TRUE) or (eFwupdRdAtEnd(ptr(x_Rd)) not_eq E_BOOL_TRUE)) {
    xStat.ulFmtErr++;
    return;
  } else { ; }
  puc_Tgt = pucFwupdCoreTargetId();
  if (eFwupdBytesEq(uca_Img, puc_Tgt, 4UL) not_eq E_BOOL_TRUE) { xStat.ulOther++; return; } else { ; }
  ul_Expect = ulFwupdCoreChunkLen(ul_Idx);
  if (ul_Expect eq_eq 0UL) { xStat.ulFmtErr++; return; } else { ; }
  /* mar megvan: a dekodolas felesleges (a mag szamolja) */
  if (eFwupdCoreHave(ul_Idx) eq_eq E_BOOL_TRUE) { (void)eFwupdCoreChunkPut(ul_Idx, ul_Expect); return; } else { ; }
  puc_Buf = pucFwupdCoreChunkBuf();
  if (puc_Buf eq_eq ptrNULL) { return; } else { ; }  /* foglalt: a kovetkezo req ujrakeri */
  if ((eFwupdBase64Decode(pc_D, ul_DTxt, puc_Buf, fwupdCHUNK_MAX, ptr(ul_DLen)) not_eq E_BOOL_TRUE)
      or (ul_DLen not_eq ul_Expect)) { xStat.ulFmtErr++; return; } else { ; }
  /* CRC-32/MPEG-2: a teljes MD5, az offset (LE 4), a hossz (LE 2), majd az adat */
  vFwupdBytesCopy(uca_Hdr, puc_Tgt, 16UL);
  prvvPutLe(ptr(uca_Hdr[16]), ul_Idx * ulFwupdCoreChunk(), 4UL);
  prvvPutLe(ptr(uca_Hdr[20]), ul_DLen, 2UL);
  ul_Crc = ulFwupdCrc32(fwupdCRC_INIT, uca_Hdr, 22UL);
  ul_Crc = ulFwupdCrc32(ul_Crc, puc_Buf, ul_DLen);
  if (ul_Crc not_eq (((uint32_t)uca_Crc[0] << 24) bitor ((uint32_t)uca_Crc[1] << 16) bitor ((uint32_t)uca_Crc[2] << 8) bitor (uint32_t)uca_Crc[3])) {
    xStat.ulCrcErr++;
    return;
  } else { ; }
  (void)eFwupdCoreChunkPut(ul_Idx, ul_DLen);
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * A feladat
 *----------------------------------------------------------------------------*/
static void prvvStopDl(void) {
  if (eDataSubAdded eq_eq E_BOOL_TRUE) { vFwupdMqttPortUnsubscribe(ptr(xSubData)); } else { ; }
  eDataSubAdded = E_BOOL_FALSE;
  eDlRunning = E_BOOL_FALSE;
  eReqDue = E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

void vFwupdTransportTask(void) {
  E_FWUPD_EV_T e_Ev;

  /* elobb a mag lepese: az indulas (INIT) utan mar elbiralhato a bejelentes */
  e_Ev = eFwupdCoreStep();
  switch (e_Ev) {
    case E_FWUPD_EV_PROGRESS:
      ulLastProgress = ulFwupdPortMs();
      ulLastReqOrProg = ulLastProgress;
      if (prveWindowDone() eq_eq E_BOOL_TRUE) { eReqDue = E_BOOL_TRUE; } else { ; }
      break;
    case E_FWUPD_EV_VERIFY:
      prvvStopDl();
      prvvStatus("verify", (const char *)ptrNULL);
      break;
    case E_FWUPD_EV_BAD_MD5:
      prvvStatus("bad", "md5");
      break;
    case E_FWUPD_EV_BAD_SIG:
      prvvStatus("bad", "sig");
      break;
    case E_FWUPD_EV_REBOOT:
      eRebootQueued = E_BOOL_FALSE;
      prvvStatus("reboot", (const char *)ptrNULL);
      break;
    default:
      /* NONE, DL, ABORT: a feliratkozast lent kezeljuk */
      break;
  }

  if (eInfoNew eq_eq E_BOOL_TRUE) { prvvOnInfoTask(); } else { ; }

  /* A data-feliratkozas a mag allapotat koveti: letoltes kozben kell, kulonben nem. */
  if (eFwupdCoreState() eq_eq E_FWUPD_ST_DL) {
    if (eDataSubAdded not_eq E_BOOL_TRUE) {
      if (eFwupdMqttPortIsConnected() eq_eq E_BOOL_TRUE) {
        vFwupdMqttPortSubscribe(ptr(xSubData));
        eDataSubAdded = E_BOOL_TRUE;
        eDlRunning = E_BOOL_FALSE;
        ulSubTime = ulFwupdPortMs();
      } else { ; }
    }
    else if (eDlRunning not_eq E_BOOL_TRUE) {
      if (eFwupdMqttPortIsSubscribed(ptr(xSubData)) eq_eq E_BOOL_TRUE) {
        eDlRunning = E_BOOL_TRUE;
        ulLastProgress = ulFwupdPortMs();
        ulLastReqOrProg = ulLastProgress;
        ulLastDlStat = ulLastProgress;
        eReqDue = E_BOOL_TRUE;
        prvvStatus("dl", (const char *)ptrNULL);
      }
      else if (prvulSince(ulSubTime) >= fwupdT_SUBWAIT_MS) { vFwupdCoreAbort("sub"); prvvStopDl(); }
      else { ; }
    }
    else {
      if (prvulSince(ulLastProgress) >= fwupdT_NOPROGRESS_MS) { vFwupdCoreAbort("noprog"); prvvStopDl(); }
      else {
        if (prvulSince(ulLastReqOrProg) >= fwupdT_REQ_MS) { eReqDue = E_BOOL_TRUE; } else { ; }
        if (prvulSince(ulLastDlStat) >= fwupdT_DLSTAT_MS) { ulLastDlStat = ulFwupdPortMs(); prvvStatus("dl", (const char *)ptrNULL); } else { ; }
      }
    }
  }
  else if ((eDataSubAdded eq_eq E_BOOL_TRUE) or (eDlRunning eq_eq E_BOOL_TRUE)) { prvvStopDl(); }
  else { ; }

  prvvSend();
}
/*----------------------------------------------------------------------------*/

void vFwupdTransportAbort(void) {
  vFwupdCoreAbort("cmd");
}
/*----------------------------------------------------------------------------*/

const fwupd_mqtt_stat_t *pxFwupdMqttStat(void) {
  return ptr(xStat);
}
/*----------------------------------------------------------------------------*/

void vFwupdTransportStatusText(fwupd_txt_t *px_txt) {
  const fwupd_core_stat_t *px_C;
  uint8_t uca_Own[16];
  uint32_t ul_N;
  uint32_t ul_G;

  px_C = pxFwupdCoreStat();
  ul_N = ulFwupdCoreChunkCount();
  ul_G = ulFwupdCoreGotChunks();
  vFwupdTxtStr(px_txt, "state="); vFwupdTxtStr(px_txt, pcFwupdCoreStateName());
  vFwupdTxtStr(px_txt, (eDlRunning eq_eq E_BOOL_TRUE) ? "/run" : ((eDataSubAdded eq_eq E_BOOL_TRUE) ? "/sub" : ""));
  vFwupdTxtStr(px_txt, " type=" fwupdTYPE " p=" fwupdPROTO);
  vFwupdTxtStr(px_txt, " own=");
  if (eFwupdCoreOwnId(uca_Own) eq_eq E_BOOL_TRUE) { vFwupdTxtHex(px_txt, uca_Own, 16UL); } else { vFwupdTxtStr(px_txt, "unknown"); }
  /* az azonositok: amig nem ervenyesek, sem status, sem req nem megy ki */
  vFwupdTxtStr(px_txt, "\r\ndev=");
  if (prveIdOk(fwupdDEVICE_ID(), fwupdDEVICE_ID_MAX) eq_eq E_BOOL_TRUE) { vFwupdTxtStr(px_txt, fwupdDEVICE_ID()); } else { vFwupdTxtStr(px_txt, "(none)"); }
  vFwupdTxtStr(px_txt, " hw=");
  if (prveIdOk(fwupdHW_ID(), fwupdHW_ID_MAX) eq_eq E_BOOL_TRUE) { vFwupdTxtStr(px_txt, fwupdHW_ID()); } else { vFwupdTxtStr(px_txt, "(none)"); }
  vFwupdTxtStr(px_txt, "\r\ntarget="); vFwupdTxtHex(px_txt, pucFwupdCoreTargetId(), 16UL);
  vFwupdTxtStr(px_txt, " v="); vFwupdTxtStr(px_txt, pcFwupdCoreTargetVer());
  vFwupdTxtStr(px_txt, " valid="); vFwupdTxtDec(px_txt, (eFwupdCoreTargetValid() eq_eq E_BOOL_TRUE) ? 1UL : 0UL);
  vFwupdTxtStr(px_txt, " got="); vFwupdTxtDec(px_txt, ulFwupdCoreGotBytes());
  vFwupdTxtChar(px_txt, '/'); vFwupdTxtDec(px_txt, ulFwupdCoreLen());
  vFwupdTxtStr(px_txt, " chunks="); vFwupdTxtDec(px_txt, ul_G);
  vFwupdTxtChar(px_txt, '/'); vFwupdTxtDec(px_txt, ul_N);
  vFwupdTxtStr(px_txt, " chunk="); vFwupdTxtDec(px_txt, ulFwupdCoreChunk());
  vFwupdTxtStr(px_txt, " win="); vFwupdTxtDec(px_txt, ulWinFrom);
  vFwupdTxtChar(px_txt, '-'); vFwupdTxtDec(px_txt, ulWinEnd);
  vFwupdTxtStr(px_txt, "\r\ninfos="); vFwupdTxtDec(px_txt, xStat.ulInfos);
  vFwupdTxtStr(px_txt, " infoerr="); vFwupdTxtDec(px_txt, xStat.ulInfoErr);
  vFwupdTxtStr(px_txt, " rx="); vFwupdTxtDec(px_txt, xStat.ulRx);
  vFwupdTxtStr(px_txt, " ok="); vFwupdTxtDec(px_txt, px_C->ulChunks);
  vFwupdTxtStr(px_txt, " fmterr="); vFwupdTxtDec(px_txt, xStat.ulFmtErr);
  vFwupdTxtStr(px_txt, " crcerr="); vFwupdTxtDec(px_txt, xStat.ulCrcErr);
  vFwupdTxtStr(px_txt, " other="); vFwupdTxtDec(px_txt, xStat.ulOther);
  vFwupdTxtStr(px_txt, " dup="); vFwupdTxtDec(px_txt, px_C->ulDup);
  vFwupdTxtStr(px_txt, " busy="); vFwupdTxtDec(px_txt, px_C->ulBusy);
  vFwupdTxtStr(px_txt, "\r\nreqs="); vFwupdTxtDec(px_txt, xStat.ulReqs);
  vFwupdTxtStr(px_txt, " wrerr="); vFwupdTxtDec(px_txt, px_C->ulWriteErr);
  vFwupdTxtStr(px_txt, " aborts="); vFwupdTxtDec(px_txt, px_C->ulAborts);
  vFwupdTxtStr(px_txt, " bad="); vFwupdTxtDec(px_txt, px_C->ulBadImages);
  vFwupdTxtStr(px_txt, " why="); vFwupdTxtStr(px_txt, pcFwupdCoreWhy());
  vFwupdTxtStr(px_txt, " trunc="); vFwupdTxtDec(px_txt, xStat.ulTrunc);
}
/*----------------------------------------------------------------------------*/

/* Egyszer, indulaskor; az MQTT-kapcsolatnak meg nem kell elnek lennie. */
E_BOOL_T eFwupdTransportInit(void) {
  fwupd_txt_t x_Txt;

  vFwupdCoreInit();
  vFwupdCoreSetQuietFn(eFwupdMqttPortIsIdle);
  eInfoNew = E_BOOL_FALSE;
  eDataSubAdded = E_BOOL_FALSE;
  eDlRunning = E_BOOL_FALSE;
  eStatusDue = E_BOOL_FALSE;
  eReqDue = E_BOOL_FALSE;
  eRunSent = E_BOOL_FALSE;
  eRebootQueued = E_BOOL_FALSE;
  ulWinFrom = 0UL;
  ulWinEnd = 0UL;
  /* topicok */
  vFwupdTxtInit(ptr(x_Txt), caTopicInfo, (uint32_t)(sizeof caTopicInfo)); vFwupdTxtStr(ptr(x_Txt), "fw/" fwupdTYPE "/info");
  vFwupdTxtInit(ptr(x_Txt), caTopicReq, (uint32_t)(sizeof caTopicReq)); vFwupdTxtStr(ptr(x_Txt), "fw/" fwupdTYPE "/req");
  vFwupdTxtInit(ptr(x_Txt), caTopicData, (uint32_t)(sizeof caTopicData)); vFwupdTxtStr(ptr(x_Txt), "fw/" fwupdTYPE "/data");
  caTopicStatus[0] = (char)CHAR_CODE_NULL;
  /* az info-ra mindig, a data-ra csak letoltes kozben */
  xSubInfo.pcFilter = caTopicInfo;
  xSubInfo.ucQos = 0U;
  xSubInfo.vReceive = prvvOnInfo;
  vFwupdMqttPortSubscribe(ptr(xSubInfo));
  xSubData.pcFilter = caTopicData;
  xSubData.ucQos = 0U;
  xSubData.vReceive = prvvOnData;
  /* hamis: az MQTT-kliens nem fogad akkora uzenetet, amekkora darabot
   * elfogadnank */
  return ((fwupdCHUNK_MAX * 4UL / 3UL) + 80UL <= ulFwupdMqttPortRxMax()) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/
