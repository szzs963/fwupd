/*------------------------------------------------------------------------------
 * Gazdagepes proba: az UDP-szallitas (src/transport/udp, D-008) az eszkoz
 * oldalan, a mag es a v2-menet felett, hamis portolasi reteggel, hamis UDP-
 * porttal es szervermodellel (poll, info, req, data; minden datagram ketszer
 * erkezik, mint a PRP-s LAN-kartyan; veszteseg). Futtatas: bash test/run.sh
 *----------------------------------------------------------------------------*/
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "fwupd_core.h"
#include "fwupd_port.h"
#include "fwupd_util.h"
#include "fwupd_v2.h"
#include "fwupd_transport.h"
#include "fwupd_udp.h"
#include "fwupd_udp_port.h"

static int iFails;
#define CHECK(c) do { if (!(c)) { printf("  HIBA %s:%d: %s\n", __FILE__, __LINE__, #c); iFails++; } } while (0)

/*------------------------------------------------------------------------------
 * Hamis platformport
 *----------------------------------------------------------------------------*/
static uint8_t ucaStore[fwupdSTORE_SIZE];
static uint8_t ucaImg[fwupdSTORE_SIZE];
static uint32_t ulImgLen;
static uint8_t ucaImgId[16];
static uint8_t ucaOwn[16];
static uint32_t ulMs;
static int iReset;
static int iEraseCalls;
static int iErases;
static int iEraseUnquiet;          /* torlesi lepes csendes jelzes nelkul */
static int iErasing;               /* az IsIdle igazat adott, a lepes johet */
static int iWriteBusy;
static uint8_t ucaSigWant[64];
static uint32_t ulSigCrc;

E_FWUPD_RES_T eFwupdPortErase(void) {
  if (iErasing == 0) { iEraseUnquiet++; }
  iErasing = 0;
  /* harom lepes (szektor) */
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
static int iStale;
E_BOOL_T eFwupdPortStoreStale(void) { return iStale ? E_BOOL_TRUE : E_BOOL_FALSE; }
const char *pcFwupdPortVersion(void) { return "1.3.0"; }
/* hamis alairas: a kep CRC-je az elso 4 bajtban, a tobbi nulla */
void vFwupdPortSigStart(const uint8_t *puc_sig) { memcpy(ucaSigWant, puc_sig, 64); ulSigCrc = fwupdCRC_INIT; }
void vFwupdPortSigAdd(const uint8_t *puc_data, uint32_t ul_len) { ulSigCrc = ulFwupdCrc32(ulSigCrc, puc_data, ul_len); }
E_BOOL_T eFwupdPortSigFinish(void) {
  uint8_t uca_S[64] = { 0 };
  memcpy(uca_S, &ulSigCrc, 4);
  return (memcmp(uca_S, ucaSigWant, 64) == 0) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
uint32_t ulFwupdPortMs(void) { return ulMs; }
void vFwupdPortReset(void) { iReset = 1; }

const char *pcTestDevId = "192.168.48.71";
const char *pcTestHwId = "MG-UgA4ABdRNTQ3NjQ0";

/*------------------------------------------------------------------------------
 * Hamis UDP-port
 *----------------------------------------------------------------------------*/
static int iReady = 1;
static uint32_t ulRxMax = 1472;
static int iIdleEvery = 7;        /* az IsIdle ennyiedik hivasra ad igazat */
static int iIdleCalls;
static int iStepDone;
static int iMaxDgram;             /* a leghosszabb datagram a szervertol */
static int iDropStatus;           /* a kovetkezo status elveszik, a kuldes megis sikeres (ARP) */
#define NQ 4096
static char *pcaToSrv[NQ];
static int iToSrvN;

E_BOOL_T eFwupdUdpPortSend(const uint8_t *puc_data, uint32_t ul_len) {
  char *p;
  if (!iReady || (iToSrvN >= NQ)) { return E_BOOL_FALSE; }
  CHECK(ul_len <= 1472U);
  if (iDropStatus && (ul_len > 11U) && (memcmp(puc_data, "FWU status ", 11) == 0)) { iDropStatus = 0; return E_BOOL_TRUE; }
  p = malloc(ul_len + 1); memcpy(p, puc_data, ul_len); p[ul_len] = 0;
  pcaToSrv[iToSrvN++] = p;
  return E_BOOL_TRUE;
}
E_BOOL_T eFwupdUdpPortIsReady(void) { return iReady ? E_BOOL_TRUE : E_BOOL_FALSE; }
E_BOOL_T eFwupdUdpPortIsIdle(void) {
  if (++iIdleCalls % iIdleEvery) { return E_BOOL_FALSE; }
  iErasing = 1;
  return E_BOOL_TRUE;
}
uint32_t ulFwupdUdpPortRxMax(void) { return ulRxMax; }
void vFwupdUdpPortEraseStepDone(void) { iStepDone++; }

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


/*------------------------------------------------------------------------------
 * Szervermodell
 *----------------------------------------------------------------------------*/
static uint32_t ulChunk;
static char caInfo[400];
static int iHaveImage;
static uint8_t ucaQueued[fwupdSTORE_SIZE / 32];
static int iLossPermille;
static char caLog[2000][300];
static int iLogN;
static int iPolls, iReqs, iDataSent;
static char caFrom[64];           /* <tipus>/<id> az utolso kerdesbol */

/* a kartyanak: ketszer (PRP), mindket peldany kulon veszhet */
static void vToDev(const char *pc) {
  int k;
  if ((int)strlen(pc) > iMaxDgram) { iMaxDgram = (int)strlen(pc); }
  for (k = 0; k < 2; k++) {
    if ((rand() % 1000) < iLossPermille) { continue; }
    vFwupdUdpReceive((const uint8_t *)pc, (uint32_t)strlen(pc));
  }
}
static void vMakeData(uint32_t ul_i, char *out) {
  static char ca_B64[1400];
  uint8_t uca_H[22];
  uint32_t ul_Ofs = ul_i * ulChunk;
  uint32_t ul_L = (ulImgLen - ul_Ofs < ulChunk) ? (ulImgLen - ul_Ofs) : ulChunk;
  uint32_t c;
  char ca_Img[9];
  memcpy(uca_H, ucaImgId, 16);
  uca_H[16] = ul_Ofs & 0xff; uca_H[17] = (ul_Ofs >> 8) & 0xff; uca_H[18] = (ul_Ofs >> 16) & 0xff; uca_H[19] = (ul_Ofs >> 24) & 0xff;
  uca_H[20] = ul_L & 0xff; uca_H[21] = (ul_L >> 8) & 0xff;
  c = ulFwupdCrc32(fwupdCRC_INIT, uca_H, 22);
  c = ulFwupdCrc32(c, &ucaImg[ul_Ofs], ul_L);
  vB64(&ucaImg[ul_Ofs], ul_L, ca_B64);
  vHex(ucaImgId, 4, ca_Img);
  sprintf(out, "FWU data %s p=2 img=%s i=%u crc=%08x d=%s", caFrom, ca_Img, ul_i, c, ca_B64);
}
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
static int iNextQueued(void) {
  uint32_t i, n = (ulImgLen + ulChunk - 1) / ulChunk;
  for (i = 0; i < n; i++) { if (ucaQueued[i]) { return (int)i; } }
  return -1;
}
/* a kartya datagramjai (a felado cimere valaszol) */
static void vServerRx(char *pc) {
  char ca_Kind[16];
  char ca_Out[1600];
  int n = 0;
  if (iLogN < 2000) { strncpy(caLog[iLogN], pc, 299); caLog[iLogN][299] = 0; iLogN++; }
  CHECK(strncmp(pc, "FWU ", 4) == 0);
  if (sscanf(pc + 4, "%15s %63s%n", ca_Kind, caFrom, &n) < 2) { CHECK(!"keret"); return; }
  CHECK(strncmp(caFrom, "ethlan/", 7) == 0);
  if (strcmp(ca_Kind, "poll") == 0) {
    iPolls++;
    if (iHaveImage) { sprintf(ca_Out, "FWU info %s %s", caFrom, caInfo); vToDev(ca_Out); }
  }
  else if (strcmp(ca_Kind, "req") == 0) { iReqs++; vServerReq(pc); }
  else if (strcmp(ca_Kind, "status") == 0) { ; }
  else { CHECK(!"fajta"); }
}
/* a szerver egy ms-a: a kartya datagramjai, majd egy darab */
static void vServerTick(void) {
  int i;
  static char ca_D[1600];
  for (i = 0; i < iToSrvN; i++) { vServerRx(pcaToSrv[i]); free(pcaToSrv[i]); }
  iToSrvN = 0;
  i = iNextQueued();
  if (i >= 0) { ucaQueued[i] = 0; vMakeData((uint32_t)i, ca_D); vToDev(ca_D); iDataSent++; }
}

static int iLogHas(const char *pc) { int i; for (i = 0; i < iLogN; i++) { if (strstr(caLog[i], pc)) { return 1; } } return 0; }

static void vSetupImage(uint32_t ul_len, uint32_t ul_chunk) {
  uint32_t i, crc;
  uint8_t sig[64] = { 0 };
  char ca_Id[33], ca_Sig[129];
  ulImgLen = ul_len; ulChunk = ul_chunk;
  for (i = 0; i < ul_len; i++) { ucaImg[i] = (uint8_t)rand(); }
  for (i = 0; i < 16; i++) { ucaImgId[i] = (uint8_t)rand(); ucaOwn[i] = (uint8_t)(i + 1); }
  crc = ulFwupdCrc32(fwupdCRC_INIT, ucaImg, ul_len);
  memcpy(sig, &crc, 4);
  vHex(ucaImgId, 16, ca_Id); vHex(sig, 64, ca_Sig);
  sprintf(caInfo, "p=2 v=1.8.0 md5=%s len=%u chunk=%u sig=%s", ca_Id, ul_len, ul_chunk, ca_Sig);
  iHaveImage = 1;
}

static void vReset(void) {
  int i;
  /* az elozo resz el nem kuldott datagramjai */
  for (i = 0; i < iToSrvN; i++) { free(pcaToSrv[i]); }
  iToSrvN = 0;
  memset(ucaQueued, 0, sizeof ucaQueued);
  iLogN = 0; iPolls = iReqs = iDataSent = 0;
  iReset = 0; iErases = 0; iEraseUnquiet = 0; iErasing = 0; iStepDone = 0; iIdleCalls = 0; iMaxDgram = 0;
  iReady = 1; ulRxMax = 1472;
  memset(ucaStore, 0xff, sizeof ucaStore);
  CHECK(eFwupdTransportInit() == E_BOOL_TRUE);
}

static void vRun(uint32_t ul_maxMs) {
  uint32_t t;
  for (t = 0; (t < ul_maxMs) && !iReset; t++) {
    ulMs++;
    vFwupdTransportTask();
    vServerTick();
  }
}

int main(void) {
  srand(11);
  printf("UDP-szallitas\n");

  printf("1. poll, info, torles csendre varva, letoltes chunk=1024, ketszerezes, 5%% veszteseg\n");
  vSetupImage(60000, 1024);
  vReset();
  iLossPermille = 50;
  vRun(600000);
  CHECK(iReset == 1);
  CHECK(memcmp(ucaStore, ucaImg, ulImgLen) == 0);
  CHECK(iPolls >= 1);
  CHECK(iLogHas("FWU poll ethlan/192.168.48.71"));
  CHECK(iLogHas("FWU status ethlan/192.168.48.71 p=2 st=erase hw=MG-UgA4ABdRNTQ3NjQ0"));
  CHECK(iLogHas("st=dl"));
  CHECK(iLogHas("st=reboot"));
  CHECK(iErases == 1);
  CHECK(iEraseUnquiet == 0);       /* minden lepes elott az IsIdle igazat adott */
  CHECK(iStepDone == 3);           /* lepesenkent egy jelzes (a hamis torles 3 lepes) */
  CHECK(pxFwupdV2Stat()->ulTrunc == 0);
  CHECK(iMaxDgram <= 1472);
  printf("  ido=%u ms data=%d req=%d poll=%d dup=%u leghosszabb=%d B\n", ulMs, iDataSent, iReqs, iPolls, pxFwupdCoreStat()->ulDup, iMaxDgram);

  printf("2. idegen es hibas datagramok: eldobva\n");
  vReset();
  {
    const char *pc_A = "FWU info ethwan/192.168.48.71 p=2 v=1";
    const char *pc_B = "FWU info ethlan/192.168.48.72 p=2 v=1";
    const char *pc_C = "AT+SXIP?";
    const char *pc_D = "FWU frob ethlan/192.168.48.71 x";
    const char *pc_E = "FWU data ethlan/192.168.48.71";
    vFwupdUdpReceive((const uint8_t *)pc_A, (uint32_t)strlen(pc_A));
    vFwupdUdpReceive((const uint8_t *)pc_B, (uint32_t)strlen(pc_B));
    vFwupdUdpReceive((const uint8_t *)pc_C, (uint32_t)strlen(pc_C));
    vFwupdUdpReceive((const uint8_t *)pc_D, (uint32_t)strlen(pc_D));
    vFwupdUdpReceive((const uint8_t *)pc_E, (uint32_t)strlen(pc_E));
    CHECK(pxFwupdUdpStat()->ulNotMine == 2);
    CHECK(pxFwupdUdpStat()->ulFmtErr >= 3);
  }

  printf("3. a futo kep bejelentese: st=run, nincs torles; poll fwupdT_POLL_MS-onkent\n");
  vSetupImage(4000, 256);
  memcpy(ucaOwn, ucaImgId, 16);
  vReset();
  vRun(21000);
  CHECK(iReset == 0);
  CHECK(iErases == 0);
  CHECK(iLogHas("st=run"));
  CHECK((iPolls >= 4) && (iPolls <= 6));

  printf("4. kapcsolat nelkul nem kuld; ha visszajon, azonnal poll\n");
  vReset();
  iReady = 0;
  vRun(20000);
  CHECK(iLogN == 0);
  iReady = 1;
  vRun(2);
  CHECK(iLogHas("FWU poll "));

  printf("5. kis RxMax: az init hamis\n");
  ulRxMax = 1024;
  CHECK(eFwupdTransportInit() == E_BOOL_FALSE);

  printf("6. indulaskori torles (elavult tar): csend nelkul, az eFwupdCoreStartupDone() utana igaz\n");
  iStale = 1;
  vReset();
  CHECK(eFwupdCoreStartupDone() == E_BOOL_FALSE);
  { int k; int iDoneAt = -1;
    for (k = 0; k < 20; k++) { ulMs++; vFwupdTransportTask(); if ((iDoneAt < 0) && (eFwupdCoreStartupDone() == E_BOOL_TRUE)) { iDoneAt = k; } }
    CHECK(iDoneAt >= 3);           /* a hamis torles 3 lepes */
  }
  iStale = 0;
  CHECK(iErases == 1);
  CHECK(iIdleCalls == 0);          /* nem kerdezte a csendet */
  CHECK(iStepDone == 0);
  vReset();
  { int k; for (k = 0; k < 3; k++) { ulMs++; vFwupdTransportTask(); } }
  CHECK(eFwupdCoreStartupDone() == E_BOOL_TRUE);

  printf("7. az indulasi st=run elveszik (ARP): az elso sajat info-ra ujra, a masodikra nem\n");
  vSetupImage(4000, 256);
  memcpy(ucaOwn, ucaImgId, 16);
  vReset();
  iDropStatus = 1;
  vRun(100);
  CHECK(iDropStatus == 0);         /* az indulasi st=run elveszett */
  CHECK(iPolls == 1);
  CHECK(iLogHas("st=run"));        /* az info valaszakent */
  vRun(6000);                      /* ujabb poll es info: nincs ujabb st=run */
  CHECK(iPolls == 2);
  { int k, n = 0; for (k = 0; k < iLogN; k++) { if (strstr(caLog[k], "st=run")) { n++; } } CHECK(n == 1); }
  CHECK(iErases == 0);

  printf("%s (%d hiba)\n", iFails ? "HIBA" : "OK", iFails);
  return iFails ? 1 : 0;
}
