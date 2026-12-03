#define THIS_IS_WANMQTT
#include "common_headers.h"
#include "wanmqtt.h"

#if defined(MQTT_SECRET_FILE)
#include MQTT_SECRET_FILE   /* cmake -DMQTT_SECRET_FILE=... (CMakeLists.txt) */
#elif defined(__has_include)
#if __has_include("mqtt_secret.h")
#include "mqtt_secret.h"
#endif
#endif

/*------------------------------------------------------------------------------
 * MQTT a WAN-kartyan at -- lasd a wanmqtt.h fejlecet es a docs/mqtt.md-t.
 *
 * Egy idoben egy parancs van uton (kezikonyv 4.); az OK csak azt jelenti, hogy
 * a kartya atvette, az eredmeny kulon ertesiteskent (URC) jon. Az ertesitesek
 * barmikor johetnek, parancs kozben is.
 *----------------------------------------------------------------------------*/

/* Szoveg-osszerako: a puffer vegen tul nem ir, mindig lezar. */
typedef struct {
  char *pcBuf;
  uint32_t ulSize;
  uint32_t ulLen;
} wanmqtt_txt_t;

static void prvvTxtInit(wanmqtt_txt_t *px_txt, char *pc_buf, uint32_t ul_size) {
  px_txt->pcBuf = pc_buf;
  px_txt->ulSize = ul_size;
  px_txt->ulLen = 0UL;
  pc_buf[0] = CHAR_CODE_NULL;
}
/*------------------------------------*/
static void prvvTxtChar(wanmqtt_txt_t *px_txt, char c_char) {
  if ((px_txt->ulLen + 1UL) < px_txt->ulSize) {
    px_txt->pcBuf[px_txt->ulLen] = c_char;
    px_txt->ulLen++;
    px_txt->pcBuf[px_txt->ulLen] = CHAR_CODE_NULL;
  } else { ; }
}
/*------------------------------------*/
static void prvvTxtStr(wanmqtt_txt_t *px_txt, const char *pc_str) {
  while (*pc_str not_eq CHAR_CODE_NULL) { prvvTxtChar(px_txt, *pc_str); pc_str++; }
}
/*------------------------------------*/
static void prvvTxtDec(wanmqtt_txt_t *px_txt, uint32_t ul_value) {
  char ca_Digits[10];
  UBaseType_t uy_n;

  uy_n = 0U;
  do {
    ca_Digits[uy_n] = (char)('0' + (char)(ul_value % 10UL));
    ul_value /= 10UL;
    uy_n++;
  } while ((ul_value not_eq 0UL) and (uy_n < (sizeof ca_Digits)));
  while (uy_n > 0U) { uy_n--; prvvTxtChar(px_txt, ca_Digits[uy_n]); }
}
/*------------------------------------*/
/* AT-parameter: "..." -- a kartya a \ utani karaktert szo szerint veszi
 * (kezikonyv 4.), ezert a " es a \ ele \ kerul. */
static void prvvTxtQuoted(wanmqtt_txt_t *px_txt, const char *pc_str) {
  prvvTxtChar(px_txt, '"');
  while (*pc_str not_eq CHAR_CODE_NULL) {
    if ((*pc_str eq_eq '"') or (*pc_str eq_eq '\\')) { prvvTxtChar(px_txt, '\\'); } else { ; }
    prvvTxtChar(px_txt, *pc_str);
    pc_str++;
  }
  prvvTxtChar(px_txt, '"');
}
/*----------------------------------------------------------------------------*/

static uint32_t prvulStrLen(const char *pc_str) {
  uint32_t ul_Len;

  ul_Len = 0UL;
  while (pc_str[ul_Len] not_eq CHAR_CODE_NULL) { ul_Len++; }
  return ul_Len;
}
/*----------------------------------------------------------------------------*/

/* Decimalis szam a *ppc_str-tol; a mutato a szam utan all. */
static uint32_t prvulParseUint(const char **ppc_str, E_BOOL_T *pe_ok) {
  const char *pc_S;
  uint32_t ul_Value;
  E_BOOL_T e_Digit;

  pc_S = *ppc_str;
  while (*pc_S eq_eq ' ') { pc_S++; }
  ul_Value = 0UL;
  e_Digit = E_BOOL_FALSE;
  while ((*pc_S >= '0') and (*pc_S <= '9')) {
    ul_Value = (10UL * ul_Value) + (uint32_t)(*pc_S - '0');
    e_Digit = E_BOOL_TRUE;
    pc_S++;
  }
  if (e_Digit not_eq E_BOOL_TRUE) { *pe_ok = E_BOOL_FALSE; } else { ; }
  *ppc_str = pc_S;
  return ul_Value;
}
/*------------------------------------*/
/* Vesszo atlepese; ha nincs, hiba. */
static void prvvParseComma(const char **ppc_str, E_BOOL_T *pe_ok) {
  if (**ppc_str eq_eq ',') { (*ppc_str)++; } else { *pe_ok = E_BOOL_FALSE; }
}
/*------------------------------------*/
/* Ha a sor pc_prefix-szel kezdodik, a mutato a prefix utani reszre; kulonben NULL. */
static const char *prvpcAfter(const char *pc_line, const char *pc_prefix) {
  while (*pc_prefix not_eq CHAR_CODE_NULL) {
    if (*pc_line not_eq *pc_prefix) { return (const char *)ptrNULL; } else { ; }
    pc_line++; pc_prefix++;
  }
  return pc_line;
}
/*----------------------------------------------------------------------------*/

/* MQTT-szuro illesztese (a + egy szintet, a # a maradekot fedi; a "a/#" az
 * "a"-ra is illik). A szurot a kartya mar ellenorizte. */
static E_BOOL_T prveTopicMatch(const char *pc_filter, const char *pc_topic) {
  for ( ; ; ) {
    if (*pc_filter eq_eq '#') { return E_BOOL_TRUE; } else { ; }
    if (*pc_filter eq_eq '+') {
      while ((*pc_topic not_eq CHAR_CODE_NULL) and (*pc_topic not_eq '/')) { pc_topic++; }
      pc_filter++;
      continue;
    } else { ; }
    if ((*pc_filter eq_eq CHAR_CODE_NULL) and (*pc_topic eq_eq CHAR_CODE_NULL)) { return E_BOOL_TRUE; } else { ; }
    if ((*pc_topic eq_eq CHAR_CODE_NULL) and (pc_filter[0] eq_eq '/') and (pc_filter[1] eq_eq '#')) { return E_BOOL_TRUE; } else { ; }
    if (*pc_filter not_eq *pc_topic) { return E_BOOL_FALSE; } else { ; }
    pc_filter++; pc_topic++;
  }
}
/*----------------------------------------------------------------------------*/

static uint16_t prvusNextMsgId(void) {
  usMsgId++;
  if (usMsgId eq_eq 0U) { usMsgId = 1U; } else { ; }
  return usMsgId;
}
/*----------------------------------------------------------------------------*/

/* Van-e kapcsolat a brokerrel (ezekben az allapotokban el a kartyan a kapcsolat). */
static E_BOOL_T prveOnline(E_WANMQTT_STATE_T e_state) {
  return ((e_state eq_eq E_WANMQTT_SUB) or (e_state eq_eq E_WANMQTT_UNS) or (e_state eq_eq E_WANMQTT_RUN)) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

static E_BOOL_T prveStrEq(const char *pc_a, const char *pc_b) {
  while ((*pc_a not_eq CHAR_CODE_NULL) and (*pc_a eq_eq *pc_b)) { pc_a++; pc_b++; }
  return (*pc_a eq_eq *pc_b) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

static E_BOOL_T prveInList(const wanmqtt_sub_t *px_sub) {
  const wanmqtt_sub_t *px_Sub;

  for (px_Sub = pxSubList; px_Sub not_eq (wanmqtt_sub_t *)ptrNULL; px_Sub = px_Sub->pxNext) {
    if (px_Sub eq_eq px_sub) { return E_BOOL_TRUE; } else { ; }
  }
  return E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

/* Var-e leiratkozasra ez a szuro? Amig igen, ra nem iratkozunk fel ujra: a
 * kartya a leiratkozas eredmenyeig a szurot foglaltnak tekinti (133). */
static E_BOOL_T prveUnsQueued(const char *pc_filter) {
  UBaseType_t uy_i;

  for (uy_i = 0U; uy_i < uyUnsCount; uy_i++) {
    if (prveStrEq(caaUnsFilter[uy_i], pc_filter) eq_eq E_BOOL_TRUE) { return E_BOOL_TRUE; } else { ; }
  }
  return E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

static void prvvUnsPop(void) {
  UBaseType_t uy_i;
  uint32_t ul_j;

  for (uy_i = 1U; uy_i < uyUnsCount; uy_i++) {
    for (ul_j = 0UL; ul_j <= wanmqttTOPIC_MAX; ul_j++) { caaUnsFilter[uy_i - 1U][ul_j] = caaUnsFilter[uy_i][ul_j]; }
  }
  if (uyUnsCount > 0U) { uyUnsCount--; } else { ; }
  uyUnsTries = 0U;
}
/*----------------------------------------------------------------------------*/

static void prvvRxReset(void) {
  uint8_t uc_Byte;

  while (eFifoIsEmpty(wanmqttRX_FIFO) not_eq E_BOOL_TRUE) { vFifoPop(wanmqttRX_FIFO, ptr(uc_Byte)); }
  uyLineLen = 0U;
  eLineEndCr = E_BOOL_FALSE;
  eSkipLf = E_BOOL_FALSE;
  ulBinRemain = 0UL;
  eBinActive = E_BOOL_FALSE;
  uyBinTrail = 0U;
}
/*----------------------------------------------------------------------------*/

/* A kuldes lezarasa: a visszahivas egyszer, az eredmennyel. */
static void prvvPubFinish(uint32_t ul_result) {
  wanmqtt_pub_done_t v_Done;

  if (ePub not_eq E_WANMQTT_PUB_IDLE) {
    if (ul_result eq_eq wanmqttRES_OK) { ulPubOk++; } else { ulPubFail++; }
    if (ul_result eq_eq (wanmqttRES_CME_BASE + wanmqttCME_NOCONN)) { eNoConnSeen = E_BOOL_TRUE; } else { ; }
    ulLastPubRes = ul_result;
    v_Done = vPubDone;
    ePub = E_WANMQTT_PUB_IDLE;
    vPubDone = (wanmqtt_pub_done_t)ptrNULL;
    if (v_Done not_eq (wanmqtt_pub_done_t)ptrNULL) { v_Done(ul_result); } else { ; }
  } else { ; }
}
/*----------------------------------------------------------------------------*/

/* A kapcsolat megszunt (vagy ujrakezdjuk): a feliratkozasok es a fuggo kuldes
 * elvesznek (kezikonyv 8., "Ha a kapcsolat megszakad"). */
static void prvvConnectionLost(void) {
  wanmqtt_sub_t *px_Sub;

  for (px_Sub = pxSubList; px_Sub not_eq (wanmqtt_sub_t *)ptrNULL; px_Sub = px_Sub->pxNext) {
    px_Sub->eConfirmed = E_BOOL_FALSE;
    px_Sub->ulResult = wanmqttRES_NONE;
  }
  uyUnsCount = 0U; /* a kartya a kapcsolattal a teljes feliratkozasi tablat torli */
  uyUnsTries = 0U;
  prvvPubFinish(wanmqttRES_LOST);
}
/*----------------------------------------------------------------------------*/

static void prvvSetState(E_WANMQTT_STATE_T e_state) {
  if ((prveOnline(eState) eq_eq E_BOOL_TRUE) and (prveOnline(e_state) not_eq E_BOOL_TRUE)) {
    prvvConnectionLost();
    ulNoConnSince = ulGetTickInMs();
  } else { ; }
  eState = e_state;
  ulStateTime = ulGetTickInMs();
  uyStep = 0U;
  eCmdPending = E_BOOL_FALSE;
  eResp = E_WANMQTT_RESP_NONE;
  if (e_state eq_eq E_WANMQTT_START) { prvvRxReset(); lNet = -1L; } else { ; }
}
/*----------------------------------------------------------------------------*/

/* Hiba a menetben: ujraprobalkozas visszalepessel (2 s-tol duplazva 60 s-ig). */
static void prvvFail(uint32_t ul_res) {
  eFailedIn = eState;
  ulFails++;
  ulLastRes = ul_res;
  prvvSetState(E_WANMQTT_BACKOFF);
}
/*----------------------------------------------------------------------------*/

static void prvvSendBytes(const uint8_t *puc_data, uint32_t ul_len) {
  uint32_t ul_i;

  for (ul_i = 0UL; ul_i < ul_len; ul_i++) {
    if (eFifoIsFull(wanmqttTX_FIFO) not_eq E_BOOL_TRUE) { vFifoPush(wanmqttTX_FIFO, ptr(puc_data[ul_i])); }
    else { ; } /* a FIFO 512 bajtos, egy parancssor legfeljebb 254 (kezikonyv 15.) */
  }
}
/*----------------------------------------------------------------------------*/

/* A parancsot <CR><LF> zarja: igy a '>' utan kuldott adat elso 0x0A bajtja sem
 * veszhet el (kezikonyv 4.). */
static void prvvSendCmd(const char *pc_cmd) {
  static const uint8_t ucas_CrLf[2] = { 0x0dU, 0x0aU };

  prvvSendBytes((const uint8_t *)pc_cmd, prvulStrLen(pc_cmd));
  prvvSendBytes(ucas_CrLf, 2UL);
  eCmdPending = E_BOOL_TRUE;
  eResp = E_WANMQTT_RESP_NONE;
  ulRespErrCode = 0UL;
  ulCmdTime = ulGetTickInMs();
}
/*----------------------------------------------------------------------------*/

static void prvvOnBinaryDone(void) {
  wanmqtt_sub_t *px_Sub;

  ulRxCount++;
  for (px_Sub = pxSubList; px_Sub not_eq (wanmqtt_sub_t *)ptrNULL; px_Sub = px_Sub->pxNext) {
    if ((px_Sub->vReceive not_eq ptrNULL) and (prveTopicMatch(px_Sub->pcFilter, caRxTopic) eq_eq E_BOOL_TRUE)) {
      px_Sub->vReceive(caRxTopic, ucaRxData, ulBinLen);
    } else { ; }
  }
}
/*----------------------------------------------------------------------------*/

/* +SXMQRECV: 0,"<topic>",<hossz> -- a topicban nincs " es \ (kezikonyv 9.). */
static void prvvOnRecvHeader(const char *pc_p) {
  E_BOOL_T e_Ok;
  uint32_t ul_i;
  uint32_t ul_Len;

  e_Ok = E_BOOL_TRUE;
  (void)prvulParseUint(ptr(pc_p), ptr(e_Ok));
  prvvParseComma(ptr(pc_p), ptr(e_Ok));
  if (*pc_p eq_eq '"') { pc_p++; } else { e_Ok = E_BOOL_FALSE; }
  ul_i = 0UL;
  while ((e_Ok eq_eq E_BOOL_TRUE) and (*pc_p not_eq '"') and (*pc_p not_eq CHAR_CODE_NULL)) {
    if (ul_i < wanmqttTOPIC_MAX) { caRxTopic[ul_i] = *pc_p; ul_i++; } else { ; }
    pc_p++;
  }
  caRxTopic[ul_i] = CHAR_CODE_NULL;
  if (*pc_p eq_eq '"') { pc_p++; } else { e_Ok = E_BOOL_FALSE; }
  prvvParseComma(ptr(pc_p), ptr(e_Ok));
  ul_Len = prvulParseUint(ptr(pc_p), ptr(e_Ok));
  if (e_Ok eq_eq E_BOOL_TRUE) {
    /* A hosszt akkor is ki kell olvasni, ha nagyobb a tarnal (a kartya nem
     * kuld 2048-nal tobbet); a tulnyulo resz elvesz. */
    ulBinLen = (ul_Len < wanmqttPAYLOAD_MAX) ? ul_Len : wanmqttPAYLOAD_MAX;
    ulBinIdx = 0UL;
    ulBinRemain = ul_Len;
    /* A fejlecet <CR><LF> zarja; a sort mar a <CR> lezarta, a <LF> nem adat.
     * Az adat utan <CR><LF> jon: csak akkor adjuk at, ha az is megjott, igy
     * a soros vonalon elveszett bajt (pl. flash-torles alatt) nem ad hamis
     * adatot (sw_wan valasza, 2026-12-02). */
    eSkipLf = eLineEndCr;
    eBinActive = E_BOOL_TRUE;
    uyBinTrail = 0U;
    ulBinStart = ulGetTickInMs();
  } else { ; }
}
/*----------------------------------------------------------------------------*/

static void prvvOnLine(void) {
  const char *pc_P;
  E_BOOL_T e_Ok;
  uint32_t ul_A;
  uint32_t ul_B;

  e_Ok = E_BOOL_TRUE;
  if (yMylibStringCompare2(caLine, "OK") eq_eq 0) {
    if (eCmdPending eq_eq E_BOOL_TRUE) { eResp = E_WANMQTT_RESP_OK; } else { ; }
  }
  else if (yMylibStringCompare2(caLine, "ERROR") eq_eq 0) {
    if (eCmdPending eq_eq E_BOOL_TRUE) { eResp = E_WANMQTT_RESP_ERROR; ulRespErrCode = 0UL; } else { ; }
  }
  else if ((pc_P = prvpcAfter(caLine, "+CME ERROR:")) not_eq ptrNULL) {
    ul_A = prvulParseUint(ptr(pc_P), ptr(e_Ok));
    ulLastErrCode = ul_A;
    if (eCmdPending eq_eq E_BOOL_TRUE) { eResp = E_WANMQTT_RESP_ERROR; ulRespErrCode = ul_A; } else { ; }
  }
  else if (yMylibStringCompare2(caLine, "RDY") eq_eq 0) {
    /* A kartya ujraindult, mindent elfelejtett: elolrol (indulaskor varhato). */
    ulRdyCount++;
    if ((eState not_eq E_WANMQTT_START) and (eState not_eq E_WANMQTT_ALIVE) and (eState not_eq E_WANMQTT_OFF)
        and (eState not_eq E_WANMQTT_CARDOFF) and (eState not_eq E_WANMQTT_NOHOST)) { eRestartReq = E_BOOL_TRUE; } else { ; }
  }
  else if ((pc_P = prvpcAfter(caLine, "+SXNET:")) not_eq ptrNULL) {
    /* "+SXNET: <n>" (ertesites) vagy "+SXNET: <ertesites>,<n>" (lekerdezes) */
    ul_A = prvulParseUint(ptr(pc_P), ptr(e_Ok));
    if (*pc_P eq_eq ',') { pc_P++; ul_A = prvulParseUint(ptr(pc_P), ptr(e_Ok)); } else { ; }
    if (e_Ok eq_eq E_BOOL_TRUE) { lNet = (int32_t)ul_A; } else { ; }
  }
  else if ((pc_P = prvpcAfter(caLine, "+SXPATH:")) not_eq ptrNULL) {
    /* "+SXPATH: <port>" (lekerdezes) vagy "+SXPATH: <port>,<ok>" (atallas) */
    ul_A = prvulParseUint(ptr(pc_P), ptr(e_Ok));
    if (e_Ok eq_eq E_BOOL_TRUE) {
      lPath = (int32_t)ul_A;
      if (*pc_P eq_eq ',') {
        ulPathChanges++;
        /* Atallaskor a regi cim elveszik, MQTT-kapcsolat biztosan nincs. A
         * +SXMQSTAT elotte jon, de elveszhet (pl. flash-torles alatt): ezert
         * ez is kapcsolatvesztes (a sw_wan valasza, 2026-12-02). Ha a
         * +SXMQSTAT mar megjott, mar nem vagyunk online: nincs teendo. */
        if (prveOnline(eState) eq_eq E_BOOL_TRUE) { ulLostCount++; prvvFail(wanmqttRES_LOST); } else { ; }
      } else { ; }
    } else { ; }
  }
  else if ((pc_P = prvpcAfter(caLine, "+SXMQOPEN:")) not_eq ptrNULL) {
    (void)prvulParseUint(ptr(pc_P), ptr(e_Ok)); prvvParseComma(ptr(pc_P), ptr(e_Ok));
    ul_A = prvulParseUint(ptr(pc_P), ptr(e_Ok));
    if (e_Ok eq_eq E_BOOL_TRUE) { ulUrcOpen = ul_A; } else { ; }
  }
  else if ((pc_P = prvpcAfter(caLine, "+SXMQCONN:")) not_eq ptrNULL) {
    (void)prvulParseUint(ptr(pc_P), ptr(e_Ok)); prvvParseComma(ptr(pc_P), ptr(e_Ok));
    ul_A = prvulParseUint(ptr(pc_P), ptr(e_Ok));
    if (e_Ok eq_eq E_BOOL_TRUE) { ulUrcConn = ul_A; } else { ; }
  }
  else if ((pc_P = prvpcAfter(caLine, "+SXMQSUB:")) not_eq ptrNULL) {
    /* ertesites: 0,<msgid>,<res>; a lista (AT+SXMQSUB?) "-vel folytatodik */
    (void)prvulParseUint(ptr(pc_P), ptr(e_Ok)); prvvParseComma(ptr(pc_P), ptr(e_Ok));
    ul_A = prvulParseUint(ptr(pc_P), ptr(e_Ok)); prvvParseComma(ptr(pc_P), ptr(e_Ok));
    ul_B = prvulParseUint(ptr(pc_P), ptr(e_Ok));
    if (e_Ok eq_eq E_BOOL_TRUE) { usUrcSubId = (uint16_t)ul_A; ulUrcSub = ul_B; } else { ; }
  }
  else if ((pc_P = prvpcAfter(caLine, "+SXMQUNS:")) not_eq ptrNULL) {
    /* ertesites: 0,<msgid>,<res> */
    (void)prvulParseUint(ptr(pc_P), ptr(e_Ok)); prvvParseComma(ptr(pc_P), ptr(e_Ok));
    ul_A = prvulParseUint(ptr(pc_P), ptr(e_Ok)); prvvParseComma(ptr(pc_P), ptr(e_Ok));
    ul_B = prvulParseUint(ptr(pc_P), ptr(e_Ok));
    if (e_Ok eq_eq E_BOOL_TRUE) { usUrcUnsId = (uint16_t)ul_A; ulUrcUns = ul_B; } else { ; }
  }
  else if ((pc_P = prvpcAfter(caLine, "+SXMQPUB:")) not_eq ptrNULL) {
    (void)prvulParseUint(ptr(pc_P), ptr(e_Ok)); prvvParseComma(ptr(pc_P), ptr(e_Ok));
    ul_A = prvulParseUint(ptr(pc_P), ptr(e_Ok)); prvvParseComma(ptr(pc_P), ptr(e_Ok));
    ul_B = prvulParseUint(ptr(pc_P), ptr(e_Ok));
    /* az OK-val egy vetelben is johet, ezert csak feljegyezzuk */
    if ((e_Ok eq_eq E_BOOL_TRUE) and (ePub not_eq E_WANMQTT_PUB_IDLE) and ((uint16_t)ul_A eq_eq usPubId)) { ulUrcPub = ul_B; } else { ; }
  }
  else if ((pc_P = prvpcAfter(caLine, "+SXMQSTAT:")) not_eq ptrNULL) {
    /* ertesites: 0,<ok> -- a kapcsolat megszunt. A 11-et mi kertuk (SETUP). */
    (void)prvulParseUint(ptr(pc_P), ptr(e_Ok)); prvvParseComma(ptr(pc_P), ptr(e_Ok));
    ul_A = prvulParseUint(ptr(pc_P), ptr(e_Ok));
    if ((e_Ok eq_eq E_BOOL_TRUE) and (*pc_P not_eq ',') and (ul_A not_eq 11UL)) {
      if (prveOnline(eState) eq_eq E_BOOL_TRUE) {
        ulLostCount++;
        prvvFail(ul_A);
      } else { ; }
    } else { ; }
  }
  else if ((pc_P = prvpcAfter(caLine, "+SXMQDROP:")) not_eq ptrNULL) {
    (void)prvulParseUint(ptr(pc_P), ptr(e_Ok)); prvvParseComma(ptr(pc_P), ptr(e_Ok));
    ul_A = prvulParseUint(ptr(pc_P), ptr(e_Ok));
    if (e_Ok eq_eq E_BOOL_TRUE) { ulDropTotal = ul_A; } else { ; }
  }
  else if ((pc_P = prvpcAfter(caLine, "+SXMQRECV:")) not_eq ptrNULL) {
    prvvOnRecvHeader(pc_P);
  }
  else { ; } /* minden mas (ATI-sorok, visszhang) erdektelen */
}
/*----------------------------------------------------------------------------*/

#define wanmqttRX_PER_PASS  (256U)
static void prvvRx(void) {
  UBaseType_t uy_i;
  uint8_t uc_Byte;

  /* Egy keret, amely nem er be idoben (elveszett bajtok utan a hossz soha nem
   * telik be): eldobjuk, a feldolgozas a kovetkezo sortol folytatodik. */
  if ((eBinActive eq_eq E_BOOL_TRUE) and ((ulGetTickInMs() - ulBinStart) > wanmqttT_BIN_MS)) {
    eBinActive = E_BOOL_FALSE;
    ulBinRemain = 0UL;
    ulRxBadTo++;
  } else { ; }
  for (uy_i = 0U; uy_i < wanmqttRX_PER_PASS; uy_i++) {
    if (eFifoIsEmpty(wanmqttRX_FIFO) eq_eq E_BOOL_TRUE) { break; } else { ; }
    vFifoPop(wanmqttRX_FIFO, ptr(uc_Byte));
    if (eBinActive eq_eq E_BOOL_TRUE) {
      if (eSkipLf eq_eq E_BOOL_TRUE) {
        eSkipLf = E_BOOL_FALSE;
        if (uc_Byte eq_eq 0x0aU) { continue; } else { ; } /* a fejlec <LF>-je */
      } else { ; }
      if (ulBinRemain > 0UL) {
        /* nyers adat: barmi lehet, 0x0d es 0x0a is */
        if (ulBinIdx < wanmqttPAYLOAD_MAX) { ucaRxData[ulBinIdx] = uc_Byte; ulBinIdx++; } else { ; }
        ulBinRemain--;
        continue;
      } else { ; }
      /* a zaro <CR><LF> */
      if ((uyBinTrail eq_eq 0U) and (uc_Byte eq_eq 0x0dU)) { uyBinTrail = 1U; continue; } else { ; }
      if ((uyBinTrail eq_eq 1U) and (uc_Byte eq_eq 0x0aU)) {
        eBinActive = E_BOOL_FALSE;
        uyBinTrail = 0U;
        prvvOnBinaryDone();
        continue;
      } else { ; }
      /* hibas keret: eldobjuk, a bajt a sorfeldolgozohoz megy */
      eBinActive = E_BOOL_FALSE;
      uyBinTrail = 0U;
      ulRxBadTrail++;
      uyLineLen = 0U;
    } else { ; }
    if ((uc_Byte eq_eq 0x0dU) or (uc_Byte eq_eq 0x0aU)) {
      if (uyLineLen > 0U) {
        caLine[uyLineLen] = CHAR_CODE_NULL;
        eLineEndCr = (uc_Byte eq_eq 0x0dU) ? E_BOOL_TRUE : E_BOOL_FALSE;
        prvvOnLine();
        uyLineLen = 0U;
      } else { ; }
    }
    else if (uyLineLen eq_eq 0U) {
      if (uc_Byte eq_eq (uint8_t)'>') {
        if (eCmdPending eq_eq E_BOOL_TRUE) { eResp = E_WANMQTT_RESP_PROMPT; ulPromptTime = ulGetTickInMs(); } else { ; }
      }
      else if ((uc_Byte not_eq (uint8_t)' ') and (uc_Byte not_eq 0x00U)) { caLine[0] = (char)uc_Byte; uyLineLen = 1U; }
      else { ; } /* a "> " szokoze, a sor eleji szokoz, az indulaskori 0x00-k */
    }
    else if (uyLineLen < wanmqttLINE_MAX) { caLine[uyLineLen] = (char)uc_Byte; uyLineLen++; }
    else { ; } /* tul hosszu sor: a vege elveszik */
  }
}
/*----------------------------------------------------------------------------*/

/* A kartya ujrainditasa (RSTN, tap ki, wanmqttT_CARD_OFF_MS, tap be). */
static void prvvCardReset(E_BOOL_T e_dead) {
  ulCardResets++;
  if (e_dead eq_eq E_BOOL_TRUE) {
    ulDeadResets++;
    /* A kartya tobbszori ujrainditas utan sem valaszol: vegso eset, rendszer-
     * reset (D-007). Az IWDG vegzi (systemRESET: vegtelen ciklus). */
    if (ulDeadResets > wanmqttDEAD_RESETS_MAX) { systemRESET(); } else { ; }
  } else { ; }
  wanmqttPOWER_SET(E_BOOL_FALSE);
  prvvSetState(E_WANMQTT_CARDOFF);
}
/*----------------------------------------------------------------------------*/

/* Parancs, amelynek az OK-ja utan egy ertesites hozza az eredmenyt.
 * Visszateres: wanmqttRES_NONE, amig nincs vege; kulonben az eredmeny. */
static uint32_t prvulCmdWithUrc(const char *pc_cmd, uint32_t *pul_urc) {
  uint32_t ul_Now;

  ul_Now = ulGetTickInMs();
  if (uyStep eq_eq 0U) {
    *pul_urc = wanmqttRES_NONE;
    prvvSendCmd(pc_cmd);
    uyStep = 1U;
  }
  else if (uyStep eq_eq 1U) {
    if (eResp eq_eq E_WANMQTT_RESP_OK) { eCmdPending = E_BOOL_FALSE; uyStep = 2U; }
    else if (eResp eq_eq E_WANMQTT_RESP_ERROR) { return (wanmqttRES_CME_BASE + ulRespErrCode); }
    else if (eResp eq_eq E_WANMQTT_RESP_TIMEOUT) { return wanmqttRES_TIMEOUT; }
    else { ; }
  }
  else {
    if (*pul_urc not_eq wanmqttRES_NONE) { return *pul_urc; } else { ; }
    if ((ul_Now - ulCmdTime) > wanmqttT_URC_MS) { return wanmqttRES_TIMEOUT; } else { ; }
  }
  return wanmqttRES_NONE;
}
/*----------------------------------------------------------------------------*/

/* A kuldes lepesei az uzem (RUN) alatt. */
static void prvvPubMachine(void) {
  char ca_Cmd[wanmqttTOPIC_MAX + 48U];
  wanmqtt_txt_t x_Txt;
  uint32_t ul_Now;

  ul_Now = ulGetTickInMs();
  switch (ePub) {
    case E_WANMQTT_PUB_REQ:
      usPubId = prvusNextMsgId();
      ulUrcPub = wanmqttRES_NONE;
      prvvTxtInit(ptr(x_Txt), ca_Cmd, (sizeof ca_Cmd));
      prvvTxtStr(ptr(x_Txt), "AT+SXMQPUB=0,");
      prvvTxtDec(ptr(x_Txt), (uint32_t)usPubId); prvvTxtChar(ptr(x_Txt), ',');
      prvvTxtDec(ptr(x_Txt), (uint32_t)ucPubQos); prvvTxtChar(ptr(x_Txt), ',');
      prvvTxtDec(ptr(x_Txt), (ePubRetain eq_eq E_BOOL_TRUE) ? 1UL : 0UL); prvvTxtChar(ptr(x_Txt), ',');
      prvvTxtQuoted(ptr(x_Txt), caPubTopic); prvvTxtChar(ptr(x_Txt), ',');
      prvvTxtDec(ptr(x_Txt), ulPubLen);
      prvvSendCmd(ca_Cmd);
      ulPubSent = 0UL;
      /* 0 hossznal nincs '>' (kezikonyv 10.) */
      ePub = (ulPubLen eq_eq 0UL) ? E_WANMQTT_PUB_OK : E_WANMQTT_PUB_PROMPT;
      break;

    case E_WANMQTT_PUB_PROMPT:
      if (eResp eq_eq E_WANMQTT_RESP_PROMPT) {
        if ((ul_Now - ulPromptTime) >= wanmqttT_PROMPT_GAP_MS) { ePub = E_WANMQTT_PUB_DATA; } else { ; }
      }
      else if (eResp eq_eq E_WANMQTT_RESP_ERROR) { eCmdPending = E_BOOL_FALSE; prvvPubFinish(wanmqttRES_CME_BASE + ulRespErrCode); }
      else if (eResp eq_eq E_WANMQTT_RESP_TIMEOUT) { eCmdPending = E_BOOL_FALSE; prvvPubFinish(wanmqttRES_TIMEOUT); }
      else { ; }
      break;

    case E_WANMQTT_PUB_DATA:
      /* annyit, amennyi a FIFO-ba fer; a tobbit a kovetkezo korben */
      while ((ulPubSent < ulPubLen) and (eFifoIsFull(wanmqttTX_FIFO) not_eq E_BOOL_TRUE)) {
        vFifoPush(wanmqttTX_FIFO, ptr(ucaPubData[ulPubSent]));
        ulPubSent++;
      }
      ulCmdTime = ul_Now; /* az OK ideje az utolso bajttol szamit */
      if (ulPubSent >= ulPubLen) { eResp = E_WANMQTT_RESP_NONE; ePub = E_WANMQTT_PUB_OK; } else { ; }
      break;

    case E_WANMQTT_PUB_OK:
      if (eResp eq_eq E_WANMQTT_RESP_OK) { eCmdPending = E_BOOL_FALSE; ulPubTime = ul_Now; ePub = E_WANMQTT_PUB_RESULT; }
      else if (eResp eq_eq E_WANMQTT_RESP_ERROR) { eCmdPending = E_BOOL_FALSE; prvvPubFinish(wanmqttRES_CME_BASE + ulRespErrCode); }
      else if (eResp eq_eq E_WANMQTT_RESP_TIMEOUT) { eCmdPending = E_BOOL_FALSE; prvvPubFinish(wanmqttRES_TIMEOUT); }
      else { ; }
      break;

    case E_WANMQTT_PUB_RESULT:
      /* az eredmenyt a prvvOnLine() jegyzi fel (+SXMQPUB) */
      if (ulUrcPub not_eq wanmqttRES_NONE) { prvvPubFinish(ulUrcPub); }
      else if ((ul_Now - ulPubTime) > wanmqttT_URC_MS) { prvvPubFinish(wanmqttRES_TIMEOUT); }
      else { ; }
      break;

    default:
      break;
  }
}
/*----------------------------------------------------------------------------*/

static void prvvStateMachine(void) {
  char ca_Cmd[wanmqttTOPIC_MAX + 48U];
  wanmqtt_txt_t x_Txt;
  wanmqtt_sub_t *px_Sub;
  uint32_t ul_Now;
  uint32_t ul_Res;

  ul_Now = ulGetTickInMs();
  if ((eCmdPending eq_eq E_BOOL_TRUE) and ((eResp eq_eq E_WANMQTT_RESP_NONE) or (eResp eq_eq E_WANMQTT_RESP_PROMPT))
      and ((ul_Now - ulCmdTime) > wanmqttT_CMD_MS) and (ePub not_eq E_WANMQTT_PUB_DATA)) { eResp = E_WANMQTT_RESP_TIMEOUT; } else { ; }

  /* Hosszan nincs kapcsolat, pedig a kartya el: a kartya ujrainditasa (D-007). */
  if ((prveOnline(eState) not_eq E_BOOL_TRUE) and (eState not_eq E_WANMQTT_CARDOFF) and (eState not_eq E_WANMQTT_NOHOST)
      and ((ul_Now - ulNoConnSince) > wanmqttT_NOCONN_MS)) {
    ulNoConnSince = ul_Now;
    prvvCardReset(E_BOOL_FALSE);
    return;
  } else { ; }

  switch (eState) {
    case E_WANMQTT_OFF:
    case E_WANMQTT_NOHOST:
      break;

    case E_WANMQTT_START:
      if ((ul_Now - ulStateTime) >= wanmqttT_POWERUP_MS) {
        prvvSetState(E_WANMQTT_ALIVE);
        ulCmdTime = ul_Now - wanmqttT_ALIVE_MS;
      } else { ; }
      break;

    case E_WANMQTT_ALIVE:
      /* AT 250 ms-onkent, amig OK; az RDY-ra nem varunk */
      if ((eCmdPending eq_eq E_BOOL_TRUE) and (eResp eq_eq E_WANMQTT_RESP_OK)) { ulDeadResets = 0UL; prvvSetState(E_WANMQTT_SETUP); }
      else if ((ul_Now - ulStateTime) > wanmqttT_ALIVE_MAX_MS) { eFailedIn = eState; ulFails++; prvvCardReset(E_BOOL_TRUE); }
      else if ((ul_Now - ulCmdTime) >= wanmqttT_ALIVE_MS) { prvvSendCmd("AT"); }
      else { ; }
      break;

    case E_WANMQTT_SETUP:
      /* 0: AT+SXNET=1 (ertesites a halozat valtozasarol);
       * 1: AT+SXMQCLOSE=0 -- ha a kartya egy korabbi futasunkbol meg kapcsolodva
       *    van, bontjuk (a hibat -- nincs mit bontani -- nem nezzuk);
       * 2: AT+SXNET? -- az ertesites csak valtozaskor jon, a mar allo allapotot
       *    a lekerdezes adja. A 114 (meg nem olvasta be az azonositoit) utan ujra. */
      if (eCmdPending not_eq E_BOOL_TRUE) {
        if ((ul_Now - ulCmdTime) >= wanmqttT_NOTREADY_MS) {
          if (uyStep eq_eq 0U) { prvvSendCmd("AT+SXNET=1"); }
          else if (uyStep eq_eq 1U) { prvvSendCmd("AT+SXMQCLOSE=0"); }
          else { prvvSendCmd("AT+SXNET?"); }
        } else { ; }
      }
      else if ((eResp eq_eq E_WANMQTT_RESP_OK) or ((uyStep eq_eq 1U) and (eResp eq_eq E_WANMQTT_RESP_ERROR))) {
        eCmdPending = E_BOOL_FALSE;
        ulCmdTime = ul_Now - wanmqttT_NOTREADY_MS;
        uyStep++;
        if (uyStep > 2U) { prvvSetState(E_WANMQTT_WAITNET); } else { ; }
      }
      else if ((eResp eq_eq E_WANMQTT_RESP_ERROR) and (ulRespErrCode eq_eq 114UL)) { eCmdPending = E_BOOL_FALSE; }
      else if ((eResp eq_eq E_WANMQTT_RESP_ERROR) or (eResp eq_eq E_WANMQTT_RESP_TIMEOUT)) { prvvFail(wanmqttRES_CME_BASE + ulRespErrCode); }
      else { ; }
      break;

    case E_WANMQTT_WAITNET:
      /* +SXNET: 1 (van cim) vagy 3 (van cim, tartalek ut nelkul) -- kezikonyv 6. */
      if ((lNet eq_eq 1L) or (lNet eq_eq 3L)) { prvvSetState(E_WANMQTT_OPEN); } else { ; }
      break;

    case E_WANMQTT_OPEN:
      prvvTxtInit(ptr(x_Txt), ca_Cmd, (sizeof ca_Cmd));
#if defined(mqttsecretHOST)
      prvvTxtStr(ptr(x_Txt), "AT+SXMQOPEN=0,");
      prvvTxtQuoted(ptr(x_Txt), mqttsecretHOST); prvvTxtChar(ptr(x_Txt), ',');
      prvvTxtDec(ptr(x_Txt), (uint32_t)mqttsecretPORT);
#endif
      ul_Res = prvulCmdWithUrc(ca_Cmd, ptr(ulUrcOpen));
      if (ul_Res eq_eq wanmqttRES_OK) { prvvSetState(E_WANMQTT_CONN); }
      else if (ul_Res not_eq wanmqttRES_NONE) { prvvFail(ul_Res); }
      else { ; }
      break;

    case E_WANMQTT_CONN:
      prvvTxtInit(ptr(x_Txt), ca_Cmd, (sizeof ca_Cmd));
#if defined(mqttsecretHOST)
      prvvTxtStr(ptr(x_Txt), "AT+SXMQCONN=0,");
      prvvTxtQuoted(ptr(x_Txt), caClientId); prvvTxtChar(ptr(x_Txt), ',');
      prvvTxtQuoted(ptr(x_Txt), mqttsecretUSER); prvvTxtChar(ptr(x_Txt), ',');
      prvvTxtQuoted(ptr(x_Txt), mqttsecretPASS); prvvTxtChar(ptr(x_Txt), ',');
      prvvTxtDec(ptr(x_Txt), (uint32_t)wanmqttKEEPALIVE_S);
#endif
      ul_Res = prvulCmdWithUrc(ca_Cmd, ptr(ulUrcConn));
      if (ul_Res eq_eq wanmqttRES_OK) {
        ulConnects++;
        ulLastRes = wanmqttRES_OK;
        ulBackoffMs = wanmqttT_BACKOFF_MIN_MS;
        ulConnectedSince = ul_Now;
        pxSubCur = pxSubList;
        prvvSetState(E_WANMQTT_SUB);
      }
      else if (ul_Res not_eq wanmqttRES_NONE) {
        /* rossz azonosito / jelszo / jogosultsag: nincs ertelme surun probalni */
        if ((ul_Res eq_eq 2UL) or (ul_Res eq_eq 4UL) or (ul_Res eq_eq 5UL)) { ulBackoffMs = wanmqttT_BACKOFF_MAX_MS; } else { ; }
        prvvFail(ul_Res);
      }
      else { ; }
      break;

    case E_WANMQTT_SUB:
      /* a meg el nem fogadott feliratkozasok, sorban; a broker elutasitasa nem
       * bontja a kapcsolatot, az eredmeny a feliratkozasban marad */
      /* atlepjuk, amire ebben a kapcsolatban mar volt eredmeny, es ami leiratkozasra var */
      while ((pxSubCur not_eq (wanmqtt_sub_t *)ptrNULL) and (uyStep eq_eq 0U)
             and ((pxSubCur->ulResult not_eq wanmqttRES_NONE) or (prveUnsQueued(pxSubCur->pcFilter) eq_eq E_BOOL_TRUE))) { pxSubCur = pxSubCur->pxNext; }
      if (pxSubCur eq_eq (wanmqtt_sub_t *)ptrNULL) { prvvSetState(E_WANMQTT_RUN); break; } else { ; }
      px_Sub = pxSubCur;
      prvvTxtInit(ptr(x_Txt), ca_Cmd, (sizeof ca_Cmd));
      if (uyStep eq_eq 0U) {
        prvvTxtStr(ptr(x_Txt), "AT+SXMQSUB=0,");
        prvvTxtDec(ptr(x_Txt), (uint32_t)prvusNextMsgId()); prvvTxtChar(ptr(x_Txt), ',');
        prvvTxtQuoted(ptr(x_Txt), px_Sub->pcFilter); prvvTxtChar(ptr(x_Txt), ',');
        prvvTxtDec(ptr(x_Txt), (uint32_t)px_Sub->ucQos);
      } else { ; }
      ul_Res = prvulCmdWithUrc(ca_Cmd, ptr(ulUrcSub));
      if ((ul_Res not_eq wanmqttRES_NONE) and ((ul_Res >= wanmqttRES_LOST) or (usUrcSubId eq_eq usMsgId))) {
        if (ul_Res eq_eq wanmqttRES_TIMEOUT) { prvvFail(ul_Res); break; } else { ; }
        /* 130: a kartyan nincs kapcsolat, a +SXMQSTAT elveszhetett (pl.
         * flash-torles alatt) -- kapcsolatvesztes */
        if (ul_Res eq_eq (wanmqttRES_CME_BASE + wanmqttCME_NOCONN)) { ulLostCount++; prvvFail(ul_Res); break; } else { ; }
        if ((prveInList(px_Sub) eq_eq E_BOOL_TRUE) and (prveUnsQueued(px_Sub->pcFilter) not_eq E_BOOL_TRUE)) {
          px_Sub->ulResult = ul_Res;
          px_Sub->eConfirmed = (ul_Res eq_eq wanmqttRES_OK) ? E_BOOL_TRUE : E_BOOL_FALSE;
          pxSubCur = px_Sub->pxNext;
        } else {
          /* kozben megszuntettek (es esetleg ujra regisztraltak): az eredmeny
           * nem az ove; a lista elejerol folytatjuk */
          pxSubCur = pxSubList;
        }
        uyStep = 0U;
        eCmdPending = E_BOOL_FALSE;
      }
      else if (ul_Res not_eq wanmqttRES_NONE) { ulUrcSub = wanmqttRES_NONE; } /* egy korabbi kerese: tovabb varunk */
      else { ; }
      break;

    case E_WANMQTT_UNS:
      if (uyUnsCount eq_eq 0U) { eState = E_WANMQTT_RUN; ulStateTime = ul_Now; uyStep = 0U; break; } else { ; }
      prvvTxtInit(ptr(x_Txt), ca_Cmd, (sizeof ca_Cmd));
      if (uyStep eq_eq 0U) {
        prvvTxtStr(ptr(x_Txt), "AT+SXMQUNS=0,");
        prvvTxtDec(ptr(x_Txt), (uint32_t)prvusNextMsgId()); prvvTxtChar(ptr(x_Txt), ',');
        prvvTxtQuoted(ptr(x_Txt), caaUnsFilter[0]);
      } else { ; }
      ul_Res = prvulCmdWithUrc(ca_Cmd, ptr(ulUrcUns));
      if ((ul_Res not_eq wanmqttRES_NONE) and ((ul_Res >= wanmqttRES_LOST) or (usUrcUnsId eq_eq usMsgId))) {
        ulLastUnsRes = ul_Res;
        if (ul_Res eq_eq wanmqttRES_TIMEOUT) { prvvFail(ul_Res); break; } else { ; }
        if (ul_Res eq_eq (wanmqttRES_CME_BASE + wanmqttCME_NOCONN)) { ulLostCount++; prvvFail(ul_Res); break; } else { ; }
        uyStep = 0U;
        eCmdPending = E_BOOL_FALSE;
        /* 0: kesz; 134: nincs a kartyan (kesz); a 130 (nincs kapcsolat) fent:
         * kapcsolatvesztes, a sor torlodik. 1, 2 (a feliratkozas marad),
         * 133 (meg folyamatban), 107 (a kartya tele): kesobb ujra, legfeljebb
         * wanmqttUNS_TRIES-szor; utana a kovetkezo kapcsolodas torli. */
        if ((ul_Res eq_eq wanmqttRES_OK) or (ul_Res eq_eq (wanmqttRES_CME_BASE + 134UL))) { ulUnsDone++; prvvUnsPop(); }
        else {
          uyUnsTries++;
          if (uyUnsTries >= wanmqttUNS_TRIES) { prvvUnsPop(); } else { ; }
          ulUnsRetryAt = ul_Now + wanmqttT_UNS_RETRY_MS;
          eState = E_WANMQTT_RUN; ulStateTime = ul_Now;
        }
      }
      else if (ul_Res not_eq wanmqttRES_NONE) { ulUrcUns = wanmqttRES_NONE; } /* egy korabbi kerese: tovabb varunk */
      else { ; }
      break;

    case E_WANMQTT_RUN:
      if (eNoConnSeen eq_eq E_BOOL_TRUE) {
        /* egy kuldes 130-at kapott: a kartyan nincs kapcsolat */
        eNoConnSeen = E_BOOL_FALSE;
        ulLostCount++;
        prvvFail(wanmqttRES_CME_BASE + wanmqttCME_NOCONN);
      }
      else if (ePub not_eq E_WANMQTT_PUB_IDLE) { prvvPubMachine(); }
      else if ((uyUnsCount > 0U) and ((int32_t)(ul_Now - ulUnsRetryAt) >= 0L)) {
        /* leiratkozas elobb, hogy a kartyan felszabaduljon a hely */
        eState = E_WANMQTT_UNS; ulStateTime = ul_Now; uyStep = 0U;
      }
      else {
        /* utolag regisztralt feliratkozas: ha nincs kuldes, sorra kerul */
        for (px_Sub = pxSubList; px_Sub not_eq (wanmqtt_sub_t *)ptrNULL; px_Sub = px_Sub->pxNext) {
          if ((px_Sub->ulResult eq_eq wanmqttRES_NONE) and (prveUnsQueued(px_Sub->pcFilter) not_eq E_BOOL_TRUE)) { break; } else { ; }
        }
        if (px_Sub not_eq (wanmqtt_sub_t *)ptrNULL) {
          eState = E_WANMQTT_SUB; ulStateTime = ul_Now; uyStep = 0U; pxSubCur = px_Sub;
        } else { ; }
      }
      break;

    case E_WANMQTT_BACKOFF:
      if ((ul_Now - ulStateTime) >= ulBackoffMs) {
        if (ulBackoffMs < wanmqttT_BACKOFF_MAX_MS) { ulBackoffMs *= 2UL; } else { ; }
        if (ulBackoffMs > wanmqttT_BACKOFF_MAX_MS) { ulBackoffMs = wanmqttT_BACKOFF_MAX_MS; } else { ; }
        /* a kartya el-e meg? az ALIVE eldonti, utana a teljes menet */
        prvvSetState(E_WANMQTT_ALIVE);
        ulCmdTime = ul_Now - wanmqttT_ALIVE_MS;
      } else { ; }
      break;

    case E_WANMQTT_CARDOFF:
      if ((ul_Now - ulStateTime) >= wanmqttT_CARD_OFF_MS) {
        wanmqttPOWER_SET(E_BOOL_TRUE);
        prvvSetState(E_WANMQTT_START);
      } else { ; }
      break;

    default:
      prvvSetState(E_WANMQTT_START);
      break;
  }
}
/*----------------------------------------------------------------------------*/

static void prvvTask(sys_task_vars_t *px_pars) {
  (void)px_pars;

  prvvRx();

#if !defined(mqttsecretHOST)
  if (eState not_eq E_WANMQTT_NOHOST) { prvvSetState(E_WANMQTT_NOHOST); } else { ; }
  return;
#endif
  if (eCardResetReq eq_eq E_BOOL_TRUE) {
    eCardResetReq = E_BOOL_FALSE;
    prvvCardReset(E_BOOL_FALSE);
  }
  /* A tap a projekte (wanmqttPOWER_GET/SET); a CARDOFF alatt mi kapcsoltuk le. */
  else if ((wanmqttPOWER_GET() not_eq E_BOOL_TRUE) and (eState not_eq E_WANMQTT_CARDOFF)) {
    if (eState not_eq E_WANMQTT_OFF) { prvvSetState(E_WANMQTT_OFF); } else { ; }
  }
  else if (eState eq_eq E_WANMQTT_OFF) { prvvSetState(E_WANMQTT_START); }
  else if (eRestartReq eq_eq E_BOOL_TRUE) { eRestartReq = E_BOOL_FALSE; prvvSetState(E_WANMQTT_START); }
  else { prvvStateMachine(); }
}
/*----------------------------------------------------------------------------*/

void vWanMqttAddSubscribe(wanmqtt_sub_t *px_sub) {
  wanmqtt_sub_t *px_Last;
  UBaseType_t uy_n;

  px_sub->eConfirmed = E_BOOL_FALSE;
  px_sub->ulResult = wanmqttRES_NONE;
  px_sub->pxNext = (wanmqtt_sub_t *)ptrNULL;
  uy_n = 1U;
  if (pxSubList eq_eq (wanmqtt_sub_t *)ptrNULL) { pxSubList = px_sub; }
  else {
    px_Last = pxSubList;
    while (px_Last->pxNext not_eq (wanmqtt_sub_t *)ptrNULL) {
      if (px_Last eq_eq px_sub) { return; } else { ; } /* mar a listaban */
      px_Last = px_Last->pxNext; uy_n++;
    }
    if (px_Last eq_eq px_sub) { return; } else { ; }
    if (uy_n >= wanmqttSUB_MAX) { return; } else { ; } /* a kartya 4-et tud */
    px_Last->pxNext = px_sub;
  }
}
/*----------------------------------------------------------------------------*/

/* A feliratkozas megszuntetese: a visszahivas azonnal megszunik (a meg
 * beerkezo uzenetek, sw_wan valasza 3., nem jutnak el hozza), es ha a kartyan
 * el (vagy folyamatban van), AT+SXMQUNS megy ki. A szuro szovege lemasolodik,
 * a feliratkozas a hivas utan ujra felhasznalhato (akar mas szurovel is). */
void vWanMqttRemoveSubscribe(wanmqtt_sub_t *px_sub) {
  wanmqtt_sub_t *px_Prev;
  E_BOOL_T e_OnCard;
  uint32_t ul_i;

  if (prveInList(px_sub) not_eq E_BOOL_TRUE) { return; } else { ; }
  e_OnCard = (px_sub->eConfirmed eq_eq E_BOOL_TRUE) ? E_BOOL_TRUE : E_BOOL_FALSE;
  if ((eState eq_eq E_WANMQTT_SUB) and (pxSubCur eq_eq px_sub) and (uyStep not_eq 0U)) { e_OnCard = E_BOOL_TRUE; } else { ; }
  /* kivetel a listabol; a px_sub->pxNext marad, egy folyamatban levo SUB
   * eredmenye utan a menet a lista elejerol folytatodik */
  if (pxSubList eq_eq px_sub) { pxSubList = px_sub->pxNext; }
  else {
    px_Prev = pxSubList;
    while (px_Prev->pxNext not_eq px_sub) { px_Prev = px_Prev->pxNext; }
    px_Prev->pxNext = px_sub->pxNext;
  }
  if ((e_OnCard eq_eq E_BOOL_TRUE) and (prveOnline(eState) eq_eq E_BOOL_TRUE)
      and (uyUnsCount < wanmqttSUB_MAX) and (prveUnsQueued(px_sub->pcFilter) not_eq E_BOOL_TRUE)) {
    for (ul_i = 0UL; (px_sub->pcFilter[ul_i] not_eq CHAR_CODE_NULL) and (ul_i < wanmqttTOPIC_MAX); ul_i++) { caaUnsFilter[uyUnsCount][ul_i] = px_sub->pcFilter[ul_i]; }
    caaUnsFilter[uyUnsCount][ul_i] = CHAR_CODE_NULL;
    uyUnsCount++;
  } else { ; }
  px_sub->eConfirmed = E_BOOL_FALSE;
  px_sub->ulResult = wanmqttRES_NONE;
}
/*----------------------------------------------------------------------------*/

/* Kuldes: a topic es az adat atmasolodik, a hivo puffere rogton ujra hasznalhato.
 * Hamis, ha nincs kapcsolat, egy kuldes meg folyik, vagy a parameter hibas;
 * ilyenkor a visszahivas nem hivodik. */
E_BOOL_T eWanMqttPublish(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len, uint8_t uc_qos, E_BOOL_T e_retain, wanmqtt_pub_done_t v_done) {
  uint32_t ul_i;

  if ((eState not_eq E_WANMQTT_RUN) or (ePub not_eq E_WANMQTT_PUB_IDLE)) { return E_BOOL_FALSE; } else { ; }
  if ((ul_len > wanmqttPAYLOAD_MAX) or (uc_qos > 1U) or (prvulStrLen(pc_topic) > wanmqttTOPIC_MAX)) { return E_BOOL_FALSE; } else { ; }
  for (ul_i = 0UL; pc_topic[ul_i] not_eq CHAR_CODE_NULL; ul_i++) { caPubTopic[ul_i] = pc_topic[ul_i]; }
  caPubTopic[ul_i] = CHAR_CODE_NULL;
  for (ul_i = 0UL; ul_i < ul_len; ul_i++) { ucaPubData[ul_i] = puc_data[ul_i]; }
  ulPubLen = ul_len;
  ucPubQos = uc_qos;
  ePubRetain = e_retain;
  vPubDone = v_done;
  ePub = E_WANMQTT_PUB_REQ;
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

E_BOOL_T eWanMqttIsConnected(void) {
  return prveOnline(eState);
}
/*----------------------------------------------------------------------------*/

/* Kapcsolodva, es nincs uton parancs vagy kuldes: pl. egy flash-torles elott
 * (a torles alatt a soros vonalon bajtok vesznek el). */
E_BOOL_T eWanMqttIsIdle(void) {
  return ((eState eq_eq E_WANMQTT_RUN) and (ePub eq_eq E_WANMQTT_PUB_IDLE) and (eCmdPending not_eq E_BOOL_TRUE)) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

const char *pcWanMqttGetClientId(void) {
  return caClientId;
}
/*----------------------------------------------------------------------------*/

/* A konzolos proba feliratkozasa: az utolso uzenet eleje megmarad. */
static void prvvTestReceive(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len) {
  uint32_t ul_i;

  for (ul_i = 0UL; (pc_topic[ul_i] not_eq CHAR_CODE_NULL) and (ul_i < wanmqttTOPIC_MAX); ul_i++) { caTestTopic[ul_i] = pc_topic[ul_i]; }
  caTestTopic[ul_i] = CHAR_CODE_NULL;
  for (ul_i = 0UL; (ul_i < ul_len) and (ul_i < (sizeof ucaTestData)); ul_i++) { ucaTestData[ul_i] = puc_data[ul_i]; }
  ulTestLen = ul_len;
  ulTestRx++;
}
/*----------------------------------------------------------------------------*/

threadSTATIC_FUNCTION(prveCliCmdMqtt(UBaseType_t uy_argc, char *pca_argv[], cli_cmd_vars_t *px_vars)) {
  wanmqtt_txt_t x_Txt;
  uint32_t ul_i;
  uint32_t ul_Now;
  E_BOOL_T e_Ok;

  threadBEGIN(ptr(px_vars->xPt), wanmqttTHREAD_ID_CMD_MQTT)
  px_vars->pcStr = (char *)strWanMqttCrLf;
  threadYIELD(ptr(px_vars->xPt))
  /**/
  e_Ok = E_BOOL_TRUE;
  if (uy_argc eq_eq 1U) { ; }
  else if ((uy_argc eq_eq 2U) and (yMylibStringCompare2(pca_argv[1], "RESTART") eq_eq 0)) { eRestartReq = E_BOOL_TRUE; }
  else if ((uy_argc eq_eq 2U) and (yMylibStringCompare2(pca_argv[1], "CARD") eq_eq 0)) { eCardResetReq = E_BOOL_TRUE; }
  else if ((uy_argc eq_eq 4U) and (yMylibStringCompare2(pca_argv[1], "PUB") eq_eq 0)) {
    e_Ok = eWanMqttPublish(pca_argv[2], (const uint8_t *)pca_argv[3], prvulStrLen(pca_argv[3]), 1U, E_BOOL_FALSE, (wanmqtt_pub_done_t)ptrNULL);
  }
  else if ((uy_argc eq_eq 3U) and (yMylibStringCompare2(pca_argv[1], "SUB") eq_eq 0) and (prvulStrLen(pca_argv[2]) <= wanmqttTOPIC_MAX)) {
    /* egy proba-feliratkozas; a korabbi szurorol leiratkozik */
    vWanMqttRemoveSubscribe(ptr(xTestSub));
    for (ul_i = 0UL; pca_argv[2][ul_i] not_eq CHAR_CODE_NULL; ul_i++) { caTestFilter[ul_i] = pca_argv[2][ul_i]; }
    caTestFilter[ul_i] = CHAR_CODE_NULL;
    xTestSub.pcFilter = caTestFilter;
    xTestSub.ucQos = 1U;
    xTestSub.vReceive = prvvTestReceive;
    vWanMqttAddSubscribe(ptr(xTestSub));
  }
  else if ((uy_argc eq_eq 2U) and (yMylibStringCompare2(pca_argv[1], "UNSUB") eq_eq 0)) {
    vWanMqttRemoveSubscribe(ptr(xTestSub));
  }
  else { e_Ok = E_BOOL_FALSE; }
  if (uy_argc not_eq 1U) {
    px_vars->pcStr = (e_Ok eq_eq E_BOOL_TRUE) ? (char *)"OK" : (char *)"ERROR";
    threadYIELD(ptr(px_vars->xPt))
  } else {
    ul_Now = ulGetTickInMs();
    /* 1. sor: a menet allapota */
    prvvTxtInit(ptr(x_Txt), (char *)px_vars->ucaBuffer, cliVARS_BUFFER_ARRAY_SIZE);
    prvvTxtStr(ptr(x_Txt), "state="); prvvTxtStr(ptr(x_Txt), pcaWanMqttStateName[eState]);
    prvvTxtStr(ptr(x_Txt), " net="); prvvTxtDec(ptr(x_Txt), (lNet < 0L) ? 99UL : (uint32_t)lNet);
    prvvTxtStr(ptr(x_Txt), " path="); prvvTxtDec(ptr(x_Txt), (lPath < 0L) ? 0UL : (uint32_t)lPath);
    if (eState eq_eq E_WANMQTT_RUN) { prvvTxtStr(ptr(x_Txt), " up="); prvvTxtDec(ptr(x_Txt), (ul_Now - ulConnectedSince) / 1000UL); prvvTxtChar(ptr(x_Txt), 's'); } else { ; }
    prvvTxtStr(ptr(x_Txt), strWanMqttCrLf);
    /* 2. sor: a broker (a jelszo nem, csak a hossza) */
#if defined(mqttsecretHOST)
    prvvTxtStr(ptr(x_Txt), "host="); prvvTxtStr(ptr(x_Txt), mqttsecretHOST);
    prvvTxtChar(ptr(x_Txt), ':'); prvvTxtDec(ptr(x_Txt), (uint32_t)mqttsecretPORT);
    prvvTxtStr(ptr(x_Txt), " user="); prvvTxtStr(ptr(x_Txt), mqttsecretUSER);
    prvvTxtStr(ptr(x_Txt), " pass=("); prvvTxtDec(ptr(x_Txt), prvulStrLen(mqttsecretPASS)); prvvTxtStr(ptr(x_Txt), " chars)");
#else
    prvvTxtStr(ptr(x_Txt), "host=none (no mqtt_secret.h)");
#endif
    prvvTxtStr(ptr(x_Txt), " id="); prvvTxtStr(ptr(x_Txt), caClientId);
    prvvTxtStr(ptr(x_Txt), strWanMqttCrLf);
    /* 3. sor: szamlalok */
    prvvTxtStr(ptr(x_Txt), "connects="); prvvTxtDec(ptr(x_Txt), ulConnects);
    prvvTxtStr(ptr(x_Txt), " lost="); prvvTxtDec(ptr(x_Txt), ulLostCount);
    prvvTxtStr(ptr(x_Txt), " fails="); prvvTxtDec(ptr(x_Txt), ulFails);
    if (ulFails not_eq 0UL) { prvvTxtStr(ptr(x_Txt), " failedin="); prvvTxtStr(ptr(x_Txt), pcaWanMqttStateName[eFailedIn]); } else { ; }
    prvvTxtStr(ptr(x_Txt), " lastres="); prvvTxtDec(ptr(x_Txt), ulLastRes);
    prvvTxtStr(ptr(x_Txt), " lasterr="); prvvTxtDec(ptr(x_Txt), ulLastErrCode);
    prvvTxtStr(ptr(x_Txt), " backoff="); prvvTxtDec(ptr(x_Txt), ulBackoffMs / 1000UL); prvvTxtChar(ptr(x_Txt), 's');
    prvvTxtStr(ptr(x_Txt), " cardresets="); prvvTxtDec(ptr(x_Txt), ulCardResets);
    prvvTxtStr(ptr(x_Txt), " rdy="); prvvTxtDec(ptr(x_Txt), ulRdyCount);
    prvvTxtStr(ptr(x_Txt), " pathchg="); prvvTxtDec(ptr(x_Txt), ulPathChanges);
    prvvTxtStr(ptr(x_Txt), strWanMqttCrLf);
    prvvTxtStr(ptr(x_Txt), "pub ok="); prvvTxtDec(ptr(x_Txt), ulPubOk);
    prvvTxtStr(ptr(x_Txt), " fail="); prvvTxtDec(ptr(x_Txt), ulPubFail);
    prvvTxtStr(ptr(x_Txt), " lastres="); prvvTxtDec(ptr(x_Txt), ulLastPubRes);
    prvvTxtStr(ptr(x_Txt), " rx="); prvvTxtDec(ptr(x_Txt), ulRxCount);
    prvvTxtStr(ptr(x_Txt), " drop="); prvvTxtDec(ptr(x_Txt), ulDropTotal);
    prvvTxtStr(ptr(x_Txt), " rxbad="); prvvTxtDec(ptr(x_Txt), ulRxBadTo + ulRxBadTrail);
    prvvTxtStr(ptr(x_Txt), " rxbadto="); prvvTxtDec(ptr(x_Txt), ulRxBadTo);
    prvvTxtStr(ptr(x_Txt), " rxbadtrail="); prvvTxtDec(ptr(x_Txt), ulRxBadTrail);
    prvvTxtStr(ptr(x_Txt), " uns="); prvvTxtDec(ptr(x_Txt), ulUnsDone);
    prvvTxtStr(ptr(x_Txt), " unsq="); prvvTxtDec(ptr(x_Txt), (uint32_t)uyUnsCount);
    prvvTxtStr(ptr(x_Txt), " unsres="); prvvTxtDec(ptr(x_Txt), ulLastUnsRes);
    px_vars->pcStr = (char *)px_vars->ucaBuffer;
    threadYIELD(ptr(px_vars->xPt))
    /* a proba-feliratkozas */
    if (xTestSub.pcFilter not_eq ptrNULL) {
      prvvTxtInit(ptr(x_Txt), (char *)px_vars->ucaBuffer, cliVARS_BUFFER_ARRAY_SIZE);
      prvvTxtStr(ptr(x_Txt), strWanMqttCrLf);
      prvvTxtStr(ptr(x_Txt), "test sub "); prvvTxtQuoted(ptr(x_Txt), caTestFilter);
      prvvTxtStr(ptr(x_Txt), (prveInList(ptr(xTestSub)) eq_eq E_BOOL_TRUE) ? "" : " (removed)");
      prvvTxtStr(ptr(x_Txt), " ok="); prvvTxtDec(ptr(x_Txt), (xTestSub.eConfirmed eq_eq E_BOOL_TRUE) ? 1UL : 0UL);
      prvvTxtStr(ptr(x_Txt), " res="); prvvTxtDec(ptr(x_Txt), xTestSub.ulResult);
      prvvTxtStr(ptr(x_Txt), " rx="); prvvTxtDec(ptr(x_Txt), ulTestRx);
      if (ulTestRx not_eq 0UL) {
        prvvTxtStr(ptr(x_Txt), " last "); prvvTxtQuoted(ptr(x_Txt), caTestTopic);
        prvvTxtStr(ptr(x_Txt), " len="); prvvTxtDec(ptr(x_Txt), ulTestLen);
        prvvTxtStr(ptr(x_Txt), " data=");
        for (ul_i = 0UL; (ul_i < ulTestLen) and (ul_i < (sizeof ucaTestData)); ul_i++) {
          prvvTxtChar(ptr(x_Txt), ((ucaTestData[ul_i] >= 0x20U) and (ucaTestData[ul_i] < 0x7fU)) ? (char)ucaTestData[ul_i] : '.');
        }
      } else { ; }
      px_vars->pcStr = (char *)px_vars->ucaBuffer;
      threadYIELD(ptr(px_vars->xPt))
    } else { ; }
  }
  threadEND(ptr(px_vars->xPt))
}
/*----------------------------------------------------------------------------*/

E_BOOL_T eWanMqttInitialize(void) {
  pxSubList = (wanmqtt_sub_t *)ptrNULL;
  pxSubCur = (wanmqtt_sub_t *)ptrNULL;
  ePub = E_WANMQTT_PUB_IDLE;
  vPubDone = (wanmqtt_pub_done_t)ptrNULL;
  ulBackoffMs = wanmqttT_BACKOFF_MIN_MS;
  ulLastRes = wanmqttRES_NONE;
  ulLastPubRes = wanmqttRES_NONE;
  ulLastUnsRes = wanmqttRES_NONE;
  eNoConnSeen = E_BOOL_FALSE;
  uyUnsCount = 0U;
  uyUnsTries = 0U;
  ulUnsRetryAt = ulGetTickInMs();
  lNet = -1L;
  lPath = -1L;
  usMsgId = 0U;
  xTestSub.pcFilter = (const char *)ptrNULL;
  caClientId[0] = CHAR_CODE_NULL;
  eState = E_WANMQTT_OFF;
  ulNoConnSince = ulGetTickInMs();

  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

E_BOOL_T eWanMqttPostInitialize(void) {
  wanmqtt_txt_t x_Txt;

  /* Kliensazonosito: wanmqttCLIENT_PREFIX + wanmqttUID (pl. "rtumio-" + az MCU
   * 24 jegyu UID-je), legfeljebb 31 karakter -- a kartya hatara. */
  prvvTxtInit(ptr(x_Txt), caClientId, (sizeof caClientId));
  prvvTxtStr(ptr(x_Txt), wanmqttCLIENT_PREFIX);
  prvvTxtStr(ptr(x_Txt), wanmqttUID);
  /**/
  xTaskWanMqtt.pcTaskName = strWanMqttTaskName;
  xTaskWanMqtt.vHandler = prvvTask;
  vMyscAddTask(ptr(xTaskWanMqtt));
  /**/
  xCliCmdMqtt.pcCmdName = strCmdMqttName;
  xCliCmdMqtt.pcCmdDesc = strCmdMqttDesc;
  xCliCmdMqtt.pcCmdHelp = strCmdMqttHelp;
  xCliCmdMqtt.eHandler = prveCliCmdMqtt;
  vCliAddCmd(ptr(xCliCmdMqtt));

  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * MQTT-felulet (mqtt_if.h)
 *----------------------------------------------------------------------------*/
void vMqttIfAddSubscribe(mqttif_sub_t *px_sub) { vWanMqttAddSubscribe(px_sub); }
void vMqttIfRemoveSubscribe(mqttif_sub_t *px_sub) { vWanMqttRemoveSubscribe(px_sub); }
E_BOOL_T eMqttIfPublish(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len, uint8_t uc_qos, E_BOOL_T e_retain, mqttif_pub_done_t v_done) {
  return eWanMqttPublish(pc_topic, puc_data, ul_len, uc_qos, e_retain, v_done);
}
E_BOOL_T eMqttIfIsConnected(void) { return eWanMqttIsConnected(); }
E_BOOL_T eMqttIfIsIdle(void) { return eWanMqttIsIdle(); }
const char *pcMqttIfGetClientId(void) { return pcWanMqttGetClientId(); }
uint32_t ulMqttIfRxMax(void) { return (uint32_t)wanmqttPAYLOAD_MAX; }
/*----------------------------------------------------------------------------*/
