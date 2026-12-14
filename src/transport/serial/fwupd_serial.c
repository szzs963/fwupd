#define THIS_IS_FWUPD_SERIAL

#include "fwupd_defs.h"
#include "fwupd_serial.h"

/*------------------------------------------------------------------------------
 * Segedek
 *----------------------------------------------------------------------------*/
/* Torol-e a mag (ekkor minden kerdesre busy, D-006). */
static E_BOOL_T prveErasing(void) {
  E_FWUPD_ST_T e_St;

  e_St = eFwupdCoreState();
  return ((e_St eq_eq E_FWUPD_ST_INIT) or (e_St eq_eq E_FWUPD_ST_ERASE) or (e_St eq_eq E_FWUPD_ST_BADERASE)) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

/* A mag a torles minden lepese elott kerdezi: csak a valaszunk kimenete utan,
 * valaszonkent egy lepes. */
static E_BOOL_T prveQuiet(void) {
  if ((eGrant eq_eq E_BOOL_TRUE) and (eFwupdSerialPortTxDone() eq_eq E_BOOL_TRUE)) {
    eGrant = E_BOOL_FALSE;
    return E_BOOL_TRUE;
  } else { ; }
  return E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

/* Egy sor kuldese: FWU <fajta>[ <tartalom>]*<crc>\r\n. Hamis, ha nem ment ki. */
static E_BOOL_T prveSendLine(const char* pc_kind, const char* pc_content) {
  fwupd_txt_t x_Txt;
  uint8_t uca_Crc[4];
  uint32_t ul_Crc;
  uint32_t ul_Len;

  vFwupdTxtInit(ptr(x_Txt), caTx, (uint32_t)(sizeof caTx));
  vFwupdTxtStr(ptr(x_Txt), "FWU ");
  vFwupdTxtStr(ptr(x_Txt), pc_kind);
  if (pc_content not_eq ptrNULL) { vFwupdTxtChar(ptr(x_Txt), ' '); vFwupdTxtStr(ptr(x_Txt), pc_content); } else { ; }
  if (x_Txt.eOverflow eq_eq E_BOOL_TRUE) { vFwupdV2Trunc(); return E_BOOL_FALSE; } else { ; }
  ul_Len = ulFwupdStrLen(caTx);
  ul_Crc = ulFwupdCrc32(fwupdCRC_INIT, (const uint8_t*)caTx, ul_Len);
  uca_Crc[0] = (uint8_t)((ul_Crc >> 24) bitand 0xffUL);
  uca_Crc[1] = (uint8_t)((ul_Crc >> 16) bitand 0xffUL);
  uca_Crc[2] = (uint8_t)((ul_Crc >> 8) bitand 0xffUL);
  uca_Crc[3] = (uint8_t)(ul_Crc bitand 0xffUL);
  vFwupdTxtChar(ptr(x_Txt), '*');
  vFwupdTxtHex(ptr(x_Txt), uca_Crc, 4UL);
  vFwupdTxtStr(ptr(x_Txt), "\r\n");
  if (x_Txt.eOverflow eq_eq E_BOOL_TRUE) { vFwupdV2Trunc(); return E_BOOL_FALSE; } else { ; }
  if (eFwupdSerialPortSend((const uint8_t*)caTx, ulFwupdStrLen(caTx)) not_eq E_BOOL_TRUE) { return E_BOOL_FALSE; } else { ; }
  /* torles kozben a valasz kimenete utan jon a kovetkezo lepes */
  eGrant = prveErasing();
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

/* A valasz: a kimeno uzenet (status, req), ha van, kulonben ok. */
static void prvvReplyNext(void) {
  const char* pc_Msg;

  pc_Msg = pcFwupdV2Status();
  if (pc_Msg not_eq ptrNULL) {
    if (prveSendLine("status", pc_Msg) eq_eq E_BOOL_TRUE) {
      vFwupdV2StatusSent();
      eStatusDoneDue = E_BOOL_TRUE;
    } else { ; }
    return;
  } else { ; }
  pc_Msg = pcFwupdV2Req();
  if (pc_Msg not_eq ptrNULL) {
    if (prveSendLine("req", pc_Msg) eq_eq E_BOOL_TRUE) { vFwupdV2ReqSent(); } else { ; }
    return;
  } else { ; }
  (void)prveSendLine("ok", (const char*)ptrNULL);
}
/*----------------------------------------------------------------------------*/

static E_BOOL_T prveIs(const uint8_t* puc_s, uint32_t ul_len, const char* pc_word) {
  uint32_t ul_I;

  for (ul_I = 0UL; ul_I < ul_len; ul_I++) {
    if ((pc_word[ul_I] eq_eq (char)CHAR_CODE_NULL) or (pc_word[ul_I] not_eq (char)puc_s[ul_I])) { return E_BOOL_FALSE; } else { ; }
  }
  return (pc_word[ul_len] eq_eq (char)CHAR_CODE_NULL) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

/* Az id tartalma: ervenyes azonosito, kulonben marad a regi. */
static E_BOOL_T prveSetId(const uint8_t* puc_v, uint32_t ul_len) {
  char ca_New[fwupdDEVICE_ID_MAX + 1UL];
  uint32_t ul_I;

  if ((ul_len eq_eq 0UL) or (ul_len > fwupdDEVICE_ID_MAX)) { return E_BOOL_FALSE; } else { ; }
  for (ul_I = 0UL; ul_I < ul_len; ul_I++) { ca_New[ul_I] = (char)puc_v[ul_I]; }
  ca_New[ul_len] = (char)CHAR_CODE_NULL;
  if (eFwupdV2IdValid(ca_New, fwupdDEVICE_ID_MAX) not_eq E_BOOL_TRUE) { return E_BOOL_FALSE; } else { ; }
  for (ul_I = 0UL; ul_I <= ul_len; ul_I++) { caId[ul_I] = ca_New[ul_I]; }
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

/* Egy beerkezett sor (CR LF nelkul): FWU <fajta>[ <tartalom>]*<crc> */
static void prvvHandleLine(const uint8_t* puc_l, uint32_t ul_len) {
  uint8_t uca_Crc[4];
  uint32_t ul_Star;
  uint32_t ul_KindEnd;
  uint32_t ul_Crc;
  const uint8_t* puc_Kind;
  uint32_t ul_KindLen;
  const uint8_t* puc_Val;
  uint32_t ul_ValLen;

  /* keret: az FWU elotag es a vegen *<8 hexa> */
  if ((ul_len < 14UL) or (prveIs(puc_l, 4UL, "FWU ") not_eq E_BOOL_TRUE) or (puc_l[ul_len - 9UL] not_eq (uint8_t)'*')) { xSer.ulFmtErr++; return; } else { ; }
  ul_Star = ul_len - 9UL;
  if (eFwupdParseHex((const char*)ptr(puc_l[ul_Star + 1UL]), 8UL, uca_Crc, 4UL) not_eq E_BOOL_TRUE) { xSer.ulFmtErr++; return; } else { ; }
  ul_Crc = ulFwupdCrc32(fwupdCRC_INIT, puc_l, ul_Star);
  if (ul_Crc not_eq (((uint32_t)uca_Crc[0] << 24) bitor ((uint32_t)uca_Crc[1] << 16) bitor ((uint32_t)uca_Crc[2] << 8) bitor (uint32_t)uca_Crc[3])) { xSer.ulCrcErr++; return; } else { ; }
  /* fajta es tartalom */
  puc_Kind = ptr(puc_l[4]);
  for (ul_KindEnd = 4UL; (ul_KindEnd < ul_Star) and (puc_l[ul_KindEnd] not_eq (uint8_t)' '); ul_KindEnd++) { ; }
  ul_KindLen = ul_KindEnd - 4UL;
  if (ul_KindEnd < ul_Star) { puc_Val = ptr(puc_l[ul_KindEnd + 1UL]); ul_ValLen = ul_Star - (ul_KindEnd + 1UL); }
  else { puc_Val = ptr(puc_l[ul_Star]); ul_ValLen = 0UL; }

  if (prveIs(puc_Kind, ul_KindLen, "id") eq_eq E_BOOL_TRUE) {
    if (prveSetId(puc_Val, ul_ValLen) not_eq E_BOOL_TRUE) { xSer.ulFmtErr++; return; } else { ; }
    xSer.ulLines++;
    /* az azonositoval a status mar kuldheto: a valasz az allapot legyen */
    vFwupdV2Step();
    if (prveErasing() eq_eq E_BOOL_TRUE) { xSer.ulBusy++; (void)prveSendLine("busy", (const char*)ptrNULL); } else { prvvReplyNext(); }
    return;
  } else { ; }
  if ((prveIs(puc_Kind, ul_KindLen, "info") not_eq E_BOOL_TRUE) and (prveIs(puc_Kind, ul_KindLen, "data") not_eq E_BOOL_TRUE)
      and (prveIs(puc_Kind, ul_KindLen, "poll") not_eq E_BOOL_TRUE)) { xSer.ulFmtErr++; return; } else { ; }
  xSer.ulLines++;
  if (caId[0] eq_eq (char)CHAR_CODE_NULL) { xSer.ulNoId++; (void)prveSendLine("noid", (const char*)ptrNULL); return; } else { ; }
  if (prveErasing() eq_eq E_BOOL_TRUE) { xSer.ulBusy++; (void)prveSendLine("busy", (const char*)ptrNULL); return; } else { ; }

  if (prveIs(puc_Kind, ul_KindLen, "info") eq_eq E_BOOL_TRUE) {
    vFwupdV2Info(puc_Val, ul_ValLen);
    /* azonnal elbiraljuk: a valasz mar az eredmenyt viszi (pl. st=erase) */
    vFwupdV2Step();
  }
  else if (prveIs(puc_Kind, ul_KindLen, "data") eq_eq E_BOOL_TRUE) {
    if (eFwupdV2Data(puc_Val, ul_ValLen) eq_eq E_FWUPD_V2_DATA_BUSY) { xSer.ulBusy++; (void)prveSendLine("busy", (const char*)ptrNULL); return; } else { ; }
  }
  else { ; }  /* poll */
  if ((eFwupdV2WantData() eq_eq E_BOOL_TRUE) and (eFwupdV2DlRunning() not_eq E_BOOL_TRUE)) { vFwupdV2DlReady(); } else { ; }
  prvvReplyNext();
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * A feladat
 *----------------------------------------------------------------------------*/
void vFwupdTransportTask(void) {
#ifndef fwupdSERIAL_CLI
  uint8_t uc_B;
  uint32_t ul_L;
#endif

  vFwupdV2Step();
  /* soros vonalon a darabok utja mindig kesz */
  if ((eFwupdV2WantData() eq_eq E_BOOL_TRUE) and (eFwupdV2DlRunning() not_eq E_BOOL_TRUE)) { vFwupdV2DlReady(); } else { ; }
  /* a status kiment (st=reboot utan ekkor indul ujra) */
  if ((eStatusDoneDue eq_eq E_BOOL_TRUE) and (eFwupdSerialPortTxDone() eq_eq E_BOOL_TRUE)) {
    eStatusDoneDue = E_BOOL_FALSE;
    vFwupdV2StatusDone();
  } else { ; }

#ifndef fwupdSERIAL_CLI
  /* egyszerre egy kerdes: ha a sor az elozo valasz kimenete alatt ert be
   * (a gazda a valasz utolso bajtja utan azonnal kerdezhet, a TxDone kesobb
   * jelez), a valasz kimenete utan kezeljuk; addig nem olvasunk tovabb */
  if (eLineDue eq_eq E_BOOL_TRUE) {
    if (eFwupdSerialPortTxDone() not_eq E_BOOL_TRUE) { return; } else { ; }
    eLineDue = E_BOOL_FALSE;
    eSrc = E_FWUPD_SERIAL_SRC_LINE;
    prvvHandleLine(ucaRx, ulLineLen);
    ulRxLen = 0UL;
  } else { ; }

  while (eLineDue not_eq E_BOOL_TRUE) {
    if (ulRdPos >= ulRdLen) {
      ulRdLen = ulFwupdSerialPortRead(ucaRd, fwupdserialREAD_STEP);
      ulRdPos = 0UL;
      if (ulRdLen eq_eq 0UL) { break; } else { ; }
    } else { ; }
    uc_B = ucaRd[ulRdPos];
    ulRdPos++;
    if (uc_B eq_eq (uint8_t)'\n') {
      if (eRxOverflow eq_eq E_BOOL_TRUE) { xSer.ulOverflow++; ulRxLen = 0UL; }
      else {
        ul_L = ulRxLen;
        if ((ul_L > 0UL) and (ucaRx[ul_L - 1UL] eq_eq (uint8_t)'\r')) { ul_L--; } else { ; }
        if (eFwupdSerialPortTxDone() eq_eq E_BOOL_TRUE) { eSrc = E_FWUPD_SERIAL_SRC_LINE; prvvHandleLine(ucaRx, ul_L); ulRxLen = 0UL; }
        else { xSer.ulTxBusy++; eLineDue = E_BOOL_TRUE; ulLineLen = ul_L; }
      }
      eRxOverflow = E_BOOL_FALSE;
    }
    else if (ulRxLen < (uint32_t)(sizeof ucaRx)) { ucaRx[ulRxLen] = uc_B; ulRxLen++; }
    else { eRxOverflow = E_BOOL_TRUE; }
  }
#endif
}
/*----------------------------------------------------------------------------*/

/* Egy sor kivulrol (CLI-s porton az FWU parancs, fwupdSERIAL_CLI): a teljes
 * sor az "FWU " elotaggal, a CR LF nelkul (a vegen allo CR-t levagja). Hamis,
 * ha az elozo valasz meg megy: ekkor a hivo kesobb ismetli (egyszerre egy
 * kerdes, D-006). */
E_BOOL_T eFwupdSerialLine(const uint8_t* puc_line, uint32_t ul_len) {
  uint32_t ul_L;

  if (eFwupdSerialPortTxDone() not_eq E_BOOL_TRUE) { return E_BOOL_FALSE; } else { ; }
  ul_L = ul_len;
  if ((ul_L > 0UL) and (puc_line[ul_L - 1UL] eq_eq (uint8_t)'\r')) { ul_L--; } else { ; }
  if (ul_L > fwupdSERIAL_LINE_MAX) { xSer.ulOverflow++; return E_BOOL_TRUE; } else { ; }
  eSrc = E_FWUPD_SERIAL_SRC_CLI;
  prvvHandleLine(puc_line, ul_L);
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

E_FWUPD_SERIAL_SRC_T eFwupdSerialSrc(void) {
  return eSrc;
}
/*----------------------------------------------------------------------------*/

void vFwupdTransportAbort(void) {
  vFwupdCoreAbort("cmd");
}
/*----------------------------------------------------------------------------*/

const char* pcFwupdSerialDeviceId(void) {
  return caId;
}
/*----------------------------------------------------------------------------*/

const fwupd_serial_stat_t* pxFwupdSerialStat(void) {
  return ptr(xSer);
}
/*----------------------------------------------------------------------------*/

void vFwupdTransportStatusText(fwupd_txt_t* px_txt) {
  vFwupdV2StatusText(px_txt, (eFwupdV2DlRunning() eq_eq E_BOOL_TRUE) ? "/run" : "");
  vFwupdTxtStr(px_txt, "\r\nlines="); vFwupdTxtDec(px_txt, xSer.ulLines);
  vFwupdTxtStr(px_txt, " lcrcerr="); vFwupdTxtDec(px_txt, xSer.ulCrcErr);
  vFwupdTxtStr(px_txt, " lfmterr="); vFwupdTxtDec(px_txt, xSer.ulFmtErr);
  vFwupdTxtStr(px_txt, " lovf="); vFwupdTxtDec(px_txt, xSer.ulOverflow);
  vFwupdTxtStr(px_txt, " lbusy="); vFwupdTxtDec(px_txt, xSer.ulBusy);
  vFwupdTxtStr(px_txt, " noid="); vFwupdTxtDec(px_txt, xSer.ulNoId);
  vFwupdTxtStr(px_txt, " txbusy="); vFwupdTxtDec(px_txt, xSer.ulTxBusy);
}
/*----------------------------------------------------------------------------*/

/* Egyszer, indulaskor. */
E_BOOL_T eFwupdTransportInit(void) {
  vFwupdV2Init();
  vFwupdCoreSetQuietFn(prveQuiet);
#ifndef fwupdSERIAL_CLI
  ulRdLen = 0UL;
  ulRdPos = 0UL;
  eLineDue = E_BOOL_FALSE;
  ulRxLen = 0UL;
  eRxOverflow = E_BOOL_FALSE;
#endif
  caId[0] = (char)CHAR_CODE_NULL;
  eGrant = E_BOOL_FALSE;
  eStatusDoneDue = E_BOOL_FALSE;
#ifdef fwupdSERIAL_CLI
  eSrc = E_FWUPD_SERIAL_SRC_CLI;
#else
  eSrc = E_FWUPD_SERIAL_SRC_LINE;
#endif
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/
