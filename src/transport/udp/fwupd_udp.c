#define THIS_IS_FWUPD_UDP

#include "fwupd_defs.h"
#include "fwupd_udp.h"

/*------------------------------------------------------------------------------
 * Segedek
 *----------------------------------------------------------------------------*/
/* A torles egy csendre vart lepese utan: a projekt jelezheti az allas veget
 * (D-008). */
static void prvvStepDone(void) {
#if (fwupdUDP_STEP_DONE not_eq 0)
  vFwupdUdpPortEraseStepDone();
#endif
}
/*----------------------------------------------------------------------------*/

/* Egy datagram: FWU <fajta> <tipus>/<id>[ <tartalom>]. Hamis, ha nem ment ki. */
static E_BOOL_T prveSend(const char *pc_kind, const char *pc_content) {
  fwupd_txt_t x_Txt;

  vFwupdTxtInit(ptr(x_Txt), caTx, (uint32_t)(sizeof caTx));
  vFwupdTxtStr(ptr(x_Txt), "FWU ");
  vFwupdTxtStr(ptr(x_Txt), pc_kind);
  vFwupdTxtStr(ptr(x_Txt), " " fwupdTYPE "/");
  vFwupdTxtStr(ptr(x_Txt), fwupdDEVICE_ID());
  if (pc_content not_eq ptrNULL) { vFwupdTxtChar(ptr(x_Txt), ' '); vFwupdTxtStr(ptr(x_Txt), pc_content); } else { ; }
  if (x_Txt.eOverflow eq_eq E_BOOL_TRUE) { vFwupdV2Trunc(); return E_BOOL_FALSE; } else { ; }
  if (eFwupdUdpPortSend((const uint8_t *)caTx, ulFwupdStrLen(caTx)) not_eq E_BOOL_TRUE) { xUdp.ulTxFail++; return E_BOOL_FALSE; } else { ; }
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

static E_BOOL_T prveIs(const uint8_t *puc_s, uint32_t ul_len, const char *pc_word) {
  uint32_t ul_I;

  for (ul_I = 0UL; ul_I < ul_len; ul_I++) {
    if ((pc_word[ul_I] eq_eq (char)CHAR_CODE_NULL) or (pc_word[ul_I] not_eq (char)puc_s[ul_I])) { return E_BOOL_FALSE; } else { ; }
  }
  return (pc_word[ul_len] eq_eq (char)CHAR_CODE_NULL) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

/* <tipus>/<eszkozazonosito>: a mienk-e */
static E_BOOL_T prveIsMe(const uint8_t *puc_s, uint32_t ul_len) {
  uint32_t ul_Slash;

  for (ul_Slash = 0UL; (ul_Slash < ul_len) and (puc_s[ul_Slash] not_eq (uint8_t)'/'); ul_Slash++) { ; }
  if (ul_Slash >= ul_len) { return E_BOOL_FALSE; } else { ; }
  if (prveIs(puc_s, ul_Slash, fwupdTYPE) not_eq E_BOOL_TRUE) { return E_BOOL_FALSE; } else { ; }
  return prveIs(ptr(puc_s[ul_Slash + 1UL]), ul_len - (ul_Slash + 1UL), fwupdDEVICE_ID());
}
/*----------------------------------------------------------------------------*/

/* Lepesenkent legfeljebb egy datagram: status, req, vagy (letoltesen kivul)
 * poll. */
static void prvvSendNext(void) {
  const char *pc_Msg;

  pc_Msg = pcFwupdV2Status();
  if (pc_Msg not_eq ptrNULL) {
    if (prveSend("status", pc_Msg) eq_eq E_BOOL_TRUE) { vFwupdV2StatusSent(); eStatusDoneDue = E_BOOL_TRUE; } else { ; }
    return;
  } else { ; }
  pc_Msg = pcFwupdV2Req();
  if (pc_Msg not_eq ptrNULL) {
    if (prveSend("req", pc_Msg) eq_eq E_BOOL_TRUE) { vFwupdV2ReqSent(); } else { ; }
    return;
  } else { ; }
  if (eFwupdCoreState() not_eq E_FWUPD_ST_IDLE) { return; } else { ; }
  if ((ePollDue eq_eq E_BOOL_TRUE) or ((ulFwupdPortMs() - ulLastPoll) >= fwupdT_POLL_MS)) {
    if (prveSend("poll", (const char *)ptrNULL) eq_eq E_BOOL_TRUE) {
      xUdp.ulPolls++;
      ePollDue = E_BOOL_FALSE;
      ulLastPoll = ulFwupdPortMs();
    } else { ; }
  } else { ; }
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Vetel (a projekt veteli visszahivasabol)
 *----------------------------------------------------------------------------*/
void vFwupdUdpReceive(const uint8_t *puc_data, uint32_t ul_len) {
  uint32_t ul_KindEnd;
  uint32_t ul_DevEnd;
  const uint8_t *puc_Val;
  uint32_t ul_ValLen;
  E_BOOL_T e_Info;

  if ((puc_data eq_eq ptrNULL) or (ul_len < 8UL) or (prveIs(puc_data, 4UL, "FWU ") not_eq E_BOOL_TRUE)) { xUdp.ulFmtErr++; return; } else { ; }
  /* fajta */
  for (ul_KindEnd = 4UL; (ul_KindEnd < ul_len) and (puc_data[ul_KindEnd] not_eq (uint8_t)' '); ul_KindEnd++) { ; }
  if (prveIs(ptr(puc_data[4]), ul_KindEnd - 4UL, "info") eq_eq E_BOOL_TRUE) { e_Info = E_BOOL_TRUE; }
  else if (prveIs(ptr(puc_data[4]), ul_KindEnd - 4UL, "data") eq_eq E_BOOL_TRUE) { e_Info = E_BOOL_FALSE; }
  else { xUdp.ulFmtErr++; return; }
  if (ul_KindEnd >= ul_len) { xUdp.ulFmtErr++; return; } else { ; }
  /* <tipus>/<eszkozazonosito> */
  for (ul_DevEnd = ul_KindEnd + 1UL; (ul_DevEnd < ul_len) and (puc_data[ul_DevEnd] not_eq (uint8_t)' '); ul_DevEnd++) { ; }
  if (ul_DevEnd >= ul_len) { xUdp.ulFmtErr++; return; } else { ; }
  if ((eFwupdV2IdsOk() not_eq E_BOOL_TRUE) or (prveIsMe(ptr(puc_data[ul_KindEnd + 1UL]), ul_DevEnd - (ul_KindEnd + 1UL)) not_eq E_BOOL_TRUE)) {
    xUdp.ulNotMine++;
    return;
  } else { ; }
  puc_Val = ptr(puc_data[ul_DevEnd + 1UL]);
  ul_ValLen = ul_len - (ul_DevEnd + 1UL);
  xUdp.ulRx++;
  if (e_Info eq_eq E_BOOL_TRUE) { vFwupdV2Info(puc_Val, ul_ValLen); }
  else if (eFwupdV2Data(puc_Val, ul_ValLen) eq_eq E_FWUPD_V2_DATA_BUSY) { xUdp.ulBusy++; }
  else { ; }
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * A feladat
 *----------------------------------------------------------------------------*/
void vFwupdTransportTask(void) {
  vFwupdV2Step();
  /* a status kiment (st=reboot utan ekkor indul ujra); az UDP-nek nincs
   * nyugtaja, a datagram az elfogadasa utani lepesre a vonalon van */
  if (eStatusDoneDue eq_eq E_BOOL_TRUE) {
    eStatusDoneDue = E_BOOL_FALSE;
    vFwupdV2StatusDone();
  } else { ; }
  /* UDP-n a darabok utja mindig kesz */
  if ((eFwupdV2WantData() eq_eq E_BOOL_TRUE) and (eFwupdV2DlRunning() not_eq E_BOOL_TRUE)) { vFwupdV2DlReady(); } else { ; }
  /* kapcsolat nelkul nem kuldunk; ha visszajon, azonnal poll */
  if (eFwupdUdpPortIsReady() not_eq E_BOOL_TRUE) { ePollDue = E_BOOL_TRUE; return; } else { ; }
  if (eFwupdV2IdsOk() not_eq E_BOOL_TRUE) { return; } else { ; }
  prvvSendNext();
}
/*----------------------------------------------------------------------------*/

void vFwupdTransportAbort(void) {
  vFwupdCoreAbort("cmd");
}
/*----------------------------------------------------------------------------*/

const fwupd_udp_stat_t *pxFwupdUdpStat(void) {
  return ptr(xUdp);
}
/*----------------------------------------------------------------------------*/

void vFwupdTransportStatusText(fwupd_txt_t *px_txt) {
  vFwupdV2StatusText(px_txt, (eFwupdV2DlRunning() eq_eq E_BOOL_TRUE) ? "/run" : "");
  vFwupdTxtStr(px_txt, "\r\nudp="); vFwupdTxtStr(px_txt, (eFwupdUdpPortIsReady() eq_eq E_BOOL_TRUE) ? "up" : "down");
  vFwupdTxtStr(px_txt, " rx="); vFwupdTxtDec(px_txt, xUdp.ulRx);
  vFwupdTxtStr(px_txt, " ufmterr="); vFwupdTxtDec(px_txt, xUdp.ulFmtErr);
  vFwupdTxtStr(px_txt, " notmine="); vFwupdTxtDec(px_txt, xUdp.ulNotMine);
  vFwupdTxtStr(px_txt, " ubusy="); vFwupdTxtDec(px_txt, xUdp.ulBusy);
  vFwupdTxtStr(px_txt, " polls="); vFwupdTxtDec(px_txt, xUdp.ulPolls);
  vFwupdTxtStr(px_txt, " txfail="); vFwupdTxtDec(px_txt, xUdp.ulTxFail);
}
/*----------------------------------------------------------------------------*/

/* Egyszer, indulaskor; a kapcsolatnak meg nem kell elnek lennie. Hamis, ha a
 * kapcsolat nem fogad akkora datagramot, amekkora darabot elfogadnank. */
E_BOOL_T eFwupdTransportInit(void) {
  vFwupdV2Init();
  vFwupdCoreSetQuietFn(eFwupdUdpPortIsIdle);
  vFwupdCoreSetStepDoneFn(prvvStepDone);
  ePollDue = E_BOOL_TRUE;
  ulLastPoll = ulFwupdPortMs();
  eStatusDoneDue = E_BOOL_FALSE;
  return ((fwupdudpDATA_MAX <= ulFwupdUdpPortRxMax()) and (fwupdudpINFO_MAX <= ulFwupdUdpPortRxMax())) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/
