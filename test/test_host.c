/*------------------------------------------------------------------------------
 * Gazdagepes proba: a mag (src/core) es az MQTT-szallitas (src/transport/mqtt) egy hamis
 * portolasi reteggel, hamis MQTT-vel es egy kis szervermodellel (protokoll
 * 2. valtozat, docs/protokoll.md). Futtatas: bash test/run.sh
 *----------------------------------------------------------------------------*/
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "fwupd_core.h"
#include "fwupd_port.h"
#include "fwupd_util.h"
#include "fwupd_mqtt.h"
#include "fwupd_transport.h"
#include "fwupd_mqtt_port.h"

static int iFails;
#define CHECK(c) do { if (!(c)) { printf("  HIBA %s:%d: %s\n", __FILE__, __LINE__, #c); iFails++; } } while (0)

/*------------------------------------------------------------------------------
 * Hamis port
 *----------------------------------------------------------------------------*/
static uint8_t ucaStore[fwupdSTORE_SIZE];
static uint8_t ucaImg[fwupdSTORE_SIZE + 16];
static uint32_t ulImgLen;
static uint8_t ucaImgId[16];
static uint8_t ucaOwn[16];
static uint32_t ulMs;
static int iReset;
static int iEraseCalls;
static int iErases;
static int iStale;          /* eFwupdPortStoreStale() */
static int iInvalidates;    /* eFwupdPortInvalidateStore() (fwupdSTALE_INVALIDATE) */
static int iInvCalls;
static int iWriteBusy;
static uint8_t ucaSigWant[64];
static uint32_t ulSigCrc;

E_FWUPD_RES_T eFwupdPortErase(void) {
  if (++iEraseCalls < 3) { return E_FWUPD_RES_BUSY; }
  iEraseCalls = 0;
  memset(ucaStore, 0xff, sizeof ucaStore);
  iErases++;
  return E_FWUPD_RES_OK;
}
E_FWUPD_RES_T eFwupdPortWrite(uint32_t ul_ofs, const uint8_t* puc_data, uint32_t ul_len) {
  uint32_t ul_I;
  if (iWriteBusy == 0) { iWriteBusy = 1; return E_FWUPD_RES_BUSY; }
  iWriteBusy = 0;
  for (ul_I = 0; ul_I < ul_len; ul_I++) {
    if (ucaStore[ul_ofs + ul_I] != 0xff) { return E_FWUPD_RES_ERR; }
    ucaStore[ul_ofs + ul_I] = puc_data[ul_I];
  }
  return E_FWUPD_RES_OK;
}
void vFwupdPortRead(uint32_t ul_ofs, uint8_t* puc_data, uint32_t ul_len) { memcpy(puc_data, &ucaStore[ul_ofs], ul_len); }
E_FWUPD_RES_T eFwupdPortCheckId(const uint8_t* puc_id, uint32_t ul_len) {
  return ((ul_len == ulImgLen) && (memcmp(puc_id, ucaImgId, 16) == 0) && (memcmp(ucaStore, ucaImg, ul_len) == 0)) ? E_FWUPD_RES_OK : E_FWUPD_RES_ERR;
}
E_BOOL_T eFwupdPortOwnId(uint8_t* puc_id) { memcpy(puc_id, ucaOwn, 16); return E_BOOL_TRUE; }
E_BOOL_T eFwupdPortStoreStale(void) { return iStale ? E_BOOL_TRUE : E_BOOL_FALSE; }
/* a tar elso 1 KB-ja (mysc: az elso szektor) */
E_FWUPD_RES_T eFwupdPortInvalidateStore(void) {
  if (++iInvCalls < 3) { return E_FWUPD_RES_BUSY; }
  iInvCalls = 0;
  memset(ucaStore, 0xff, 1024);
  iInvalidates++;
  return E_FWUPD_RES_OK;
}
const char* pcFwupdPortVersion(void) { return "0.0.1"; }
/* hamis alairas: a kep CRC-je az elso 4 bajtban, a tobbi nulla */
void vFwupdPortSigStart(const uint8_t* puc_sig) { memcpy(ucaSigWant, puc_sig, 64); ulSigCrc = fwupdCRC_INIT; }
void vFwupdPortSigAdd(const uint8_t* puc_data, uint32_t ul_len) { ulSigCrc = ulFwupdCrc32(ulSigCrc, puc_data, ul_len); }
E_BOOL_T eFwupdPortSigFinish(void) {
  uint8_t uca_S[64] = { 0 };
  memcpy(uca_S, &ulSigCrc, 4);
  return (memcmp(uca_S, ucaSigWant, 64) == 0) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
uint32_t ulFwupdPortMs(void) { return ulMs; }
void vFwupdPortReset(void) { iReset = 1; }

/*------------------------------------------------------------------------------
 * Hamis MQTT
 *----------------------------------------------------------------------------*/
const char* pcTestDevId = "10.0.0.5";
const char* pcTestHwId = "MG-FgA8AANRNTIxODMy";
static fwupd_mqtt_sub_t* pxaSubs[4];
static fwupd_mqtt_pub_done_t vPendingDone;
static char caLastStatusTopic[100];
static int iPendingDone;
static char caStatusLog[4000][200];
static int iStatusN;
static char caLastReq[400];
static int iReqNew;
static int iReqs;
static int iSubAdds;
static int iSubRemoves;

void vFwupdMqttPortSubscribe(fwupd_mqtt_sub_t* px_sub) {
  int i;
  for (i = 0; i < 4; i++) { if (pxaSubs[i] == px_sub) { return; } }
  for (i = 0; i < 4; i++) { if (pxaSubs[i] == NULL) { pxaSubs[i] = px_sub; iSubAdds++; return; } }
}
void vFwupdMqttPortUnsubscribe(fwupd_mqtt_sub_t* px_sub) {
  int i;
  for (i = 0; i < 4; i++) { if (pxaSubs[i] == px_sub) { pxaSubs[i] = NULL; iSubRemoves++; } }
}
E_BOOL_T eFwupdMqttPortPublish(const char* pc_topic, const uint8_t* puc_data, uint32_t ul_len, uint8_t uc_qos, E_BOOL_T e_retain, fwupd_mqtt_pub_done_t v_done) {
  (void)uc_qos; (void)e_retain;
  if (iPendingDone) { return E_BOOL_FALSE; }
  if (strstr(pc_topic, "/status")) {
    snprintf(caLastStatusTopic, sizeof caLastStatusTopic, "%s", pc_topic);
    if (iStatusN < 4000) { memcpy(caStatusLog[iStatusN], puc_data, ul_len); caStatusLog[iStatusN][ul_len] = 0; iStatusN++; }
  } else if (strcmp(pc_topic, fwupdTOPIC_ROOT "/test/req") == 0) {
    memcpy(caLastReq, puc_data, ul_len); caLastReq[ul_len] = 0; iReqNew = 1; iReqs++;
  }
  vPendingDone = v_done;
  iPendingDone = 1;
  return E_BOOL_TRUE;
}
E_BOOL_T eFwupdMqttPortIsSubscribed(const fwupd_mqtt_sub_t* px_sub) {
  int i;
  for (i = 0; i < 4; i++) { if (pxaSubs[i] == px_sub) { return E_BOOL_TRUE; } }
  return E_BOOL_FALSE;
}
E_BOOL_T eFwupdMqttPortIsConnected(void) { return E_BOOL_TRUE; }
E_BOOL_T eFwupdMqttPortIsIdle(void) { return E_BOOL_TRUE; }
uint32_t ulFwupdMqttPortRxMax(void) { return 2048; }

static int iDeliver(const char* pc_topic, const char* pc_msg) {
  int i;
  for (i = 0; i < 4; i++) {
    if (pxaSubs[i] && (strcmp(pxaSubs[i]->pcFilter, pc_topic) == 0)) {
      pxaSubs[i]->vReceive(pc_topic, (const uint8_t*)pc_msg, (uint32_t)strlen(pc_msg));
      return 1;
    }
  }
  return 0;
}

/*------------------------------------------------------------------------------
 * Szervermodell
 *----------------------------------------------------------------------------*/
static uint32_t ulSrvChunk;
static uint8_t ucaSrvSig[64];
static int iSrvHasSig;
static uint8_t ucaPending[8192];  /* kuldendo darabok */
static uint32_t ulSendPos;
static int iDropPct;
static int iCorruptPct;
static int iSilent;               /* a szerver nem kuld darabot */

static void vHex(char* pc_out, const uint8_t* puc, uint32_t n) {
  uint32_t i;
  for (i = 0; i < n; i++) { sprintf(pc_out + (2 * i), "%02x", puc[i]); }
}
static void vB64(char* pc_out, const uint8_t* puc, uint32_t n) {
  static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  uint32_t i, o = 0;
  for (i = 0; i < n; i += 3) {
    uint32_t v = (uint32_t)puc[i] << 16;
    if (i + 1 < n) { v |= (uint32_t)puc[i + 1] << 8; }
    if (i + 2 < n) { v |= puc[i + 2]; }
    pc_out[o++] = t[(v >> 18) & 63];
    pc_out[o++] = t[(v >> 12) & 63];
    pc_out[o++] = (i + 1 < n) ? t[(v >> 6) & 63] : '=';
    pc_out[o++] = (i + 2 < n) ? t[v & 63] : '=';
  }
  pc_out[o] = 0;
}
static const char* pcSrvVer = "1.2.3";
static void vSrvInfo(void) {
  char ca_Msg[400], ca_Id[33], ca_Sig[129];
  vHex(ca_Id, ucaImgId, 16);
  vHex(ca_Sig, ucaSrvSig, 64);
  if (iSrvHasSig) { sprintf(ca_Msg, "p=2 v=%s md5=%s len=%u chunk=%u sig=%s", pcSrvVer, ca_Id, ulImgLen, ulSrvChunk, ca_Sig); }
  else { sprintf(ca_Msg, "p=2 v=%s md5=%s len=%u chunk=%u", pcSrvVer, ca_Id, ulImgLen, ulSrvChunk); }
  iDeliver(fwupdTOPIC_ROOT "/test/info", ca_Msg);
}
static void vSrvReq(void) {
  char ca_Id[33], ca_Want[200];
  const char* pc_M;
  uint32_t ul_From, ul_I, ul_N;
  iReqNew = 0;
  vHex(ca_Id, ucaImgId, 16);
  sprintf(ca_Want, "p=2 id=10.0.0.5 md5=%s chunk=%u from=", ca_Id, ulSrvChunk);
  CHECK(strncmp(caLastReq, ca_Want, strlen(ca_Want)) == 0);
  ul_From = (uint32_t)strtoul(caLastReq + strlen(ca_Want), NULL, 10);
  pc_M = strstr(caLastReq, " miss=");
  CHECK(pc_M != NULL);
  if (!pc_M) { return; }
  pc_M += 6;
  ul_N = (uint32_t)strlen(pc_M) / 2;
  CHECK((ul_N >= 1) && (ul_N <= fwupdWIN_BYTES));
  for (ul_I = 0; ul_I < ul_N * 8; ul_I++) {
    unsigned v;
    sscanf(pc_M + 2 * (ul_I / 8), "%2x", &v);
    if ((v >> (ul_I % 8)) & 1U) {
      uint32_t idx = ul_From + ul_I;
      CHECK(idx * ulSrvChunk < ulImgLen);
      if (idx < 8192) { ucaPending[idx] = 1; }
    }
  }
}
static void vSrvSendOne(void) {
  uint32_t ul_N = (ulImgLen + ulSrvChunk - 1) / ulSrvChunk, k, idx = 0, len, crc;
  uint8_t uca_Hdr[22], uca_D[1024];
  char ca_Msg[1600], ca_B[1400], ca_Img[9];
  if (iSilent) { return; }
  for (k = 0; k < ul_N; k++) {
    idx = (ulSendPos + k) % ul_N;
    if (ucaPending[idx]) { break; }
  }
  if (k == ul_N) { return; }
  ucaPending[idx] = 0;
  ulSendPos = idx + 1;
  if ((rand() % 100) < iDropPct) { return; }
  len = ((idx + 1) * ulSrvChunk <= ulImgLen) ? ulSrvChunk : (ulImgLen - idx * ulSrvChunk);
  memcpy(uca_D, &ucaImg[idx * ulSrvChunk], len);
  memcpy(uca_Hdr, ucaImgId, 16);
  uca_Hdr[16] = (uint8_t)(idx * ulSrvChunk); uca_Hdr[17] = (uint8_t)((idx * ulSrvChunk) >> 8);
  uca_Hdr[18] = (uint8_t)((idx * ulSrvChunk) >> 16); uca_Hdr[19] = (uint8_t)((idx * ulSrvChunk) >> 24);
  uca_Hdr[20] = (uint8_t)len; uca_Hdr[21] = (uint8_t)(len >> 8);
  crc = ulFwupdCrc32(fwupdCRC_INIT, uca_Hdr, 22);
  crc = ulFwupdCrc32(crc, uca_D, len);
  if ((rand() % 100) < iCorruptPct) { uca_D[rand() % len] ^= 0x10; }
  vB64(ca_B, uca_D, len);
  vHex(ca_Img, ucaImgId, 4);
  sprintf(ca_Msg, "p=2 img=%s i=%u crc=%08x d=%s", ca_Img, idx, crc, ca_B);
  iDeliver(fwupdTOPIC_ROOT "/test/data", ca_Msg);
}

/*------------------------------------------------------------------------------
 * Futtatas
 *----------------------------------------------------------------------------*/
static void vNewImage(uint32_t ul_len, uint32_t ul_chunk, int i_goodSig) {
  uint32_t i, crc;
  ulImgLen = ul_len;
  ulSrvChunk = ul_chunk;
  for (i = 0; i < ul_len; i++) { ucaImg[i] = (uint8_t)rand(); }
  for (i = 0; i < 16; i++) { ucaImgId[i] = (uint8_t)rand(); }
  crc = ulFwupdCrc32(fwupdCRC_INIT, ucaImg, ul_len);
  memset(ucaSrvSig, 0, 64);
  memcpy(ucaSrvSig, &crc, 4);
  if (!i_goodSig) { ucaSrvSig[0] ^= 1; }
  iSrvHasSig = 1;
  memset(ucaPending, 0, sizeof ucaPending);
  ulSendPos = 0;
}
static void vReinit(void) {
  memset(pxaSubs, 0, sizeof pxaSubs);
  iPendingDone = 0; iStatusN = 0; iReqNew = 0; iReqs = 0; iReset = 0; iErases = 0;
  iStale = 0; iInvalidates = 0;
  iSubAdds = 0; iSubRemoves = 0; iDropPct = 0; iCorruptPct = 0; iSilent = 0;
  memset(ucaStore, 0xff, sizeof ucaStore);
  CHECK(eFwupdTransportInit() == E_BOOL_TRUE);
}
/* ul_ms ideig fut (10 ms-os lepes); az info 60 s-onkent */
static void vRun(uint32_t ul_ms) {
  uint32_t t;
  for (t = 0; (t < ul_ms) && !iReset; t += 10) {
    ulMs += 10;
    if (iPendingDone) { iPendingDone = 0; if (vPendingDone) { vPendingDone(0); } }
    if (iReqNew) { vSrvReq(); }
    if ((ulMs % 30) == 0) { vSrvSendOne(); }  /* a szerver utemezese: 30 ms-onkent egy darab */
    if ((ulMs % 60000) == 0) { vSrvInfo(); }
    vFwupdTransportTask();
  }
}
static int iHasStatus(const char* pc_s) {
  int i;
  for (i = 0; i < iStatusN; i++) { if (strstr(caStatusLog[i], pc_s)) { return 1; } }
  return 0;
}

int main(void) {
  uint8_t uca_Out[16];
  uint32_t ul_Len = 0;
  srand(12345);
  memset(ucaOwn, 0x11, 16);

  printf("egysegek\n");
  CHECK(ulFwupdCrc32(fwupdCRC_INIT, (const uint8_t*)"123456789", 9) == 0x0376E6E7UL);
  CHECK(eFwupdBase64Decode("TWFu", 4, uca_Out, 16, &ul_Len) == E_BOOL_TRUE && ul_Len == 3 && memcmp(uca_Out, "Man", 3) == 0);
  CHECK(eFwupdBase64Decode("TWE=", 4, uca_Out, 16, &ul_Len) == E_BOOL_TRUE && ul_Len == 2 && memcmp(uca_Out, "Ma", 2) == 0);
  CHECK(eFwupdBase64Decode("TQ==", 4, uca_Out, 16, &ul_Len) == E_BOOL_TRUE && ul_Len == 1 && uca_Out[0] == 'M');
  CHECK(eFwupdBase64Decode("TQ=a", 4, uca_Out, 16, &ul_Len) == E_BOOL_FALSE);
  CHECK(eFwupdBase64Decode("T=Q=", 4, uca_Out, 16, &ul_Len) == E_BOOL_FALSE);
  CHECK(eFwupdBase64Decode("TWF", 3, uca_Out, 16, &ul_Len) == E_BOOL_FALSE);

  printf("1. letoltes, chunk=32, 40000 B, 10%% vesztes (tobb ablak)\n");
  vReinit();
  vNewImage(40000, 32, 1);
  vRun(100); vSrvInfo();
  iDropPct = 10;
  vRun(600000);
  CHECK(iReset == 1);
  CHECK(memcmp(ucaStore, ucaImg, 40000) == 0);
  CHECK(iHasStatus("p=2 st=run hw=MG-FgA8AANRNTIxODMy v=0.0.1 md5=1111"));
  CHECK(iHasStatus("p=2 st=dl hw=MG-FgA8AANRNTIxODMy md5="));
  CHECK(strcmp(caLastStatusTopic, fwupdTOPIC_ROOT "/test/10.0.0.5/status") == 0);
  CHECK(iHasStatus("st=erase") && iHasStatus("st=dl") && iHasStatus("st=verify") && iHasStatus("st=reboot"));
  printf("  req=%d ido=%u ms\n", iReqs, ulMs);

  printf("2. chunk=1024, a teljes tar, 5%% hibas darab\n");
  vReinit();
  vNewImage(fwupdSTORE_SIZE, 1024, 1);
  vSrvInfo();
  iCorruptPct = 5;
  vRun(600000);
  CHECK(iReset == 1);
  CHECK(memcmp(ucaStore, ucaImg, fwupdSTORE_SIZE) == 0);
  CHECK(pxFwupdMqttStat()->ulCrcErr > 0);

  printf("3. alairas nelkul: bad why=sig, nincs letoltes\n");
  vReinit();
  vNewImage(1000, 256, 1);
  iSrvHasSig = 0;
  vSrvInfo(); vRun(1000);
  CHECK(iHasStatus("st=bad") && iHasStatus("why=sig"));
  CHECK(iErases == 0 && iSubAdds == 1);

  printf("4. rossz alairas: bad why=sig, a tar torolve, ujra bejelentve tiltott\n");
  vReinit();
  vNewImage(3000, 128, 0);
  vSrvInfo(); vRun(60000);
  CHECK(iReset == 0);
  CHECK(iHasStatus("st=bad") && iHasStatus("why=sig"));
  CHECK(iErases == 2);
  CHECK(ucaStore[0] == 0xff && ucaStore[2999] == 0xff);
  iStatusN = 0;
  vSrvInfo(); vRun(1000);
  CHECK(!iHasStatus("st=erase"));

  printf("5. megszakadas (60 s darab nelkul), folytatas torles nelkul\n");
  vReinit();
  vNewImage(20000, 64, 1);
  vSrvInfo(); vRun(500);
  iSilent = 1;
  vRun(59000);           /* az info 60 s-onkent jon: itt meg nem */
  CHECK(eFwupdCoreState() == E_FWUPD_ST_DL);
  vRun(10000);
  CHECK(eFwupdCoreState() == E_FWUPD_ST_IDLE);
  CHECK(strcmp(pcFwupdCoreWhy(), "noprog") == 0);
  CHECK(ulFwupdCoreGotChunks() > 0);
  iSilent = 0; iStatusN = 0;
  vSrvInfo(); vRun(300000);
  CHECK(iReset == 1);
  CHECK(!iHasStatus("st=erase"));
  CHECK(iErases == 1);
  CHECK(memcmp(ucaStore, ucaImg, 20000) == 0);

  printf("6. a futo program: st=run, rossz len es chunk\n");
  vReinit();
  vNewImage(1000, 256, 1);
  memcpy(ucaImgId, ucaOwn, 16);
  vRun(100); iStatusN = 0;
  vSrvInfo(); vRun(100);
  CHECK(!iHasStatus("st=erase"));
  vNewImage(1000, 16, 1); vSrvInfo(); vRun(100);
  CHECK(iHasStatus("why=chunk"));
  vNewImage(fwupdSTORE_SIZE + 1, 256, 1); vSrvInfo(); vRun(100);
  CHECK(iHasStatus("why=len"));
  vNewImage(1000, 2048, 1); vSrvInfo(); vRun(100);
  CHECK(iHasStatus("why=chunk"));

  printf("7. mas kep darabja, hibas uzenetek\n");
  vReinit();
  vNewImage(5000, 512, 1);
  vSrvInfo(); vRun(200);
  CHECK(eFwupdCoreState() == E_FWUPD_ST_DL);
  iDeliver(fwupdTOPIC_ROOT "/test/data", "p=2 img=00000000 i=0 crc=00000000 d=AAAA");
  iDeliver(fwupdTOPIC_ROOT "/test/data", "p=1 img=00000000 i=0 crc=00000000 d=AAAA");
  iDeliver(fwupdTOPIC_ROOT "/test/data", "p=2 img=00000000 i=0 crc=00000000 d=AAAA ");
  iDeliver(fwupdTOPIC_ROOT "/test/info", "p=2 v=1 md5=zz len=1 chunk=32");
  CHECK(pxFwupdMqttStat()->ulOther >= 1);
  vRun(300000);
  CHECK(pxFwupdMqttStat()->ulInfoErr >= 1);
  CHECK(iReset == 1);

  printf("8. azonositok nelkul nincs status es req; utana potolja\n");
  pcTestDevId = "";
  vReinit();
  vNewImage(2000, 256, 1);
  vRun(1000);
  CHECK(iStatusN == 0);
  vSrvInfo(); vRun(2000);
  CHECK(iStatusN == 0 && iReqs == 0);
  pcTestDevId = "10.0.0.5";
  pcTestHwId = "MG/rossz";
  vRun(1000);
  CHECK(iStatusN == 0 && iReqs == 0);
  pcTestHwId = "MG-FgA8AANRNTIxODMy";
  vRun(60000);
  CHECK(iReqs > 0);
  CHECK(strcmp(caLastStatusTopic, fwupdTOPIC_ROOT "/test/10.0.0.5/status") == 0);
  vRun(300000);
  CHECK(iReset == 1);

  CHECK(pxFwupdMqttStat()->ulTrunc == 0);
  printf("9. verzio: 47 karakter elfogadva, 48 elvetve (infoerr=/v)\n");
  {
    char ca_T[1200];
    fwupd_txt_t x_T;
    uint32_t ul_Err;
    vReinit();
    vNewImage(5000, 512, 1);
    pcSrvVer = "1.3.2-dev.5+gd3f182a.dirty.0123456789abcdefghijk";  /* 48 */
    ul_Err = pxFwupdMqttStat()->ulInfoErr;
    vSrvInfo(); vRun(200);
    CHECK(pxFwupdMqttStat()->ulInfoErr >= ul_Err + 1U);
    CHECK(eFwupdCoreState() == E_FWUPD_ST_IDLE);
    vFwupdTxtInit(&x_T, ca_T, sizeof ca_T);
    vFwupdTransportStatusText(&x_T);
    CHECK(strstr(ca_T, "/v ") != NULL);
    pcSrvVer = "1.3.2-dev.5+gd3f182a.dirty.0123456789abcdefghij";   /* 47 */
    vSrvInfo(); vRun(200);
    CHECK(eFwupdCoreState() == E_FWUPD_ST_DL);
    CHECK(strcmp(pcFwupdCoreTargetVer(), pcSrvVer) == 0);
    pcSrvVer = "1.2.3";
  }

  printf("10. indulas elavult tarral: teljes torles, fwupdSTALE_INVALIDATE-tel csak a tar eleje (D-011)\n");
  vReinit();
  memset(ucaStore, 0x5a, sizeof ucaStore);
  iStale = 1;
  CHECK(eFwupdTransportInit() == E_BOOL_TRUE);
  vRun(1000);
  iStale = 0;
  CHECK(eFwupdCoreState() == E_FWUPD_ST_IDLE);
#ifdef fwupdSTALE_INVALIDATE
  CHECK(iInvalidates == 1 && iErases == 0);
  CHECK(ucaStore[0] == 0xff && ucaStore[1023] == 0xff && ucaStore[1024] == 0x5a);
#else
  CHECK(iInvalidates == 0 && iErases == 1);
  CHECK(ucaStore[0] == 0xff && ucaStore[fwupdSTORE_SIZE - 1] == 0xff);
#endif
  /* egy letoltes utana az egesz tarat torli */
  iErases = 0; iStatusN = 0;
  vNewImage(3000, 256, 1);
  vSrvInfo(); vRun(300000);
  CHECK(iReset == 1 && iErases == 1);
  CHECK(memcmp(ucaStore, ucaImg, 3000) == 0 && ucaStore[fwupdSTORE_SIZE - 1] == 0xff);

  printf("%s (%d hiba)\n", (iFails == 0) ? "OK" : "HIBAS", iFails);
  return (iFails == 0) ? 0 : 1;
}
