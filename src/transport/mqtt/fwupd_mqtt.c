#define THIS_IS_FWUPD_MQTT

#include "fwupd_defs.h"
#include "fwupd_mqtt.h"

/*------------------------------------------------------------------------------
 * Kuldes
 *----------------------------------------------------------------------------*/
static void prvvStatusDone(uint32_t ul_result) {
  (void)ul_result;
  vFwupdV2StatusDone();
}
/*----------------------------------------------------------------------------*/

/* A status topic: <gyoker>/<tipus>/<eszkozazonosito>/status, minden kuldes elott,
 * mert az eszkozazonosito futas kozben derulhet ki. Hamis, ha nem fer el. */
static E_BOOL_T prveBuildStatusTopic(void) {
  fwupd_txt_t x_Txt;

  vFwupdTxtInit(ptr(x_Txt), caTopicStatus, (uint32_t)(sizeof caTopicStatus));
  vFwupdTxtStr(ptr(x_Txt), fwupdTOPIC_ROOT "/" fwupdTYPE "/"); vFwupdTxtStr(ptr(x_Txt), fwupdDEVICE_ID()); vFwupdTxtStr(ptr(x_Txt), "/status");
  if (x_Txt.eOverflow eq_eq E_BOOL_TRUE) { vFwupdV2Trunc(); return E_BOOL_FALSE; } else { ; }
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

static void prvvSend(void) {
  const char *pc_Msg;

  if (eFwupdMqttPortIsConnected() not_eq E_BOOL_TRUE) { return; } else { ; }
  if (eFwupdV2IdsOk() not_eq E_BOOL_TRUE) { return; } else { ; }
  pc_Msg = pcFwupdV2Status();
  if (pc_Msg not_eq ptrNULL) {
    if (prveBuildStatusTopic() not_eq E_BOOL_TRUE) { vFwupdV2StatusSent(); return; } else { ; }
    if (eFwupdMqttPortPublish(caTopicStatus, (const uint8_t *)pc_Msg, ulFwupdStrLen(pc_Msg), 0U, E_BOOL_FALSE, prvvStatusDone) eq_eq E_BOOL_TRUE) {
      vFwupdV2StatusSent();
    } else { ; }
    return;
  } else { ; }
  pc_Msg = pcFwupdV2Req();
  if (pc_Msg not_eq ptrNULL) {
    if (eFwupdMqttPortPublish(caTopicReq, (const uint8_t *)pc_Msg, ulFwupdStrLen(pc_Msg), 1U, E_BOOL_FALSE, (fwupd_mqtt_pub_done_t)ptrNULL) eq_eq E_BOOL_TRUE) {
      vFwupdV2ReqSent();
    } else { ; }
  } else { ; }
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Visszahivasok (az MQTT-kliens feladatabol)
 *----------------------------------------------------------------------------*/
static void prvvOnInfo(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len) {
  (void)pc_topic;
  vFwupdV2Info(puc_data, ul_len);
}
/*----------------------------------------------------------------------------*/

/* Foglalt darabpuffernel a darab elvesz; a kovetkezo req ujrakeri. */
static void prvvOnData(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len) {
  (void)pc_topic;
  (void)eFwupdV2Data(puc_data, ul_len);
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * A feladat
 *----------------------------------------------------------------------------*/
static void prvvStopSub(void) {
  if (eDataSubAdded eq_eq E_BOOL_TRUE) { vFwupdMqttPortUnsubscribe(ptr(xSubData)); } else { ; }
  eDataSubAdded = E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

void vFwupdTransportTask(void) {
  vFwupdV2Step();

  /* A data-feliratkozas a mag allapotat koveti: letoltes kozben kell, kulonben nem. */
  if (eFwupdV2WantData() eq_eq E_BOOL_TRUE) {
    if (eDataSubAdded not_eq E_BOOL_TRUE) {
      if (eFwupdMqttPortIsConnected() eq_eq E_BOOL_TRUE) {
        vFwupdMqttPortSubscribe(ptr(xSubData));
        eDataSubAdded = E_BOOL_TRUE;
        ulSubTime = ulFwupdPortMs();
      } else { ; }
    }
    else if (eFwupdV2DlRunning() not_eq E_BOOL_TRUE) {
      if (eFwupdMqttPortIsSubscribed(ptr(xSubData)) eq_eq E_BOOL_TRUE) { vFwupdV2DlReady(); }
      else if ((ulFwupdPortMs() - ulSubTime) >= fwupdT_SUBWAIT_MS) { vFwupdCoreAbort("sub"); prvvStopSub(); }
      else { ; }
    } else { ; }
  }
  else if (eDataSubAdded eq_eq E_BOOL_TRUE) { prvvStopSub(); }
  else { ; }

  prvvSend();
}
/*----------------------------------------------------------------------------*/

void vFwupdTransportAbort(void) {
  vFwupdCoreAbort("cmd");
}
/*----------------------------------------------------------------------------*/

const fwupd_v2_stat_t *pxFwupdMqttStat(void) {
  return pxFwupdV2Stat();
}
/*----------------------------------------------------------------------------*/

void vFwupdTransportStatusText(fwupd_txt_t *px_txt) {
  const char *pc_Flag;

  if (eFwupdV2DlRunning() eq_eq E_BOOL_TRUE) { pc_Flag = "/run"; }
  else if (eDataSubAdded eq_eq E_BOOL_TRUE) { pc_Flag = "/sub"; }
  else { pc_Flag = ""; }
  vFwupdV2StatusText(px_txt, pc_Flag);
}
/*----------------------------------------------------------------------------*/

/* Egyszer, indulaskor; az MQTT-kapcsolatnak meg nem kell elnek lennie. */
E_BOOL_T eFwupdTransportInit(void) {
  fwupd_txt_t x_Txt;

  vFwupdV2Init();
  vFwupdCoreSetQuietFn(eFwupdMqttPortIsIdle);
  eDataSubAdded = E_BOOL_FALSE;
  /* topicok */
  vFwupdTxtInit(ptr(x_Txt), caTopicInfo, (uint32_t)(sizeof caTopicInfo)); vFwupdTxtStr(ptr(x_Txt), fwupdTOPIC_ROOT "/" fwupdTYPE "/info");
  vFwupdTxtInit(ptr(x_Txt), caTopicReq, (uint32_t)(sizeof caTopicReq)); vFwupdTxtStr(ptr(x_Txt), fwupdTOPIC_ROOT "/" fwupdTYPE "/req");
  vFwupdTxtInit(ptr(x_Txt), caTopicData, (uint32_t)(sizeof caTopicData)); vFwupdTxtStr(ptr(x_Txt), fwupdTOPIC_ROOT "/" fwupdTYPE "/data");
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
