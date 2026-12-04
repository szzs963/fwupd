#include "fwupd_relay.h"
#include "fwupd_port.h"
#include "fwupd_mqtt_port.h"
#include "fwupd_relay_port.h"

/*------------------------------------------------------------------------------
 * Meretek
 *----------------------------------------------------------------------------*/
/* egy data tartalma: a Base64 es a mezok */
#define fwupdrelayDATA_MAX    ((((fwupdRELAY_CHUNK_MAX + 2UL) / 3UL) * 4UL) + 64UL)
/* a leghosszabb sor: "FWU data " + data, vagy "FWU info " + info, + "*" + 8 + CR LF */
#define fwupdrelayLINE_MAX    (((fwupdrelayDATA_MAX > fwupdINFO_MAX) ? fwupdrelayDATA_MAX : fwupdINFO_MAX) + 24UL)
/* a kartya leghosszabb valasza (status vagy req) */
#define fwupdrelayMSG_MAX     (240UL + fwupdHW_ID_MAX + fwupdDEVICE_ID_MAX + (2UL * fwupdWIN_BYTES))
#define fwupdrelayREAD_STEP   (64UL)

/* a kint levo kerdes fajtaja */
typedef enum {
  E_RELAY_Q_POLL = 0,
  E_RELAY_Q_ID,
  E_RELAY_Q_INFO,
  E_RELAY_Q_DATA
} E_RELAY_Q_T;

/*------------------------------------------------------------------------------
 * Allapot
 *----------------------------------------------------------------------------*/
/* MQTT */
static char caTopicInfo[16UL + (sizeof fwupdRELAY_TYPE)];
static char caTopicReq[16UL + (sizeof fwupdRELAY_TYPE)];
static char caTopicData[16UL + (sizeof fwupdRELAY_TYPE)];
static char caTopicStatus[16UL + (sizeof fwupdRELAY_TYPE) + fwupdDEVICE_ID_MAX];
static fwupd_mqtt_sub_t xSubInfo;
static fwupd_mqtt_sub_t xSubData;
static E_BOOL_T eDataSub;        /* a data-feliratkozas kerve */
static E_BOOL_T eWantData;       /* az eszkoz letolt: data kell */

/* a legutobbi info (minden ujat tovabbitunk, az id utan a taroltat) */
static char caInfo[fwupdINFO_MAX + 1UL];
static uint32_t ulInfoLen;
static E_BOOL_T eInfoValid;
static uint32_t ulInfoAt;        /* a tarolt info erkezese */
static E_BOOL_T eInfoDue;
static uint32_t ulInfoWaitFrom;  /* az info elott csendre varunk (az eszkoz torolhet) */
static E_BOOL_T eInfoWait;

/* a tovabbitasra varo data */
static char caaData[fwupdRELAY_DATA_SLOTS][fwupdrelayDATA_MAX + 1UL];
static uint32_t ulaDataLen[fwupdRELAY_DATA_SLOTS];
static uint32_t ulDataHead;
static uint32_t ulDataN;
static uint8_t ucaImg[4];        /* az eszkoz celkepe (az md5 elso 4 bajtja) */
static E_BOOL_T eImgValid;

/* az MQTT-re varo uzenetek (az eszkoztol) */
static char caStatus[fwupdrelayMSG_MAX];
static E_BOOL_T eStatusDue;
static char caReq[fwupdrelayMSG_MAX];
static E_BOOL_T eReqDue;
static char caLastSt[12];        /* az eszkoz utolso st= erteke (konzol) */

/* a soros vonal */
static uint8_t ucaRx[fwupdrelayMSG_MAX + 32UL];
static uint32_t ulRxLen;
static E_BOOL_T eRxOverflow;
static char caTx[fwupdrelayLINE_MAX];
static uint32_t ulTxLen;
static E_BOOL_T eAwait;          /* kint van egy kerdes */
static E_RELAY_Q_T eQ;
static uint32_t ulSentAt;
static uint32_t ulRetries;
static E_BOOL_T eBusyWait;
static uint32_t ulBusyAt;
static E_BOOL_T ePatience;       /* st=erase, st=verify, busy vagy st=reboot utan (turelmi szabaly) */
static E_BOOL_T eNoLimit;        /* st=reboot utan: a turelem felso korlatja T_REBOOT_MAX, nem T_BUSY_MAX */
static uint32_t ulPatienceFrom;
static uint32_t ulLastPoll;
static E_BOOL_T eNeedId;
static E_BOOL_T eLost;
static E_BOOL_T eHold;

static fwupd_relay_stat_t xStat;

/*------------------------------------------------------------------------------
 * Segedek
 *----------------------------------------------------------------------------*/
static uint32_t prvulSince(uint32_t ul_t) {
  return ulFwupdPortMs() - ul_t;
}
/*----------------------------------------------------------------------------*/

static E_BOOL_T prveStartsWith(const uint8_t *puc_s, uint32_t ul_len, const char *pc_p) {
  uint32_t ul_I;

  for (ul_I = 0UL; pc_p[ul_I] not_eq (char)CHAR_CODE_NULL; ul_I++) {
    if ((ul_I >= ul_len) or ((char)puc_s[ul_I] not_eq pc_p[ul_I])) { return E_BOOL_FALSE; } else { ; }
  }
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

/* Az uzenetben a "<kulcs>=" utani ertek kezdete (ptrNULL, ha nincs). */
static const char *prvpcField(const char *pc_msg, const char *pc_key) {
  uint32_t ul_I;
  uint32_t ul_K;

  for (ul_I = 0UL; pc_msg[ul_I] not_eq (char)CHAR_CODE_NULL; ul_I++) {
    if ((ul_I eq_eq 0UL) or (pc_msg[ul_I - 1UL] eq_eq ' ')) {
      for (ul_K = 0UL; (pc_key[ul_K] not_eq (char)CHAR_CODE_NULL) and (pc_msg[ul_I + ul_K] eq_eq pc_key[ul_K]); ul_K++) { ; }
      if ((pc_key[ul_K] eq_eq (char)CHAR_CODE_NULL) and (pc_msg[ul_I + ul_K] eq_eq '=')) { return ptr(pc_msg[ul_I + ul_K + 1UL]); } else { ; }
    } else { ; }
  }
  return (const char *)ptrNULL;
}
/*----------------------------------------------------------------------------*/

/* A soron vegig: rajta van-e a "pc_v" ertek (a kovetkezo szokozig). */
static E_BOOL_T prveValIs(const char *pc_val, const char *pc_v) {
  uint32_t ul_I;

  if (pc_val eq_eq ptrNULL) { return E_BOOL_FALSE; } else { ; }
  for (ul_I = 0UL; pc_v[ul_I] not_eq (char)CHAR_CODE_NULL; ul_I++) {
    if (pc_val[ul_I] not_eq pc_v[ul_I]) { return E_BOOL_FALSE; } else { ; }
  }
  return ((pc_val[ul_I] eq_eq ' ') or (pc_val[ul_I] eq_eq (char)CHAR_CODE_NULL)) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

static void prvvCopy(char *pc_dst, uint32_t ul_size, const uint8_t *puc_src, uint32_t ul_len) {
  uint32_t ul_I;

  if (ul_len >= ul_size) { ul_len = ul_size - 1UL; } else { ; }
  for (ul_I = 0UL; ul_I < ul_len; ul_I++) { pc_dst[ul_I] = (char)puc_src[ul_I]; }
  pc_dst[ul_len] = (char)CHAR_CODE_NULL;
}
/*----------------------------------------------------------------------------*/

/* A tarolt info meg tovabbadhato: a szerver 60 s-onkent, retain nelkul
 * jelent be, tehat egy MQTT-s eszkoz sem kap ennel regebbit; a lejart infot
 * eldobjuk (pl. a szerver leallt). */
static E_BOOL_T prveInfoFresh(void) {
  if ((eInfoValid eq_eq E_BOOL_TRUE) and (prvulSince(ulInfoAt) > fwupdRELAY_T_INFO_MAX_MS)) { eInfoValid = E_BOOL_FALSE; } else { ; }
  return eInfoValid;
}
/*----------------------------------------------------------------------------*/

static void prvvDataClear(void) {
  ulDataHead = 0UL;
  ulDataN = 0UL;
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * MQTT-visszahivasok (az MQTT-kliens feladatabol)
 *----------------------------------------------------------------------------*/
static void prvvOnInfo(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len) {
  (void)pc_topic;
  xStat.ulInfos++;
  if (ul_len > fwupdINFO_MAX) { return; } else { ; }
  prvvCopy(caInfo, (uint32_t)(sizeof caInfo), puc_data, ul_len);
  ulInfoLen = ul_len;
  ulInfoAt = ulFwupdPortMs();
  eInfoValid = E_BOOL_TRUE;
  eInfoDue = E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

/* Csak az eszkoz celkepenek darabja, amig letolt; tele sornal eldobjuk (az
 * eszkoz a kovetkezo req-ben ujrakeri). */
static void prvvOnData(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len) {
  uint8_t uca_Img[4];
  uint32_t ul_Slot;
  char ca_Hex[9];

  (void)pc_topic;
  if ((eWantData not_eq E_BOOL_TRUE) or (eImgValid not_eq E_BOOL_TRUE)) { return; } else { ; }
  xStat.ulDataRx++;
  /* "p=2 img=<8 hexa> ..." */
  if ((ul_len > fwupdrelayDATA_MAX) or (ul_len < 16UL) or (prveStartsWith(puc_data, ul_len, "p=" fwupdPROTO " img=") not_eq E_BOOL_TRUE)) { xStat.ulDataDrop++; return; } else { ; }
  prvvCopy(ca_Hex, (uint32_t)(sizeof ca_Hex), ptr(puc_data[8]), 8UL);
  if ((eFwupdParseHex(ca_Hex, 8UL, uca_Img, 4UL) not_eq E_BOOL_TRUE) or (eFwupdBytesEq(uca_Img, ucaImg, 4UL) not_eq E_BOOL_TRUE)) { xStat.ulDataDrop++; return; } else { ; }
  if (ulDataN >= fwupdRELAY_DATA_SLOTS) { xStat.ulDataDrop++; return; } else { ; }
  ul_Slot = (ulDataHead + ulDataN) % fwupdRELAY_DATA_SLOTS;
  prvvCopy(caaData[ul_Slot], fwupdrelayDATA_MAX + 1UL, puc_data, ul_len);
  ulaDataLen[ul_Slot] = ul_len;
  ulDataN++;
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Soros vonal: kerdes
 *----------------------------------------------------------------------------*/
/* FWU <fajta>[ <tartalom>]*<crc>\r\n a caTx-be, es elkuldi. */
static E_BOOL_T prveAsk(E_RELAY_Q_T e_q, const char *pc_kind, const char *pc_content, uint32_t ul_contentLen) {
  fwupd_txt_t x_Txt;
  uint8_t uca_Crc[4];
  uint32_t ul_Crc;
  uint32_t ul_I;

  vFwupdTxtInit(ptr(x_Txt), caTx, (uint32_t)(sizeof caTx));
  vFwupdTxtStr(ptr(x_Txt), "FWU ");
  vFwupdTxtStr(ptr(x_Txt), pc_kind);
  if (pc_content not_eq ptrNULL) {
    vFwupdTxtChar(ptr(x_Txt), ' ');
    for (ul_I = 0UL; ul_I < ul_contentLen; ul_I++) { vFwupdTxtChar(ptr(x_Txt), pc_content[ul_I]); }
  } else { ; }
  if (x_Txt.eOverflow eq_eq E_BOOL_TRUE) { xStat.ulTrunc++; return E_BOOL_FALSE; } else { ; }
  ul_Crc = ulFwupdCrc32(fwupdCRC_INIT, (const uint8_t *)caTx, ulFwupdStrLen(caTx));
  uca_Crc[0] = (uint8_t)((ul_Crc >> 24) bitand 0xffUL);
  uca_Crc[1] = (uint8_t)((ul_Crc >> 16) bitand 0xffUL);
  uca_Crc[2] = (uint8_t)((ul_Crc >> 8) bitand 0xffUL);
  uca_Crc[3] = (uint8_t)(ul_Crc bitand 0xffUL);
  vFwupdTxtChar(ptr(x_Txt), '*');
  vFwupdTxtHex(ptr(x_Txt), uca_Crc, 4UL);
  vFwupdTxtStr(ptr(x_Txt), "\r\n");
  if (x_Txt.eOverflow eq_eq E_BOOL_TRUE) { xStat.ulTrunc++; return E_BOOL_FALSE; } else { ; }
  ulTxLen = ulFwupdStrLen(caTx);
  if (eFwupdRelayPortSend((const uint8_t *)caTx, ulTxLen) not_eq E_BOOL_TRUE) { return E_BOOL_FALSE; } else { ; }
  eQ = e_q;
  eAwait = E_BOOL_TRUE;
  eBusyWait = E_BOOL_FALSE;
  ulSentAt = ulFwupdPortMs();
  ulRetries = 0UL;
  xStat.ulLines++;
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

static void prvvResend(void) {
  if (eFwupdRelayPortSend((const uint8_t *)caTx, ulTxLen) eq_eq E_BOOL_TRUE) { ulSentAt = ulFwupdPortMs(); } else { ; }
}
/*----------------------------------------------------------------------------*/

static void prvvPatience(E_BOOL_T e_noLimit) {
  if (ePatience not_eq E_BOOL_TRUE) { ulPatienceFrom = ulFwupdPortMs(); } else { ; }
  ePatience = E_BOOL_TRUE;
  if (e_noLimit eq_eq E_BOOL_TRUE) { eNoLimit = E_BOOL_TRUE; } else { ; }
}
/*----------------------------------------------------------------------------*/

/* A kerdes lezarult (valasz jott, vagy feladtuk). */
static void prvvDone(void) {
  eAwait = E_BOOL_FALSE;
  eBusyWait = E_BOOL_FALSE;
  ulRetries = 0UL;
}
/*----------------------------------------------------------------------------*/

/* A data kiment: a sorbol kivesszuk. */
static void prvvDataPop(void) {
  if (ulDataN not_eq 0UL) {
    ulDataHead = (ulDataHead + 1UL) % fwupdRELAY_DATA_SLOTS;
    ulDataN--;
  } else { ; }
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Soros vonal: valasz
 *----------------------------------------------------------------------------*/
/* Az eszkoz status-a: tovabbitjuk, es az allapota szerint kezeljuk a
 * data-t es a turelmet. */
static void prvvOnStatus(const char *pc_msg) {
  const char *pc_St;
  const char *pc_Md5;
  char ca_Hex[9];
  uint32_t ul_I;

  pc_St = prvpcField(pc_msg, "st");
  if (pc_St not_eq ptrNULL) {
    for (ul_I = 0UL; (ul_I < ((uint32_t)(sizeof caLastSt) - 1UL)) and (pc_St[ul_I] not_eq ' ') and (pc_St[ul_I] not_eq (char)CHAR_CODE_NULL); ul_I++) { caLastSt[ul_I] = pc_St[ul_I]; }
    caLastSt[ul_I] = (char)CHAR_CODE_NULL;
  } else { ; }
  if ((prveValIs(pc_St, "erase") eq_eq E_BOOL_TRUE) or (prveValIs(pc_St, "dl") eq_eq E_BOOL_TRUE)) {
    pc_Md5 = prvpcField(pc_msg, "md5");
    if (pc_Md5 not_eq ptrNULL) {
      for (ul_I = 0UL; (ul_I < 8UL) and (pc_Md5[ul_I] not_eq (char)CHAR_CODE_NULL); ul_I++) { ca_Hex[ul_I] = pc_Md5[ul_I]; }
      ca_Hex[ul_I] = (char)CHAR_CODE_NULL;
      if (eFwupdParseHex(ca_Hex, ul_I, ucaImg, 4UL) eq_eq E_BOOL_TRUE) {
        if (eImgValid not_eq E_BOOL_TRUE) { prvvDataClear(); } else { ; }
        eImgValid = E_BOOL_TRUE;
      } else { ; }
    } else { ; }
    eWantData = E_BOOL_TRUE;
    if (prveValIs(pc_St, "erase") eq_eq E_BOOL_TRUE) { prvvPatience(E_BOOL_FALSE); } else { ; }
  } else {
    /* run, verify, bad, reboot: nincs tobb darab */
    eWantData = E_BOOL_FALSE;
    eImgValid = E_BOOL_FALSE;
    prvvDataClear();
    if (prveValIs(pc_St, "verify") eq_eq E_BOOL_TRUE) { prvvPatience(E_BOOL_FALSE); }
    else if (prveValIs(pc_St, "reboot") eq_eq E_BOOL_TRUE) { prvvPatience(E_BOOL_TRUE); }
    else { ; }
  }
}
/*----------------------------------------------------------------------------*/

/* Egy beerkezett sor (CR LF nelkul) */
static void prvvHandleLine(const uint8_t *puc_l, uint32_t ul_len) {
  uint8_t uca_Crc[4];
  uint32_t ul_Star;
  uint32_t ul_Crc;
  char ca_Hex[9];

  if ((ul_len < 13UL) or (prveStartsWith(puc_l, ul_len, "FWU ") not_eq E_BOOL_TRUE) or (puc_l[ul_len - 9UL] not_eq (uint8_t)'*')) { xStat.ulBadLine++; return; } else { ; }
  ul_Star = ul_len - 9UL;
  prvvCopy(ca_Hex, (uint32_t)(sizeof ca_Hex), ptr(puc_l[ul_Star + 1UL]), 8UL);
  if (eFwupdParseHex(ca_Hex, 8UL, uca_Crc, 4UL) not_eq E_BOOL_TRUE) { xStat.ulBadLine++; return; } else { ; }
  ul_Crc = ulFwupdCrc32(fwupdCRC_INIT, puc_l, ul_Star);
  if (ul_Crc not_eq (((uint32_t)uca_Crc[0] << 24) bitor ((uint32_t)uca_Crc[1] << 16) bitor ((uint32_t)uca_Crc[2] << 8) bitor (uint32_t)uca_Crc[3])) { xStat.ulBadLine++; return; } else { ; }
  if (eAwait not_eq E_BOOL_TRUE) { xStat.ulBadLine++; return; } else { ; }  /* keretlen valasz */
  xStat.ulReplies++;
  eLost = E_BOOL_FALSE;

  if ((ul_Star eq_eq 8UL) and (prveStartsWith(puc_l, ul_Star, "FWU busy") eq_eq E_BOOL_TRUE)) {
    xStat.ulBusy++;
    eBusyWait = E_BOOL_TRUE;
    ulBusyAt = ulFwupdPortMs();
    prvvPatience(E_BOOL_FALSE);
    return;  /* a kerdes kint marad: T_BUSY utan ismetles */
  } else { ; }
  /* minden mas valasz lezarja a kerdest es a turelmet */
  if (eQ eq_eq E_RELAY_Q_DATA) { prvvDataPop(); } else { ; }
  prvvDone();
  ePatience = E_BOOL_FALSE;
  eNoLimit = E_BOOL_FALSE;

  if ((ul_Star eq_eq 8UL) and (prveStartsWith(puc_l, ul_Star, "FWU noid") eq_eq E_BOOL_TRUE)) {
    xStat.ulNoId++;
    eNeedId = E_BOOL_TRUE;
    caLastSt[0] = (char)CHAR_CODE_NULL;  /* ujraindult: az allapotat az id utan mondja */
  }
  else if ((ul_Star eq_eq 6UL) and (prveStartsWith(puc_l, ul_Star, "FWU ok") eq_eq E_BOOL_TRUE)) {
    if (eQ eq_eq E_RELAY_Q_ID) { eInfoDue = prveInfoFresh(); } else { ; }  /* az id utan a tarolt info */
  }
  else if (prveStartsWith(puc_l, ul_Star, "FWU status ") eq_eq E_BOOL_TRUE) {
    prvvCopy(caStatus, (uint32_t)(sizeof caStatus), ptr(puc_l[11]), ul_Star - 11UL);
    eStatusDue = E_BOOL_TRUE;
    prvvOnStatus(caStatus);
    if (eQ eq_eq E_RELAY_Q_ID) { eInfoDue = prveInfoFresh(); } else { ; }
  }
  else if (prveStartsWith(puc_l, ul_Star, "FWU req ") eq_eq E_BOOL_TRUE) {
    prvvCopy(caReq, (uint32_t)(sizeof caReq), ptr(puc_l[8]), ul_Star - 8UL);
    eReqDue = E_BOOL_TRUE;
    eWantData = E_BOOL_TRUE;
  }
  else { xStat.ulBadLine++; }
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * A feladat
 *----------------------------------------------------------------------------*/
static void prvvSerial(void) {
  uint8_t uca_Buf[fwupdrelayREAD_STEP];
  uint32_t ul_N;
  uint32_t ul_I;
  uint32_t ul_L;
  const char *pc_Id;

  /* bejovo bajtok */
  ul_N = ulFwupdRelayPortRead(uca_Buf, fwupdrelayREAD_STEP);
  for (ul_I = 0UL; ul_I < ul_N; ul_I++) {
    if (uca_Buf[ul_I] eq_eq (uint8_t)'\n') {
      if (eRxOverflow not_eq E_BOOL_TRUE) {
        ul_L = ulRxLen;
        if ((ul_L > 0UL) and (ucaRx[ul_L - 1UL] eq_eq (uint8_t)'\r')) { ul_L--; } else { ; }
        prvvHandleLine(ucaRx, ul_L);
      } else { xStat.ulBadLine++; }
      ulRxLen = 0UL;
      eRxOverflow = E_BOOL_FALSE;
    }
    else if (ulRxLen < (uint32_t)(sizeof ucaRx)) { ucaRx[ulRxLen] = uca_Buf[ul_I]; ulRxLen++; }
    else { eRxOverflow = E_BOOL_TRUE; }
  }

  /* kint levo kerdes: busy utan ismetles, idotullepes */
  if (eAwait eq_eq E_BOOL_TRUE) {
    if (eFwupdRelayPortTxDone() not_eq E_BOOL_TRUE) { return; } else { ; }
    if (eBusyWait eq_eq E_BOOL_TRUE) {
      if (prvulSince(ulBusyAt) >= fwupdRELAY_T_BUSY_MS) { eBusyWait = E_BOOL_FALSE; prvvResend(); } else { ; }
      return;
    } else { ; }
    if (prvulSince(ulSentAt) < fwupdRELAY_T_RESP_MS) { return; } else { ; }
    xStat.ulTimeouts++;
    if (ePatience eq_eq E_BOOL_TRUE) {
      if (prvulSince(ulPatienceFrom) > ((eNoLimit eq_eq E_BOOL_TRUE) ? fwupdRELAY_T_REBOOT_MAX_MS : fwupdRELAY_T_BUSY_MAX_MS)) {
        /* T_BUSY_MAX (T_REBOOT_MAX): az eszkoz elveszett */
        xStat.ulLost++;
        eLost = E_BOOL_TRUE;
        ePatience = E_BOOL_FALSE;
        if (eQ eq_eq E_RELAY_Q_DATA) { prvvDataPop(); } else { ; }
        prvvDone();
      } else { prvvResend(); }
      return;
    } else { ; }
    ulRetries++;
    if (ulRetries > fwupdRELAY_N_RETRY) {
      if (eLost not_eq E_BOOL_TRUE) { xStat.ulLost++; } else { ; }
      eLost = E_BOOL_TRUE;
      if (eQ eq_eq E_RELAY_Q_DATA) { prvvDataPop(); } else { ; }
      prvvDone();
    } else { prvvResend(); }
    return;
  } else { ; }

  /* uj kerdes: id, info, data, poll */
  if (eNeedId eq_eq E_BOOL_TRUE) {
    pc_Id = fwupdRELAY_DEVICE_ID();
    if (eFwupdV2IdValid(pc_Id, fwupdDEVICE_ID_MAX) eq_eq E_BOOL_TRUE) {
      if (prveAsk(E_RELAY_Q_ID, "id", pc_Id, ulFwupdStrLen(pc_Id)) eq_eq E_BOOL_TRUE) { eNeedId = E_BOOL_FALSE; } else { ; }
      return;
    } else { ; }
  } else { ; }
  if ((eInfoDue eq_eq E_BOOL_TRUE) and (eNeedId not_eq E_BOOL_TRUE) and (eLost not_eq E_BOOL_TRUE)) {
    /* az info utan az eszkoz torolhet: elotte a gazda mas forgalma alljon le,
     * es varjuk meg a csendet (legfeljebb fwupdT_IDLEWAIT_MS) */
    /* elobb menjen ki az eszkoz varakozo status-a es req-je (a tartas alatt
     * nem kuldunk) */
    if ((eInfoWait not_eq E_BOOL_TRUE) and ((eStatusDue eq_eq E_BOOL_TRUE) or (eReqDue eq_eq E_BOOL_TRUE)) and (eFwupdMqttPortIsConnected() eq_eq E_BOOL_TRUE)) { return; } else { ; }
    if (eInfoWait not_eq E_BOOL_TRUE) { eInfoWait = E_BOOL_TRUE; ulInfoWaitFrom = ulFwupdPortMs(); } else { ; }
    if ((eFwupdMqttPortIsIdle() not_eq E_BOOL_TRUE) and (prvulSince(ulInfoWaitFrom) < fwupdT_IDLEWAIT_MS)) { return; } else { ; }
    if (prveAsk(E_RELAY_Q_INFO, "info", caInfo, ulInfoLen) eq_eq E_BOOL_TRUE) { eInfoDue = E_BOOL_FALSE; eInfoWait = E_BOOL_FALSE; } else { ; }
    return;
  } else { ; }
  if ((ulDataN not_eq 0UL) and (eNeedId not_eq E_BOOL_TRUE)) {
    (void)prveAsk(E_RELAY_Q_DATA, "data", caaData[ulDataHead], ulaDataLen[ulDataHead]);
    return;
  } else { ; }
  if (prvulSince(ulLastPoll) >= fwupdRELAY_T_POLL_MS) {
    ulLastPoll = ulFwupdPortMs();
    (void)prveAsk(E_RELAY_Q_POLL, "poll", (const char *)ptrNULL, 0UL);
  } else { ; }
}
/*----------------------------------------------------------------------------*/

/* A status topic: fw/<tipus>/<eszkozazonosito>/status. Hamis, ha nem fer el. */
static E_BOOL_T prveBuildStatusTopic(void) {
  fwupd_txt_t x_Txt;

  vFwupdTxtInit(ptr(x_Txt), caTopicStatus, (uint32_t)(sizeof caTopicStatus));
  vFwupdTxtStr(ptr(x_Txt), "fw/" fwupdRELAY_TYPE "/"); vFwupdTxtStr(ptr(x_Txt), fwupdRELAY_DEVICE_ID()); vFwupdTxtStr(ptr(x_Txt), "/status");
  if (x_Txt.eOverflow eq_eq E_BOOL_TRUE) { xStat.ulTrunc++; return E_BOOL_FALSE; } else { ; }
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

static void prvvMqtt(void) {
  /* tartas alatt (az eszkoz torolhet) a gazda nem forgalmaz a kartya fele:
   * se feliratkozas, se kuldes */
  if (eHold eq_eq E_BOOL_TRUE) { return; } else { ; }
  /* a data-feliratkozas az eszkoz allapotat koveti */
  if ((eWantData eq_eq E_BOOL_TRUE) and (eDataSub not_eq E_BOOL_TRUE) and (eFwupdMqttPortIsConnected() eq_eq E_BOOL_TRUE)) {
    vFwupdMqttPortSubscribe(ptr(xSubData));
    eDataSub = E_BOOL_TRUE;
  }
  else if ((eWantData not_eq E_BOOL_TRUE) and (eDataSub eq_eq E_BOOL_TRUE)) {
    vFwupdMqttPortUnsubscribe(ptr(xSubData));
    eDataSub = E_BOOL_FALSE;
  } else { ; }

  if (eFwupdMqttPortIsConnected() not_eq E_BOOL_TRUE) { return; } else { ; }
  if (eFwupdV2IdValid(fwupdRELAY_DEVICE_ID(), fwupdDEVICE_ID_MAX) not_eq E_BOOL_TRUE) { return; } else { ; }
  if (eStatusDue eq_eq E_BOOL_TRUE) {
    if (prveBuildStatusTopic() not_eq E_BOOL_TRUE) { eStatusDue = E_BOOL_FALSE; return; } else { ; }
    if (eFwupdMqttPortPublish(caTopicStatus, (const uint8_t *)caStatus, ulFwupdStrLen(caStatus), 0U, E_BOOL_FALSE, (fwupd_mqtt_pub_done_t)ptrNULL) eq_eq E_BOOL_TRUE) {
      eStatusDue = E_BOOL_FALSE;
      xStat.ulPubs++;
    } else { ; }
  }
  else if (eReqDue eq_eq E_BOOL_TRUE) {
    if (eFwupdMqttPortPublish(caTopicReq, (const uint8_t *)caReq, ulFwupdStrLen(caReq), 1U, E_BOOL_FALSE, (fwupd_mqtt_pub_done_t)ptrNULL) eq_eq E_BOOL_TRUE) {
      eReqDue = E_BOOL_FALSE;
      xStat.ulPubs++;
    } else { ; }
  } else { ; }
}
/*----------------------------------------------------------------------------*/

void vFwupdRelayTask(void) {
  E_BOOL_T e_Hold;

  prvvSerial();
  /* tartas, amig az eszkoz torolhet vagy ujraindul: az info kuldese elott es
   * alatt, amig az utolso allapota st=erase, es st=reboot utan a noid-ig (a
   * gazda ne inditsa ujra a kartyat a bootloader-masolas kozben). A WAN-kartyanal a gazda MQTT-je is rajta
   * megy at, ezert ilyenkor az MQTT-re sem kuldunk (a status a legutobbi
   * marad, a kozbulso st=erase kimaradhat). Elveszett eszkoznel nincs
   * tartas: a gazda ne alljon le miatta. */
  e_Hold = ((eInfoWait eq_eq E_BOOL_TRUE) or ((eAwait eq_eq E_BOOL_TRUE) and (eQ eq_eq E_RELAY_Q_INFO)) or (((prveValIs(caLastSt, "erase") eq_eq E_BOOL_TRUE) or (prveValIs(caLastSt, "reboot") eq_eq E_BOOL_TRUE)) and (eLost not_eq E_BOOL_TRUE))) ? E_BOOL_TRUE : E_BOOL_FALSE;
  if (e_Hold not_eq eHold) { eHold = e_Hold; vFwupdRelayPortHold(eHold); } else { ; }
  prvvMqtt();
}
/*----------------------------------------------------------------------------*/

const fwupd_relay_stat_t *pxFwupdRelayStat(void) {
  return ptr(xStat);
}
/*----------------------------------------------------------------------------*/

void vFwupdRelayStatusText(fwupd_txt_t *px_txt) {
  vFwupdTxtStr(px_txt, "relay type=" fwupdRELAY_TYPE " dev=");
  if (eFwupdV2IdValid(fwupdRELAY_DEVICE_ID(), fwupdDEVICE_ID_MAX) eq_eq E_BOOL_TRUE) { vFwupdTxtStr(px_txt, fwupdRELAY_DEVICE_ID()); } else { vFwupdTxtStr(px_txt, "(none)"); }
  vFwupdTxtStr(px_txt, " card=");
  if (eLost eq_eq E_BOOL_TRUE) { vFwupdTxtStr(px_txt, "lost"); }
  else if (eNeedId eq_eq E_BOOL_TRUE) { vFwupdTxtStr(px_txt, "noid"); }
  else { vFwupdTxtStr(px_txt, "ok"); }
  vFwupdTxtStr(px_txt, " st="); vFwupdTxtStr(px_txt, (caLastSt[0] not_eq (char)CHAR_CODE_NULL) ? caLastSt : "-");
  vFwupdTxtStr(px_txt, (eHold eq_eq E_BOOL_TRUE) ? " hold" : "");
  vFwupdTxtStr(px_txt, (eDataSub eq_eq E_BOOL_TRUE) ? " sub" : "");
  vFwupdTxtStr(px_txt, "\r\ninfos="); vFwupdTxtDec(px_txt, xStat.ulInfos);
  vFwupdTxtStr(px_txt, " datarx="); vFwupdTxtDec(px_txt, xStat.ulDataRx);
  vFwupdTxtStr(px_txt, " datadrop="); vFwupdTxtDec(px_txt, xStat.ulDataDrop);
  vFwupdTxtStr(px_txt, " lines="); vFwupdTxtDec(px_txt, xStat.ulLines);
  vFwupdTxtStr(px_txt, " replies="); vFwupdTxtDec(px_txt, xStat.ulReplies);
  vFwupdTxtStr(px_txt, " timeouts="); vFwupdTxtDec(px_txt, xStat.ulTimeouts);
  vFwupdTxtStr(px_txt, " busy="); vFwupdTxtDec(px_txt, xStat.ulBusy);
  vFwupdTxtStr(px_txt, " noid="); vFwupdTxtDec(px_txt, xStat.ulNoId);
  vFwupdTxtStr(px_txt, " badline="); vFwupdTxtDec(px_txt, xStat.ulBadLine);
  vFwupdTxtStr(px_txt, " lost="); vFwupdTxtDec(px_txt, xStat.ulLost);
  vFwupdTxtStr(px_txt, " pubs="); vFwupdTxtDec(px_txt, xStat.ulPubs);
  vFwupdTxtStr(px_txt, " trunc="); vFwupdTxtDec(px_txt, xStat.ulTrunc);
}
/*----------------------------------------------------------------------------*/

E_BOOL_T eFwupdRelayInit(void) {
  fwupd_txt_t x_Txt;

  eDataSub = E_BOOL_FALSE;
  eWantData = E_BOOL_FALSE;
  eInfoValid = E_BOOL_FALSE;
  eInfoDue = E_BOOL_FALSE;
  eInfoWait = E_BOOL_FALSE;
  eImgValid = E_BOOL_FALSE;
  prvvDataClear();
  eStatusDue = E_BOOL_FALSE;
  eReqDue = E_BOOL_FALSE;
  caLastSt[0] = (char)CHAR_CODE_NULL;
  ulRxLen = 0UL;
  eRxOverflow = E_BOOL_FALSE;
  eAwait = E_BOOL_FALSE;
  eBusyWait = E_BOOL_FALSE;
  ePatience = E_BOOL_FALSE;
  eNoLimit = E_BOOL_FALSE;
  eNeedId = E_BOOL_FALSE;
  eLost = E_BOOL_FALSE;
  eHold = E_BOOL_FALSE;
  ulLastPoll = ulFwupdPortMs() - fwupdRELAY_T_POLL_MS;
  vFwupdTxtInit(ptr(x_Txt), caTopicInfo, (uint32_t)(sizeof caTopicInfo)); vFwupdTxtStr(ptr(x_Txt), "fw/" fwupdRELAY_TYPE "/info");
  vFwupdTxtInit(ptr(x_Txt), caTopicReq, (uint32_t)(sizeof caTopicReq)); vFwupdTxtStr(ptr(x_Txt), "fw/" fwupdRELAY_TYPE "/req");
  vFwupdTxtInit(ptr(x_Txt), caTopicData, (uint32_t)(sizeof caTopicData)); vFwupdTxtStr(ptr(x_Txt), "fw/" fwupdRELAY_TYPE "/data");
  xSubInfo.pcFilter = caTopicInfo;
  xSubInfo.ucQos = 0U;
  xSubInfo.vReceive = prvvOnInfo;
  vFwupdMqttPortSubscribe(ptr(xSubInfo));
  xSubData.pcFilter = caTopicData;
  xSubData.ucQos = 0U;
  xSubData.vReceive = prvvOnData;
  return (fwupdrelayDATA_MAX <= ulFwupdMqttPortRxMax()) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/
