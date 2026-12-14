/*------------------------------------------------------------------------------
 * Gazdagepes proba: a soros szallitas (src/transport/serial, D-006) az eszkoz
 * oldalan, a mag es a v2-menet felett, hamis portolasi reteggel, hamis soros
 * vonallal es egy gazdamodellel (kozvetito + szerver: FWU-sorok, id, info,
 * data, poll, busy, turelem, idotullepes, ismetles). -DfwupdSERIAL_CLI-vel a
 * sorokat egy CLI-modell adja at (eFwupdSerialLine). Futtatas: bash test/run.sh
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
static int iEraseDuringTx;
static int iWriteBusy;
static uint8_t ucaSigWant[64];
static uint32_t ulSigCrc;
static int iTxLeft;               /* a kimeno sorbol meg ennyi ms van hatra */

E_FWUPD_RES_T eFwupdPortErase(void) {
  if (iTxLeft > 0) { iEraseDuringTx++; }
  /* harom lepes (szektor) */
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
E_BOOL_T eFwupdPortStoreStale(void) { return E_BOOL_FALSE; }
const char* pcFwupdPortVersion(void) { return "1.3.0"; }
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

const char* pcTestHwId = "MG-UgA4ABdRNTQ3NjQ0";

/*------------------------------------------------------------------------------
 * Hamis soros vonal: gazda -> eszkoz bajtsor, eszkoz -> gazda egy sor
 *----------------------------------------------------------------------------*/
static uint8_t ucaToDev[8192];
static uint32_t ulToDevHead;
static uint32_t ulToDevTail;
static char caFromDev[2048];
static int iFromDevNew;
#ifdef fwupdSERIAL_CLI_CMD
/* vonal es konzol egyszerre (D-012): a gazda hol a vonalon, hol az FWU
 * parancson at kerdez; a valasznak az utolso kerdes utjan kell mennie */
static int iViaCli;               /* most a CLI-modell veszi a sorokat */
static int iLastPath;             /* az utolso atadott sor utja: 0 vonal, 1 CLI */
static int iSrcBad, iSrcLine, iSrcCli;
#endif

uint32_t ulFwupdSerialPortRead(uint8_t* puc_buf, uint32_t ul_max) {
  uint32_t ul_N = 0;
#ifdef fwupdSERIAL_CLI_CMD
  if (iViaCli) { return 0; }
  if (ulToDevTail < ulToDevHead) { iLastPath = 0; }
#endif
  while ((ul_N < ul_max) && (ulToDevTail < ulToDevHead)) { puc_buf[ul_N++] = ucaToDev[ulToDevTail++]; }
  if (ulToDevTail == ulToDevHead) { ulToDevTail = 0; ulToDevHead = 0; }
  return ul_N;
}
E_BOOL_T eFwupdSerialPortSend(const uint8_t* puc_data, uint32_t ul_len) {
  if (iTxLeft > 0) { return E_BOOL_FALSE; }
#ifdef fwupdSERIAL_CLI_CMD
  if ((int)eFwupdSerialSrc() != ((iLastPath == 1) ? (int)E_FWUPD_SERIAL_SRC_CLI : (int)E_FWUPD_SERIAL_SRC_LINE)) { iSrcBad++; }
  if (iLastPath == 1) { iSrcCli++; } else { iSrcLine++; }
#endif
  memcpy(caFromDev, puc_data, ul_len);
  caFromDev[ul_len] = 0;
  iFromDevNew = 1;
  /* 115200 baud: kb. 11,5 bajt/ms */
  iTxLeft = (int)(ul_len / 11U) + 1;
  return E_BOOL_TRUE;
}
E_BOOL_T eFwupdSerialPortTxDone(void) { return (iTxLeft == 0) ? E_BOOL_TRUE : E_BOOL_FALSE; }

/*------------------------------------------------------------------------------
 * Segedek a gazdamodellhez
 *----------------------------------------------------------------------------*/
static void vB64(const uint8_t* p, uint32_t n, char* out) {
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
static void vHex(const uint8_t* p, uint32_t n, char* out) { uint32_t i; for (i = 0; i < n; i++) { sprintf(out + 2 * i, "%02x", p[i]); } }

/* Egy FWU-sor a CRC-vel */
static void vFrame(const char* pc_body, char* out) {
  uint32_t c = ulFwupdCrc32(fwupdCRC_INIT, (const uint8_t*)pc_body, (uint32_t)strlen(pc_body));
  sprintf(out, "%s*%08x\r\n", pc_body, c);
}

/*------------------------------------------------------------------------------
 * Gazdamodell (kozvetito + szerver)
 *----------------------------------------------------------------------------*/
#define T_RESP      500
#define N_RETRY     3
#define T_BUSY      200
#define T_BUSY_MAX  10000
#define T_POLL      1000

static uint32_t ulChunk;
static char caInfo[400];
static int iInfoDue;
static uint8_t ucaQueued[fwupdSTORE_SIZE / 32];
static int iQueueN;
static char caPending[2048];      /* a kint levo kerdes (CR LF-fel) */
static int iAwait;
static uint32_t ulSentAt;
static int iRetries;
static int iPatience;             /* st=erase, st=verify vagy busy utan */
static uint32_t ulPatienceFrom;
static uint32_t ulLastPoll;
static uint32_t ulBusyAt;
static int iBusyWait;
static int iCorruptPermille;
static char caLog[400][300];
static int iLogN;
static int iNoids, iBusys, iTimeouts, iReplies, iReqs, iDataSent;

static void vHostSend(const char* pc_body) {
  vFrame(pc_body, caPending);
  iAwait = 1;
  ulSentAt = ulMs;
}
static void vHostPutLine(void) {
  uint32_t n = (uint32_t)strlen(caPending);
  memcpy(&ucaToDev[ulToDevHead], caPending, n);
  /* adatsor rontasa: a kartya CRC-hibaval eldobja, valasz nincs */
  if ((strncmp(caPending, "FWU data", 8) == 0) && ((rand() % 1000) < iCorruptPermille)) { ucaToDev[ulToDevHead + 30] ^= 0x01; }
  ulToDevHead += n;
}
static void vMakeData(uint32_t ul_i, char* out) {
  static char ca_B64[1000];
  static char ca_Body[1200];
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
  sprintf(ca_Body, "FWU data p=2 img=%s i=%u crc=%08x d=%s", ca_Img, ul_i, c, ca_B64);
  strcpy(out, ca_Body);
}
/* a szerver: a req ablakanak hianyzo darabjai a sorba */
static void vServerReq(const char* pc_req) {
  const char* f = strstr(pc_req, "from=");
  const char* m = strstr(pc_req, "miss=");
  uint32_t ul_From, i, b;
  if ((f == NULL) || (m == NULL)) { return; }
  ul_From = (uint32_t)strtoul(f + 5, NULL, 10);
  m += 5;
  for (i = 0; m[2 * i] && m[2 * i + 1]; i++) {
    char h[3] = { m[2 * i], m[2 * i + 1], 0 };
    uint32_t v = (uint32_t)strtoul(h, NULL, 16);
    for (b = 0; b < 8; b++) {
      if (v & (1U << b)) { uint32_t idx = ul_From + 8 * i + b; if (!ucaQueued[idx]) { ucaQueued[idx] = 1; iQueueN++; } }
    }
  }
}
static int iNextQueued(void) {
  uint32_t i, n = (ulImgLen + ulChunk - 1) / ulChunk;
  for (i = 0; i < n; i++) { if (ucaQueued[i]) { return (int)i; } }
  return -1;
}

/* A valasz feldolgozasa */
static void vHostReply(void) {
  char* star;
  uint32_t c, cw;
  iFromDevNew = 0;
  star = strrchr(caFromDev, '*');
  CHECK((strncmp(caFromDev, "FWU ", 4) == 0) && (star != NULL));
  if (star == NULL) { return; }
  cw = (uint32_t)strtoul(star + 1, NULL, 16);
  c = ulFwupdCrc32(fwupdCRC_INIT, (const uint8_t*)caFromDev, (uint32_t)(star - caFromDev));
  CHECK(c == cw);
  *star = 0;
  iReplies++;
  if (iLogN < 400) { strncpy(caLog[iLogN], caFromDev, 299); caLog[iLogN][299] = 0; iLogN++; }
  if (strcmp(caFromDev, "FWU busy") == 0) {
    iBusys++; iBusyWait = 1; ulBusyAt = ulMs;
    if (!iPatience) { iPatience = 1; ulPatienceFrom = ulMs; }
    return;   /* a kerdes kint marad: T_BUSY utan ismetles */
  }
  iAwait = 0;
  iRetries = 0;
  iPatience = 0;
  if (strcmp(caFromDev, "FWU noid") == 0) { iNoids++; vHostSend("FWU id 192.168.48.71"); vHostPutLine(); iInfoDue = 1; return; }
  if (strncmp(caFromDev, "FWU status ", 11) == 0) {
    if (strstr(caFromDev, "st=erase") || strstr(caFromDev, "st=verify")) { iPatience = 1; ulPatienceFrom = ulMs; }
    return;
  }
  if (strncmp(caFromDev, "FWU req ", 8) == 0) { iReqs++; vServerReq(caFromDev + 8); return; }
}

/* A gazda egy ms-a */
static void vHostTick(void) {
  int i;
  if (iTxLeft > 0) { iTxLeft--; }
  if (iFromDevNew && (iTxLeft == 0)) { vHostReply(); }
  if (iAwait) {
    if (iBusyWait) {
      if (ulMs - ulBusyAt >= T_BUSY) { iBusyWait = 0; vHostPutLine(); ulSentAt = ulMs; }
      return;
    }
    if (ulMs - ulSentAt < T_RESP) { return; }
    iTimeouts++;
    if (iPatience) {
      if (ulMs - ulPatienceFrom > T_BUSY_MAX) { CHECK(!"turelem lejart"); iPatience = 0; iAwait = 0; return; }
    } else if (++iRetries > N_RETRY) { iAwait = 0; iRetries = 0; return; }
    vHostPutLine();
    ulSentAt = ulMs;
    return;
  }
  /* uj kerdes */
  if (iInfoDue && caInfo[0]) { iInfoDue = 0; vHostSend(caInfo); vHostPutLine(); return; }
  i = iNextQueued();
  if (i >= 0) {
    static char ca_D[1200];
    ucaQueued[i] = 0; iQueueN--;
    vMakeData((uint32_t)i, ca_D);
    vHostSend(ca_D); vHostPutLine(); iDataSent++;
    return;
  }
  if (ulMs - ulLastPoll >= T_POLL) { ulLastPoll = ulMs; vHostSend("FWU poll"); vHostPutLine(); }
}

static int iLogHas(const char* pc) { int i; for (i = 0; i < iLogN; i++) { if (strstr(caLog[i], pc)) { return 1; } } return 0; }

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
  sprintf(caInfo, "FWU info p=2 v=1.4.0 md5=%s len=%u chunk=%u sig=%s", ca_Id, ul_len, ul_chunk, ca_Sig);
}

static void vReset(void) {
  memset(ucaQueued, 0, sizeof ucaQueued);
  iQueueN = 0; iAwait = 0; iRetries = 0; iPatience = 0; iBusyWait = 0; iInfoDue = 0;
  iLogN = 0; iNoids = iBusys = iTimeouts = iReplies = iReqs = iDataSent = 0;
  iReset = 0; iErases = 0; iEraseDuringTx = 0; iTxLeft = 0; iFromDevNew = 0;
  ulToDevHead = ulToDevTail = 0; ulLastPoll = 0; caPending[0] = 0;
  memset(ucaStore, 0xff, sizeof ucaStore);
  CHECK(eFwupdTransportInit() == E_BOOL_TRUE);
}

#if defined(fwupdSERIAL_CLI) || defined(fwupdSERIAL_CLI_CMD)
/* A CLI modellje (fwupdSERIAL_CLI, fwupdSERIAL_CLI_CMD): a vonalrol sorokat vag, es az FWU
 * parancs modjara atadja; ha a fwupd meg nem veszi at, kesobb ismetli. */
static uint8_t ucaCliLine[2100];
static uint32_t ulCliLen;
static int iCliHas;
static int iCliRetries;
static void vCliTick(void) {
  uint32_t ul_B;
  while (!iCliHas && (ulToDevTail < ulToDevHead)) {
    ul_B = ucaToDev[ulToDevTail++];
    if (ul_B == '\n') { iCliHas = 1; }
    else if (ulCliLen < sizeof ucaCliLine) { ucaCliLine[ulCliLen++] = (uint8_t)ul_B; }
  }
  if (ulToDevTail == ulToDevHead) { ulToDevTail = 0; ulToDevHead = 0; }
  if (iCliHas) {
#ifdef fwupdSERIAL_CLI_CMD
    /* a valasz meg a hivason belul kimehet; ha nem vette at, a regi ut marad */
    int i_Prev = iLastPath;
    iLastPath = 1;
#endif
    if (eFwupdSerialLine(ucaCliLine, ulCliLen) == E_BOOL_TRUE) { iCliHas = 0; ulCliLen = 0; }
    else {
#ifdef fwupdSERIAL_CLI_CMD
      iLastPath = i_Prev;
#endif
      iCliRetries++;
    }
  }
}
#endif

static void vDevTick(void) {
#ifdef fwupdSERIAL_CLI
  vCliTick();
#endif
#ifdef fwupdSERIAL_CLI_CMD
  /* utvaltas csak sorhataron: ha nincs a vonalon fel sor, es a CLI-modell
   * sem tart egy sort */
  if (((ulMs % 37U) == 0U) && (ulToDevHead == ulToDevTail) && !iCliHas) { iViaCli = !iViaCli; }
  if (iViaCli) { vCliTick(); }
#endif
  vFwupdTransportTask();
}

static void vRun(uint32_t ul_maxMs) {
  uint32_t t;
  for (t = 0; (t < ul_maxMs) && !iReset; t++) {
    ulMs++;
    vDevTick();
    vHostTick();
  }
}

int main(void) {
  char ca_L[64];
  uint32_t c;
  srand(7);

#if defined(fwupdSERIAL_CLI)
  printf("soros szallitas, CLI-s port (fwupdSERIAL_CLI)\n");
#elif defined(fwupdSERIAL_CLI_CMD)
  printf("soros szallitas, vonal es CLI felvaltva (fwupdSERIAL_CLI_CMD)\n");
#else
  printf("soros szallitas\n");
#endif
  /* a CRC proba-vektora (docs/protokoll.md) */
  c = ulFwupdCrc32(fwupdCRC_INIT, (const uint8_t*)"123456789", 9);
  CHECK(c == 0x0376e6e7UL);

  printf("1. noid, id, info, torles busy-val, letoltes chunk=512, 3%% rontott sor\n");
  vSetupImage(40000, 512);
  vReset();
  iCorruptPermille = 30;
  vRun(600000);
  CHECK(iReset == 1);
  CHECK(memcmp(ucaStore, ucaImg, ulImgLen) == 0);
  CHECK(iNoids >= 1);
  CHECK(strcmp(pcFwupdSerialDeviceId(), "192.168.48.71") == 0);
  CHECK(iLogHas("st=erase"));
  CHECK(iLogHas("st=dl"));
  /* st=verify: a hamis ellenorzes rovid, csak akkor latszik, ha kozben kerdes jon */
  CHECK(iLogHas("st=reboot"));
  CHECK(iLogHas("hw=MG-UgA4ABdRNTQ3NjQ0"));
  CHECK(iBusys >= 1);              /* torles es foglalt darabpuffer */
  CHECK(iEraseDuringTx == 0);      /* szektort csak a valasz kimenete utan */
  CHECK(iErases == 1);
  CHECK(pxFwupdSerialStat()->ulCrcErr >= 1);
  CHECK(pxFwupdV2Stat()->ulTrunc == 0);
  printf("  ido=%u ms data=%d req=%d busy=%d idotullepes=%d crcerr=%u\n", ulMs, iDataSent, iReqs, iBusys, iTimeouts, pxFwupdSerialStat()->ulCrcErr);

  printf("2. hibas sorok: elotag nelkul, rossz CRC, ismeretlen fajta, tul hosszu: nincs valasz\n");
  vReset();
  iCorruptPermille = 0;
  {
    const char* pc_Bad1 = "AT+SXIP?\r\n";
    char ca_Long[2000];
    memset(ca_Long, 'A', sizeof ca_Long); memcpy(ca_Long, "FWU poll ", 9); ca_Long[1997] = '\r'; ca_Long[1998] = '\n'; ca_Long[1999] = 0;
    vFrame("FWU frob", ca_L);
    memcpy(&ucaToDev[ulToDevHead], pc_Bad1, strlen(pc_Bad1)); ulToDevHead += (uint32_t)strlen(pc_Bad1);
    memcpy(&ucaToDev[ulToDevHead], "FWU poll*00000000\r\n", 19); ulToDevHead += 19;
    memcpy(&ucaToDev[ulToDevHead], ca_L, strlen(ca_L)); ulToDevHead += (uint32_t)strlen(ca_L);
    memcpy(&ucaToDev[ulToDevHead], ca_Long, strlen(ca_Long)); ulToDevHead += (uint32_t)strlen(ca_Long);
    { int k; for (k = 0; k < 100; k++) { ulMs++; vDevTick(); } }
    CHECK(iFromDevNew == 0);
    CHECK(pxFwupdSerialStat()->ulCrcErr >= 1);
    CHECK(pxFwupdSerialStat()->ulFmtErr >= 2);
    CHECK(pxFwupdSerialStat()->ulOverflow >= 1);
  }

  printf("3. a futo kep bejelentese: st=run, nincs torles\n");
  /* a mag az indulaskor olvassa a futo kep azonositojat: elobb a kep */
  vSetupImage(4000, 256);
  memcpy(ucaOwn, ucaImgId, 16);
  vReset();
  vRun(5000);
  CHECK(iReset == 0);
  CHECK(iErases == 0);
  CHECK(iLogHas("st=run"));

  printf("4. chunk=64, tobb ablak, 10%% rontott sor\n");
  memset(ucaOwn, 0, sizeof ucaOwn);
  vSetupImage(30000, 64);
  vReset();
  iCorruptPermille = 100;
  vRun(600000);
  CHECK(iReset == 1);
  CHECK(memcmp(ucaStore, ucaImg, ulImgLen) == 0);
  CHECK(iReqs >= 4);
  CHECK(iEraseDuringTx == 0);
  printf("  ido=%u ms data=%d req=%d busy=%d idotullepes=%d crcerr=%u\n", ulMs, iDataSent, iReqs, iBusys, iTimeouts, pxFwupdSerialStat()->ulCrcErr);

#ifdef fwupdSERIAL_CLI_CMD
  printf("5. a valasz utja: vonal=%d CLI=%d rossz=%d\n", iSrcLine, iSrcCli, iSrcBad);
  CHECK(iSrcBad == 0 && iSrcLine > 100 && iSrcCli > 100);
#endif
  printf("%s (%d hiba)\n", iFails ? "HIBA" : "OK", iFails);
  return iFails ? 1 : 0;
}
