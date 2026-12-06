/*------------------------------------------------------------------------------
 * Gazdagepes proba: a kozvetito (src/relay, gazda) es a soros szallitas
 * (src/transport/serial, kartya) egyutt, egy hamis MQTT-vel es szervermodellel
 * (info, req ablak, data utem), hamis soros vonallal (a kartya szektortorlese
 * alatt a beerkezo bajtok elvesznek). Futtatas: bash test/run.sh
 *----------------------------------------------------------------------------*/
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "fwupd_core.h"
#include "fwupd_port.h"
#include "fwupd_util.h"
#include "fwupd_v2.h"
#include "fwupd_transport.h"
#include "fwupd_serial.h"
#include "fwupd_serial_port.h"
#include "fwupd_mqtt_port.h"
#include "fwupd_relay.h"
#include "fwupd_relay_port.h"

static int iFails;
#define CHECK(c) do { if (!(c)) { printf("  HIBA %s:%d: %s\n", __FILE__, __LINE__, #c); iFails++; } } while (0)

static uint32_t ulMs;
const char *pcTestHwId = "MG-UgA4ABdRNTQ3NjQ0";
const char *pcTestHostIp = "192.168.48.71";

/*------------------------------------------------------------------------------
 * A kartya platformportja (hamis)
 *----------------------------------------------------------------------------*/
static uint8_t ucaStore[fwupdSTORE_SIZE];
static uint8_t ucaImg[fwupdSTORE_SIZE];
static uint32_t ulImgLen;
static uint8_t ucaImgId[16];
static uint8_t ucaOwn[16];
static int iReset;
static int iEraseCalls;
static int iErases;
static int iEraseNoHold;          /* torles, mikozben a gazda nem tartott */
static int iEraseDuringTx;        /* torles, mikozben a kartya valasza meg ment */
static int iStall;                /* a kartya all (szektortorles): ennyi ms */
static int iWriteBusy;
static uint8_t ucaSigWant[64];
static uint32_t ulSigCrc;
static int iHold;
static int iCardTx, iHostTx;      /* a kuldesbol hatralevo ms */

E_FWUPD_RES_T eFwupdPortErase(void) {
  if (!iHold) { iEraseNoHold++; }
  if (iCardTx > 0) { iEraseDuringTx++; }
  iStall = 40;
  if (++iEraseCalls < 3) { return E_FWUPD_RES_BUSY; }
  iEraseCalls = 0;
  memset(ucaStore, 0xff, sizeof ucaStore);
  iErases++;
  return E_FWUPD_RES_OK;
}
E_FWUPD_RES_T eFwupdPortWrite(uint32_t ul_ofs, const uint8_t *puc_data, uint32_t ul_len) {
  uint32_t ul_I;
  if (iWriteBusy == 0) { iWriteBusy = 1; return E_FWUPD_RES_BUSY; }
  iWriteBusy = 0;
  for (ul_I = 0; ul_I < ul_len; ul_I++) {
    if (ucaStore[ul_ofs + ul_I] != 0xff) { return E_FWUPD_RES_ERR; }
    ucaStore[ul_ofs + ul_I] = puc_data[ul_I];
  }
  return E_FWUPD_RES_OK;
}
void vFwupdPortRead(uint32_t ul_ofs, uint8_t *puc_data, uint32_t ul_len) { memcpy(puc_data, &ucaStore[ul_ofs], ul_len); }
E_FWUPD_RES_T eFwupdPortCheckId(const uint8_t *puc_id, uint32_t ul_len) {
  return ((ul_len == ulImgLen) && (memcmp(puc_id, ucaImgId, 16) == 0) && (memcmp(ucaStore, ucaImg, ul_len) == 0)) ? E_FWUPD_RES_OK : E_FWUPD_RES_ERR;
}
E_BOOL_T eFwupdPortOwnId(uint8_t *puc_id) { memcpy(puc_id, ucaOwn, 16); return E_BOOL_TRUE; }
E_BOOL_T eFwupdPortStoreStale(void) { return E_BOOL_FALSE; }
const char *pcFwupdPortVersion(void) { return "1.3.0"; }
void vFwupdPortSigStart(const uint8_t *puc_sig) { memcpy(ucaSigWant, puc_sig, 64); ulSigCrc = fwupdCRC_INIT; }
void vFwupdPortSigAdd(const uint8_t *puc_data, uint32_t ul_len) { ulSigCrc = ulFwupdCrc32(ulSigCrc, puc_data, ul_len); }
E_BOOL_T eFwupdPortSigFinish(void) {
  uint8_t uca_S[64] = { 0 };
  memcpy(uca_S, &ulSigCrc, 4);
  return (memcmp(uca_S, ucaSigWant, 64) == 0) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
uint32_t ulFwupdPortMs(void) { return ulMs; }
void vFwupdPortReset(void) { iReset = 1; }

/*------------------------------------------------------------------------------
 * A soros vonal: gazda (UART5) <-> kartya (USART6)
 *----------------------------------------------------------------------------*/
static uint8_t ucaH2C[16384]; static uint32_t ulH2CHead, ulH2CTail;
static uint8_t ucaC2H[16384]; static uint32_t ulC2HHead, ulC2HTail;
static int iLostBytes;

static void vPut(uint8_t *q, uint32_t *head, uint32_t *tail, const uint8_t *p, uint32_t n) {
  if (*tail == *head) { *tail = 0; *head = 0; }
  memcpy(&q[*head], p, n); *head += n;
}
static uint32_t ulGet(uint8_t *q, uint32_t *head, uint32_t *tail, uint8_t *p, uint32_t max) {
  uint32_t n = 0;
  while (n < max && *tail < *head) { p[n++] = q[(*tail)++]; }
  return n;
}
/* kartya */
uint32_t ulFwupdSerialPortRead(uint8_t *puc_buf, uint32_t ul_max) {
  if (iStall > 0) { return 0; }
  return ulGet(ucaH2C, &ulH2CHead, &ulH2CTail, puc_buf, ul_max);
}
E_BOOL_T eFwupdSerialPortSend(const uint8_t *puc_data, uint32_t ul_len) {
  if (iCardTx > 0) { return E_BOOL_FALSE; }
  vPut(ucaC2H, &ulC2HHead, &ulC2HTail, puc_data, ul_len);
  iCardTx = (int)(ul_len / 11U) + 1;
  return E_BOOL_TRUE;
}
E_BOOL_T eFwupdSerialPortTxDone(void) { return (iCardTx == 0) ? E_BOOL_TRUE : E_BOOL_FALSE; }
/* gazda */
uint32_t ulFwupdRelayPortRead(uint8_t *puc_buf, uint32_t ul_max) { return ulGet(ucaC2H, &ulC2HHead, &ulC2HTail, puc_buf, ul_max); }
E_BOOL_T eFwupdRelayPortSend(const uint8_t *puc_data, uint32_t ul_len) {
  if (iHostTx > 0) { return E_BOOL_FALSE; }
  /* a kartya szektortorlese alatt erkezo bajtok elvesznek */
  if (iStall > 0) { iLostBytes += (int)ul_len; }
  else { vPut(ucaH2C, &ulH2CHead, &ulH2CTail, puc_data, ul_len); }
  iHostTx = (int)(ul_len / 11U) + 1;
  return E_BOOL_TRUE;
}
E_BOOL_T eFwupdRelayPortTxDone(void) { return (iHostTx == 0) ? E_BOOL_TRUE : E_BOOL_FALSE; }
void vFwupdRelayPortHold(E_BOOL_T e_hold) { iHold = (e_hold == E_BOOL_TRUE); }

/*------------------------------------------------------------------------------
 * Hamis MQTT es szervermodell
 *----------------------------------------------------------------------------*/
static fwupd_mqtt_sub_t *pxaSubs[4];
static int iConnected = 1;
static char caStatusLog[2000][300];
static int iStatusN;
static int iReqs;
static uint32_t ulChunk;
static char caInfo[400];
static uint8_t ucaQueued[fwupdSTORE_SIZE / 32];
static uint32_t ulLastData, ulLastInfo;
static int iDataSent;
static int iPubWhileHold;
static int iServerOff;

void vFwupdMqttPortSubscribe(fwupd_mqtt_sub_t *px_sub) {
  int i;
  for (i = 0; i < 4; i++) { if (pxaSubs[i] == px_sub) { return; } }
  for (i = 0; i < 4; i++) { if (pxaSubs[i] == NULL) { pxaSubs[i] = px_sub; return; } }
  CHECK(!"tobb mint 4 feliratkozas");
}
void vFwupdMqttPortUnsubscribe(fwupd_mqtt_sub_t *px_sub) {
  int i;
  for (i = 0; i < 4; i++) { if (pxaSubs[i] == px_sub) { pxaSubs[i] = NULL; } }
}
E_BOOL_T eFwupdMqttPortIsSubscribed(const fwupd_mqtt_sub_t *px_sub) {
  int i;
  for (i = 0; i < 4; i++) { if (pxaSubs[i] == px_sub) { return E_BOOL_TRUE; } }
  return E_BOOL_FALSE;
}
E_BOOL_T eFwupdMqttPortIsConnected(void) { return iConnected ? E_BOOL_TRUE : E_BOOL_FALSE; }
E_BOOL_T eFwupdMqttPortIsIdle(void) { return E_BOOL_TRUE; }
uint32_t ulFwupdMqttPortRxMax(void) { return 2048; }

static void vServerReq(const char *pc_req) {
  const char *f = strstr(pc_req, "from=");
  const char *m = strstr(pc_req, "miss=");
  uint32_t ul_From, i, b;
  if ((f == NULL) || (m == NULL)) { return; }
  ul_From = (uint32_t)strtoul(f + 5, NULL, 10);
  m += 5;
  for (i = 0; m[2 * i] && m[2 * i + 1]; i++) {
    char h[3] = { m[2 * i], m[2 * i + 1], 0 };
    uint32_t v = (uint32_t)strtoul(h, NULL, 16);
    for (b = 0; b < 8; b++) { if (v & (1U << b)) { ucaQueued[ul_From + 8 * i + b] = 1; } }
  }
}
E_BOOL_T eFwupdMqttPortPublish(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len, uint8_t uc_qos, E_BOOL_T e_retain, fwupd_mqtt_pub_done_t v_done) {
  char ca_M[600];
  (void)uc_qos; (void)e_retain; (void)v_done;
  if (!iConnected) { return E_BOOL_FALSE; }
  if (iHold) { iPubWhileHold++; }
  memcpy(ca_M, puc_data, ul_len); ca_M[ul_len] = 0;
  if (strcmp(pc_topic, fwupdTOPIC_ROOT "/ethwan/192.168.48.71/status") == 0) {
    if (iStatusN < 2000) { strncpy(caStatusLog[iStatusN], ca_M, 299); caStatusLog[iStatusN][299] = 0; iStatusN++; }
  } else if (strcmp(pc_topic, fwupdTOPIC_ROOT "/ethwan/req") == 0) {
    iReqs++; vServerReq(ca_M);
  } else { CHECK(!"ismeretlen topic"); }
  return E_BOOL_TRUE;
}
static void vDeliver(const char *pc_filter, const char *pc_msg) {
  int i;
  for (i = 0; i < 4; i++) {
    if (pxaSubs[i] && strcmp(pxaSubs[i]->pcFilter, pc_filter) == 0) { pxaSubs[i]->vReceive(pc_filter, (const uint8_t *)pc_msg, (uint32_t)strlen(pc_msg)); }
  }
}
static void vB64(const uint8_t *p, uint32_t n, char *out) {
  static const char a[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  uint32_t i, o = 0;
  for (i = 0; i + 2 < n; i += 3) {
    out[o++] = a[p[i] >> 2]; out[o++] = a[((p[i] & 3) << 4) | (p[i + 1] >> 4)];
    out[o++] = a[((p[i + 1] & 15) << 2) | (p[i + 2] >> 6)]; out[o++] = a[p[i + 2] & 63];
  }
  if (n - i == 1) { out[o++] = a[p[i] >> 2]; out[o++] = a[(p[i] & 3) << 4]; out[o++] = '='; out[o++] = '='; }
  else if (n - i == 2) { out[o++] = a[p[i] >> 2]; out[o++] = a[((p[i] & 3) << 4) | (p[i + 1] >> 4)]; out[o++] = a[(p[i + 1] & 15) << 2]; out[o++] = '='; }
  out[o] = 0;
}
static void vHex(const uint8_t *p, uint32_t n, char *out) { uint32_t i; for (i = 0; i < n; i++) { sprintf(out + 2 * i, "%02x", p[i]); } }
/* a szerver egy ms-a: info 60 s-onkent, a sorbol egy darab 150 ms-onkent */
static void vServerTick(void) {
  uint32_t i, n = (ulImgLen + ulChunk - 1) / ulChunk;
  if (!iConnected || iServerOff) { return; }
  if (ulMs - ulLastInfo >= 60000 || ulLastInfo == 0) { ulLastInfo = ulMs; vDeliver(fwupdTOPIC_ROOT "/ethwan/info", caInfo); }
  if (ulMs - ulLastData < 150) { return; }
  for (i = 0; i < n; i++) {
    if (ucaQueued[i]) {
      static char ca_B64[1000], ca_D[1200];
      uint8_t h[22];
      uint32_t ofs = i * ulChunk, l = (ulImgLen - ofs < ulChunk) ? (ulImgLen - ofs) : ulChunk, c;
      char ca_Img[9];
      ucaQueued[i] = 0;
      memcpy(h, ucaImgId, 16);
      h[16] = ofs & 0xff; h[17] = (ofs >> 8) & 0xff; h[18] = (ofs >> 16) & 0xff; h[19] = (ofs >> 24) & 0xff; h[20] = l & 0xff; h[21] = (l >> 8) & 0xff;
      c = ulFwupdCrc32(fwupdCRC_INIT, h, 22); c = ulFwupdCrc32(c, &ucaImg[ofs], l);
      vB64(&ucaImg[ofs], l, ca_B64); vHex(ucaImgId, 4, ca_Img);
      sprintf(ca_D, "p=2 img=%s i=%u crc=%08x d=%s", ca_Img, i, c, ca_B64);
      vDeliver(fwupdTOPIC_ROOT "/ethwan/data", ca_D);
      ulLastData = ulMs; iDataSent++;
      return;
    }
  }
}
static void vSetupImage(uint32_t ul_len, uint32_t ul_chunk) {
  uint32_t i, crc;
  uint8_t sig[64] = { 0 };
  char ca_Id[33], ca_Sig[129];
  ulImgLen = ul_len; ulChunk = ul_chunk;
  for (i = 0; i < ul_len; i++) { ucaImg[i] = (uint8_t)rand(); }
  for (i = 0; i < 16; i++) { ucaImgId[i] = (uint8_t)rand(); }
  crc = ulFwupdCrc32(fwupdCRC_INIT, ucaImg, ul_len);
  memcpy(sig, &crc, 4);
  vHex(ucaImgId, 16, ca_Id); vHex(sig, 64, ca_Sig);
  sprintf(caInfo, "p=2 v=1.4.0 md5=%s len=%u chunk=%u sig=%s", ca_Id, ul_len, ul_chunk, ca_Sig);
}
static int iLogHas(const char *pc) { int i; for (i = 0; i < iStatusN; i++) { if (strstr(caStatusLog[i], pc)) { return 1; } } return 0; }

/*------------------------------------------------------------------------------
 * Egy ms: kartya, gazda, szerver, vonal
 *----------------------------------------------------------------------------*/
static void vTick(void) {
  ulMs++;
  if (iStall > 0) { iStall--; } else { vFwupdTransportTask(); }   /* a kartya all */
  vFwupdRelayTask();
  vServerTick();
  if (iCardTx > 0) { iCardTx--; }
  if (iHostTx > 0) { iHostTx--; }
}

int main(void) {
  uint32_t t;
  srand(11);
  printf("kozvetito + soros szallitas\n");
  CHECK(eFwupdTransportInit() == E_BOOL_TRUE);    /* a kartya */
  CHECK(eFwupdRelayInit() == E_BOOL_TRUE);        /* a gazda */
  memset(ucaStore, 0xff, sizeof ucaStore);
  for (t = 0; t < 16; t++) { ucaOwn[t] = (uint8_t)(t + 1); }

  printf("1. a kartya frissitese a gazdan at: 40000 B, chunk=512\n");
  vSetupImage(40000, 512);
  for (t = 0; t < 600000 && !iReset; t++) { vTick(); }
  CHECK(iReset == 1);
  CHECK(memcmp(ucaStore, ucaImg, ulImgLen) == 0);
  CHECK(iErases == 1);
  CHECK(iEraseNoHold == 0);        /* torles csak tartas alatt */
  CHECK(pxFwupdRelayStat()->ulTimeouts == 0);  /* a valasz kimenete alatt beerkezo kerdes sem vesz el */
  CHECK(iEraseDuringTx == 0);      /* es csendes vonalon */
  CHECK(iPubWhileHold == 0);
  CHECK(iLogHas("st=run"));
  CHECK(iLogHas("hw=MG-UgA4ABdRNTQ3NjQ0"));
  /* az st=erase a tartas alatt kimaradhat: a kovetkezo status felulirja */
  CHECK(iLogHas("st=dl"));
  /* st=verify: itt a hamis ellenorzes azonnali, a kovetkezo kerdesig mar reboot */
  CHECK(!iLogHas("st=reboot"));     /* a reboot alatt tartas: a WAN-kartyan at ugysem menne ki */
  CHECK(strcmp(pcFwupdSerialDeviceId(), "192.168.48.71") == 0);
  printf("  ido=%u ms data=%d req=%d lines=%u timeouts=%u busy=%u lost=%u drop=%u elveszett bajt=%d\n", ulMs, iDataSent, iReqs,
         pxFwupdRelayStat()->ulLines, pxFwupdRelayStat()->ulTimeouts, pxFwupdRelayStat()->ulBusy, pxFwupdRelayStat()->ulLost,
         pxFwupdRelayStat()->ulDataDrop, iLostBytes);

  printf("2. ujraindulas: a kartya noid-ot ad, a gazda id-t es infot kuld, st=run (az uj keppel)\n");
  {
    int i_Before = iStatusN;
    iReset = 0;
    memcpy(ucaOwn, ucaImgId, 16);
    iConnected = 0;                              /* a WAN-kartya ujraindul: az MQTT is megszakad */
    CHECK(eFwupdTransportInit() == E_BOOL_TRUE);
    iStall = 8000;                               /* a bootloader masol */
    {
      int i_HoldInStall = 1;
      for (t = 0; t < 12000; t++) { vTick(); if (iStall > 0 && !iHold) { i_HoldInStall = 0; } if (t == 9000) { iConnected = 1; } }
      CHECK(i_HoldInStall);                      /* a bootloader-masolas alatt tartas */
      CHECK(iHold == 0);                         /* a noid utan vege */
    }
    CHECK(iReset == 0);
    CHECK(iErases == 1);
    CHECK(iStatusN > i_Before);
    CHECK(strstr(caStatusLog[iStatusN - 1], "st=run") != NULL);
    {
      char ca_Id[33]; vHex(ucaImgId, 16, ca_Id);
      CHECK(strstr(caStatusLog[iStatusN - 1], ca_Id) != NULL);
    }
    CHECK(pxFwupdRelayStat()->ulNoId >= 1);
  }

  printf("3. a kartya torles kozben elnemul: elveszett, a tartas megszunik; visszater (noid), folytatja\n");
  {
    memcpy(ucaOwn, ucaImg, 16);                  /* mas kep fut: az info letoltest indit */
    vSetupImage(20000, 512);
    ulLastInfo = 0;
    for (t = 0; t < 20000 && !iHold; t++) { vTick(); }
    CHECK(iHold == 1);
    iStall = 30000;                              /* a kartya all */
    for (t = 0; t < 30000; t++) { vTick(); }
    CHECK(pxFwupdRelayStat()->ulLost >= 1);
    CHECK(iHold == 0);
    CHECK(eFwupdTransportInit() == E_BOOL_TRUE); /* ujraindult */
    for (t = 0; t < 300000 && !iReset; t++) { vTick(); }
    CHECK(iReset == 1);
    CHECK(memcmp(ucaStore, ucaImg, ulImgLen) == 0);
  }

  printf("4. a szerver leall; a kartya 200 s mulva ujraindul: a lejart infot nem kapja meg\n");
  {
    int i_Erases = iErases;
    iReset = 0;
    memcpy(ucaOwn, ucaImgId, 16);                /* a 3. eset kepe fut */
    CHECK(eFwupdTransportInit() == E_BOOL_TRUE);
    for (t = 0; t < 5000; t++) { vTick(); }
    vSetupImage(20000, 512);                     /* uj kep a szerveren */
    ulLastInfo = 0;
    vTick();                                     /* egy info megy ki... */
    iServerOff = 1;                              /* ...aztan a szerver leall */
    for (t = 0; t < 3000 && !iHold; t++) { vTick(); }
    for (t = 0; t < 120000 && iHold; t++) { vTick(); }   /* a megkezdett letoltes */
    for (t = 0; t < 200000; t++) { vTick(); }
    iReset = 0;
    i_Erases = iErases;
    CHECK(eFwupdTransportInit() == E_BOOL_TRUE); /* a kartya ujraindul */
    for (t = 0; t < 20000; t++) { vTick(); }
    CHECK(iErases == i_Erases);                  /* nem kezdett torlest */
    CHECK(iHold == 0);
    iServerOff = 0;
  }

  printf("%s (%d hiba)\n", iFails ? "HIBA" : "OK", iFails);
  return iFails ? 1 : 0;
}
