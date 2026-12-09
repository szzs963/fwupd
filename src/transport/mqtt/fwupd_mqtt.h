#ifndef FWUPD_MQTT_H
#define FWUPD_MQTT_H

/*------------------------------------------------------------------------------
 * Szallitas: a darabprotokoll 2. valtozata MQTT-n (docs/protokoll_mqtt.md) a v2-
 * menet (src/core/fwupd_v2.c) es az MQTT-kapcsolat (fwupd_mqtt_port.h, a
 * projekt adja) kozott: a topicok, a data-feliratkozas es a kuldes.
 *
 * A kozos szallitasi feluletet (fwupd_transport.h, D-004) valositja meg; a
 * platformport (pl. src/port/mysc/fwupd_mysc.c) azon at hivja.
 *----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Global
 *----------------------------------------------------------------------------*/
#include "fwupd_defs.h"
#include "fwupd_util.h"
#include "fwupd_v2.h"
#include "fwupd_transport.h"
#include "fwupd_core.h"
#include "fwupd_port.h"
#include "fwupd_mqtt_port.h"

#ifdef THIS_IS_FWUPD_MQTT
/*------------------------------------------------------------------------------
 * Constants
 *----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/
/* topicok: <gyoker>/<tipus>/... */
static char caTopicInfo[16UL + (sizeof fwupdTOPIC_ROOT) + (sizeof fwupdTYPE)];
static char caTopicReq[16UL + (sizeof fwupdTOPIC_ROOT) + (sizeof fwupdTYPE)];
static char caTopicData[16UL + (sizeof fwupdTOPIC_ROOT) + (sizeof fwupdTYPE)];
static char caTopicStatus[16UL + (sizeof fwupdTOPIC_ROOT) + (sizeof fwupdTYPE) + fwupdDEVICE_ID_MAX];
static fwupd_mqtt_sub_t xSubInfo;
static fwupd_mqtt_sub_t xSubData;

/* a data-feliratkozas */
static E_BOOL_T eDataSubAdded;   /* a feliratkozas kerve (ujrahivasa felesleges) */
static uint32_t ulSubTime;

/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
static void prvvStatusDone(uint32_t ul_result);
static E_BOOL_T prveBuildStatusTopic(void);
static void prvvSend(void);
static void prvvOnInfo(const char* pc_topic, const uint8_t* puc_data, uint32_t ul_len);
static void prvvOnData(const char* pc_topic, const uint8_t* puc_data, uint32_t ul_len);
static void prvvStopSub(void);
void vFwupdTransportTask(void);
void vFwupdTransportAbort(void);
const fwupd_v2_stat_t* pxFwupdMqttStat(void);
void vFwupdTransportStatusText(fwupd_txt_t* px_txt);
E_BOOL_T eFwupdTransportInit(void);

#endif /* defined THIS_IS_FWUPD_MQTT */

#ifndef THIS_IS_FWUPD_MQTT
/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
/* A szamlalok (a v2-menete; a konzol a vFwupdTransportStatusText()-en at
 * latja oket). */
const fwupd_v2_stat_t* pxFwupdMqttStat(void);

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/

#endif /* not defined THIS_IS_FWUPD_MQTT */

#endif /* not defined FWUPD_MQTT_H */
