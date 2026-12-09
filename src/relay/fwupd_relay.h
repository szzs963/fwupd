#ifndef FWUPD_RELAY_H
#define FWUPD_RELAY_H

/*------------------------------------------------------------------------------
 * Kozvetito (D-005, D-006): a gazda (pl. RTUM, RTUC) egy kozvetitett eszkoz
 * (pl. a WAN-kartya) neveben szol a fw_server fele MQTT-n, es soros vonalon,
 * FWU-sorokban vezerli az eszkozt (docs/protokoll_serial.md).
 * A v2-uzeneteket szo szerint tovabbitja; a kepet nem tarolja, az alairast az
 * eszkoz ellenorzi.
 *
 * Felfele a gazda MQTT-portjat (fwupd_mqtt_port.h) hasznalja, a sajat
 * frissitessel kozosen; lefele a fwupd_relay_port.h-t.
 *
 * A projekt fwupd_config.h-jaban:
 *   fwupdRELAY_TYPE         a kozvetitett eszkoz tipusa (pl. "ethwan");
 *                           megadasa kapcsolja be a kozvetitot a mysc-es portban
 *   fwupdRELAY_DEVICE_ID()  az eszkozazonosito (alap: fwupdDEVICE_ID(), a gazda
 *                           fix IP-je; MasterGood: szzs_sys_mqtt_protocol 3.2.)
 *   fwupdRELAY_CHUNK_MAX    a legnagyobb darab (alap: fwupdCHUNK_MAX)
 * A topicok gyokere a gazdaeval kozos: fwupdTOPIC_ROOT (alap: "fw").
 * Az idok alaperteke a docs/protokoll_serial.md szerint (fwupdRELAY_T_*).
 *----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Global
 *----------------------------------------------------------------------------*/
#include "fwupd_defs.h"
#include "fwupd_util.h"
#include "fwupd_v2.h"
#include "fwupd_port.h"
#include "fwupd_mqtt_port.h"
#include "fwupd_relay_port.h"

#ifndef fwupdRELAY_TYPE
#error "fwupd: a kozvetitohoz a fwupdRELAY_TYPE kotelezo (fwupd_config.h)"
#endif
#ifndef fwupdRELAY_DEVICE_ID
#define fwupdRELAY_DEVICE_ID()  fwupdDEVICE_ID()
#endif
#ifndef fwupdRELAY_CHUNK_MAX
#define fwupdRELAY_CHUNK_MAX    (fwupdCHUNK_MAX)
#endif
#ifndef fwupdRELAY_T_RESP_MS
#define fwupdRELAY_T_RESP_MS    (500UL)
#endif
#ifndef fwupdRELAY_N_RETRY
#define fwupdRELAY_N_RETRY      (3UL)
#endif
#ifndef fwupdRELAY_T_BUSY_MS
#define fwupdRELAY_T_BUSY_MS    (200UL)
#endif
#ifndef fwupdRELAY_T_BUSY_MAX_MS
#define fwupdRELAY_T_BUSY_MAX_MS (10000UL)
#endif
#ifndef fwupdRELAY_T_REBOOT_MAX_MS
#define fwupdRELAY_T_REBOOT_MAX_MS (60000UL)  /* st=reboot utan eddig var a noid-ra (bootloader-masolas) */
#endif
#ifndef fwupdRELAY_T_INFO_MAX_MS
#define fwupdRELAY_T_INFO_MAX_MS (150000UL) /* a tarolt info eddig adhato tovabb (a szerver 60 s-onkent kuldi) */
#endif
#ifndef fwupdRELAY_T_POLL_MS
#define fwupdRELAY_T_POLL_MS    (1000UL)
#endif
#ifndef fwupdRELAY_DATA_SLOTS
#define fwupdRELAY_DATA_SLOTS   (2UL)      /* a tovabbitasra varo data-uzenetek */
#endif

typedef struct {
  uint32_t ulInfos;     /* MQTT-n kapott info */
  uint32_t ulDataRx;    /* MQTT-n kapott data (a kep darabja) */
  uint32_t ulDataDrop;  /* eldobott data (tele a sor, vagy mas kep) */
  uint32_t ulLines;     /* elkuldott kerdes (ismetles nelkul) */
  uint32_t ulReplies;   /* ervenyes valasz */
  uint32_t ulTimeouts;
  uint32_t ulBusy;
  uint32_t ulNoId;
  uint32_t ulBadLine;   /* rossz CRC vagy keret */
  uint32_t ulLost;      /* az eszkoz elveszett (N_RETRY vagy T_BUSY_MAX) */
  uint32_t ulPubs;      /* MQTT-re kuldott status es req */
  uint32_t ulTrunc;     /* csonka (el nem kuldott) uzenet */
} fwupd_relay_stat_t;

#ifdef THIS_IS_FWUPD_RELAY
/*------------------------------------------------------------------------------
 * Constants
 *----------------------------------------------------------------------------*/
/* egy data tartalma: a Base64 es a mezok */
#define fwupdrelayDATA_MAX    ((((fwupdRELAY_CHUNK_MAX + 2UL) / 3UL) * 4UL) + 64UL)
/* a leghosszabb sor: "FWU data " + data, vagy "FWU info " + info, + "*" + 8 + CR LF */
#define fwupdrelayLINE_MAX    (((fwupdrelayDATA_MAX > fwupdINFO_MAX) ? fwupdrelayDATA_MAX : fwupdINFO_MAX) + 24UL)
/* a kartya leghosszabb valasza (status vagy req) */
#define fwupdrelayMSG_MAX     (240UL + fwupdHW_ID_MAX + fwupdDEVICE_ID_MAX + (2UL * fwupdWIN_BYTES))
#define fwupdrelayREAD_STEP   (64UL)

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/
/* a kint levo kerdes fajtaja */
typedef enum {
  E_RELAY_Q_POLL = 0,
  E_RELAY_Q_ID,
  E_RELAY_Q_INFO,
  E_RELAY_Q_DATA
} E_RELAY_Q_T;

/* MQTT */
static char caTopicInfo[16UL + (sizeof fwupdTOPIC_ROOT) + (sizeof fwupdRELAY_TYPE)];
static char caTopicReq[16UL + (sizeof fwupdTOPIC_ROOT) + (sizeof fwupdRELAY_TYPE)];
static char caTopicData[16UL + (sizeof fwupdTOPIC_ROOT) + (sizeof fwupdRELAY_TYPE)];
static char caTopicStatus[16UL + (sizeof fwupdTOPIC_ROOT) + (sizeof fwupdRELAY_TYPE) + fwupdDEVICE_ID_MAX];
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
 * Prototypes
 *----------------------------------------------------------------------------*/
static uint32_t prvulSince(uint32_t ul_t);
static E_BOOL_T prveStartsWith(const uint8_t* puc_s, uint32_t ul_len, const char* pc_p);
static const char* prvpcField(const char* pc_msg, const char* pc_key);
static E_BOOL_T prveValIs(const char* pc_val, const char* pc_v);
static void prvvCopy(char* pc_dst, uint32_t ul_size, const uint8_t* puc_src, uint32_t ul_len);
static E_BOOL_T prveInfoFresh(void);
static void prvvDataClear(void);
static void prvvOnInfo(const char* pc_topic, const uint8_t* puc_data, uint32_t ul_len);
static void prvvOnData(const char* pc_topic, const uint8_t* puc_data, uint32_t ul_len);
static E_BOOL_T prveAsk(E_RELAY_Q_T e_q, const char* pc_kind, const char* pc_content, uint32_t ul_contentLen);
static void prvvResend(void);
static void prvvPatience(E_BOOL_T e_noLimit);
static void prvvDone(void);
static void prvvDataPop(void);
static void prvvOnStatus(const char* pc_msg);
static void prvvHandleLine(const uint8_t* puc_l, uint32_t ul_len);
static void prvvSerial(void);
static E_BOOL_T prveBuildStatusTopic(void);
static void prvvMqtt(void);
void vFwupdRelayTask(void);
const fwupd_relay_stat_t* pxFwupdRelayStat(void);
void vFwupdRelayStatusText(fwupd_txt_t* px_txt);
E_BOOL_T eFwupdRelayInit(void);

#endif /* defined THIS_IS_FWUPD_RELAY */

#ifndef THIS_IS_FWUPD_RELAY
/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
/* Indulaskor, az MQTT-kliens inditasa utan. Hamis, ha az MQTT-kliens nem
 * fogad akkora uzenetet, amekkora darabot a kozvetito tovabbit. */
E_BOOL_T eFwupdRelayInit(void);
void vFwupdRelayTask(void);
const fwupd_relay_stat_t* pxFwupdRelayStat(void);
/* Allapot a konzolhoz (tobb sor, CR LF-fel elvalasztva). */
void vFwupdRelayStatusText(fwupd_txt_t* px_txt);

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/

#endif /* not defined THIS_IS_FWUPD_RELAY */

#endif /* not defined FWUPD_RELAY_H */
