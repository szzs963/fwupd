#ifndef WANMQTT_H
#define WANMQTT_H

/*------------------------------------------------------------------------------
 * MQTT a WAN-kartyan (ETH_KSZ8863, sw_wan) at, AT-parancsokkal; az
 * MQTT-felulet (mqtt_if.h) megvalositasa.
 *
 * A parancsok es a menet: szzs_sw_eth_ksz8863_wan/docs/
 * sw_wan-felhasznaloi-kezikonyv.md 4-11. fejezet. Leiras: fwupd docs/sw_wan.md.
 *
 * A modul a kapcsolatot tartja (kapcsolodas, feliratkozasok, ujrakapcsolodas,
 * a kartya ujrainditasa); a topicokat es az uzenetek tartalmat az alkalmazas
 * adja: feliratkozast a vWanMqttAddSubscribe()-bal regisztral (es a
 * vWanMqttRemoveSubscribe()-bal szuntet meg), kuldeni az eWanMqttPublish()-sal kuld.
 *
 * A projekt adja (wanmqtt_config.h): az AT-port FIFO-it, a kliensazonosito
 * elotagjat es az UID-t, a kartya tapjanak kapcsolasat. A broker adatai:
 * mqtt_secret.h (git-ignoralt).
 *----------------------------------------------------------------------------*/

#include "mqtt_if.h"
#include "wanmqtt_config.h"

#if !defined(wanmqttRX_FIFO) || !defined(wanmqttTX_FIFO) || !defined(wanmqttCLIENT_PREFIX) \
    || !defined(wanmqttUID) || !defined(wanmqttPOWER_SET) || !defined(wanmqttPOWER_GET)
#error "wanmqtt: a wanmqtt_config.h hianyos (config/wanmqtt_config.h.example)"
#endif

/* A kartya hatarai (kezikonyv 1. es 8. fejezet) */
#define wanmqttPAYLOAD_MAX  (2048U)
#define wanmqttTOPIC_MAX    (128U)
#define wanmqttSUB_MAX      (4U)
#define wanmqttID_MAX       (31U)
#define wanmqttHOST_MAX     (63U)

#define wanmqttKEEPALIVE_S    (60U)

/* Idok */
#define wanmqttT_CMD_MS        (2000UL)   /* valaszido (OK / hiba) parancsonkent */
#define wanmqttT_POWERUP_MS    (1000UL)   /* a kartya bekapcsolasa utan */
#define wanmqttT_ALIVE_MS      (250UL)    /* AT ismetles */
#define wanmqttT_ALIVE_MAX_MS  (10000UL)  /* ennyi ideig probaljuk az AT-t */
#define wanmqttT_NOTREADY_MS   (500UL)    /* +CME ERROR: 114 utan ujra */
#define wanmqttT_URC_MS        (35000UL)  /* +SXMQOPEN / CONN / SUB / PUB eredmenye */
#define wanmqttT_PROMPT_GAP_MS (4UL)      /* a '>' utan ennyit varunk az adattal */
#define wanmqttT_BACKOFF_MIN_MS (2000UL)  /* ujrakapcsolodas: 2 s-tol duplazva... */
#define wanmqttT_BACKOFF_MAX_MS (60000UL) /* ...60 s-ig */
#define wanmqttT_CARD_OFF_MS   (2000UL)   /* a kartya ujrainditasakor ennyi ideig tap nelkul */
#define wanmqttT_NOCONN_MS     (15UL * 60UL * 1000UL) /* ennyi kapcsolat nelkuli ido utan a kartya ujrainditasa */
#define wanmqttDEAD_RESETS_MAX (3UL)      /* ennyi egymas utani "nema kartya" ujrainditas utan rendszer-reset */
#define wanmqttT_BIN_MS        (1000UL)   /* egy +SXMQRECV adatresze ennyi ido alatt beer (2 KB: ~180 ms) */
#define wanmqttT_UNS_RETRY_MS  (2000UL)   /* sikertelen leiratkozas utan ujra */
#define wanmqttUNS_TRIES       (3U)       /* ennyiszer probaljuk; utana a kovetkezo kapcsolodas torli */

/* Az eredmenyek (a publish visszahivasa, az allapotsor): 0-11 a kartya
 * kodjai (kezikonyv 8. es 10. fejezet), a tobbi a sajatunk. */
#define wanmqttRES_OK          (0UL)
#define wanmqttRES_LOST        (1000UL)   /* a kapcsolat megszakadt, mielott eredmeny jott */
#define wanmqttRES_TIMEOUT     (1001UL)   /* nem jott eredmeny wanmqttT_URC_MS alatt */
#define wanmqttRES_CME_BASE    (1100UL)   /* + a +CME ERROR kodja */
#define wanmqttRES_NONE        (0xffffffffUL)
#define wanmqttCME_NOCONN      (130UL)    /* +CME ERROR: 130 -- nincs MQTT-kapcsolat */

#define wanmqttLINE_MAX        (200U)     /* +SXMQRECV: 0,"<128>",<hossz> is elfer */

#define wanmqttTHREAD_ID_CMD_MQTT  (wanmqttTHREAD_ID_BASE bitor 0x01U)

/* Feliratkozas: lasd mqtt_if.h */
typedef mqttif_sub_t wanmqtt_sub_t;

/* A kuldes eredmenye: 0 = QoS 1-nel a broker nyugtazta, QoS 0-nal a TCP atvette;
 * 2 = nem jott nyugta (nem biztos, hogy nem ert celba); egyebkent wanmqttRES_*. */
typedef mqttif_pub_done_t wanmqtt_pub_done_t;

typedef enum {
  E_WANMQTT_OFF = 0,     /* a WAN-kartya tapja ki */
  E_WANMQTT_START,       /* varakozas a bekapcsolas utan, a bemenet uritese */
  E_WANMQTT_ALIVE,       /* AT, amig OK */
  E_WANMQTT_SETUP,       /* AT+SXNET=1, AT+SXMQCLOSE=0, AT+SXNET? */
  E_WANMQTT_WAITNET,     /* +SXNET: 1 vagy 3-ra var */
  E_WANMQTT_OPEN,        /* AT+SXMQOPEN */
  E_WANMQTT_CONN,        /* AT+SXMQCONN */
  E_WANMQTT_SUB,         /* AT+SXMQSUB feliratkozasonkent */
  E_WANMQTT_UNS,         /* AT+SXMQUNS a megszuntetett feliratkozasokra */
  E_WANMQTT_RUN,         /* kapcsolodva */
  E_WANMQTT_BACKOFF,     /* varakozas az ujrakapcsolodas elott */
  E_WANMQTT_CARDOFF,     /* a kartya ujrainditasa: tap ki */
  E_WANMQTT_NOHOST       /* nincs mqtt_secret.h: nem kapcsolodunk */
} E_WANMQTT_STATE_T;

typedef enum {
  E_WANMQTT_RESP_NONE = 0,
  E_WANMQTT_RESP_OK,
  E_WANMQTT_RESP_ERROR,   /* ERROR vagy +CME ERROR: <n> */
  E_WANMQTT_RESP_PROMPT,  /* '>' */
  E_WANMQTT_RESP_TIMEOUT
} E_WANMQTT_RESP_T;

typedef enum {
  E_WANMQTT_PUB_IDLE = 0,
  E_WANMQTT_PUB_REQ,      /* kerve, a parancs meg nem ment ki */
  E_WANMQTT_PUB_PROMPT,   /* a parancs kint, '>'-re var */
  E_WANMQTT_PUB_DATA,     /* az adat megy */
  E_WANMQTT_PUB_OK,       /* OK-ra var */
  E_WANMQTT_PUB_RESULT    /* +SXMQPUB-ra var */
} E_WANMQTT_PUB_T;

#ifdef THIS_IS_WANMQTT
/*------------------------------------------------------------------------------
 * Constants
 *----------------------------------------------------------------------------*/
static const char strWanMqttTaskName[] = "WANMQTT";
static const char strCmdMqttName[] = "MQTT";
static const char strCmdMqttDesc[] = "MQTT over the WAN card";
static const char strCmdMqttHelp[] = "MQTT                   : status\r\n"
                                     "MQTT RESTART           : reconnect from the beginning\r\n"
                                     "MQTT CARD              : power-cycle the WAN card\r\n"
                                     "MQTT PUB <topic> <txt> : publish (QoS 1), for testing\r\n"
                                     "MQTT SUB <filter>      : subscribe (QoS 1), for testing\r\n"
                                     "MQTT UNSUB             : unsubscribe the test filter";
static const char strWanMqttCrLf[] = "\r\n";
static const char * const pcaWanMqttStateName[] = {
  "off", "start", "alive", "setup", "waitnet", "open", "conn", "sub", "uns", "run", "backoff", "cardoff", "nohost"
};

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/
static sys_task_t xTaskWanMqtt;
static cli_cmd_t xCliCmdMqtt;

static E_WANMQTT_STATE_T eState;
static uint32_t ulStateTime;
static UBaseType_t uyStep;
static E_BOOL_T eRestartReq;
static E_BOOL_T eCardResetReq;

/* parancs */
static E_BOOL_T eCmdPending;
static E_WANMQTT_RESP_T eResp;
static uint32_t ulRespErrCode;
static uint32_t ulCmdTime;
static uint32_t ulPromptTime;

/* vetel */
static char caLine[wanmqttLINE_MAX + 1U];
static UBaseType_t uyLineLen;
static E_BOOL_T eLineEndCr;
static E_BOOL_T eSkipLf;
static uint32_t ulBinRemain;
static uint32_t ulBinIdx;
static uint32_t ulBinLen;
static E_BOOL_T eBinActive;   /* +SXMQRECV keret: a fejlec utan a zaro <CR><LF>-ig */
static UBaseType_t uyBinTrail; /* a zaro <CR><LF>-bol ennyi jott meg */
static uint32_t ulBinStart;
static char caRxTopic[wanmqttTOPIC_MAX + 1U];
static uint8_t ucaRxData[wanmqttPAYLOAD_MAX];

/* a kartya ertesitesei */
static int32_t lNet;
static int32_t lPath;
static uint32_t ulUrcOpen;   /* wanmqttRES_NONE, amig nem jott */
static uint32_t ulUrcConn;
static uint32_t ulUrcSub;
static uint16_t usUrcSubId;
static uint32_t ulUrcUns;
static uint16_t usUrcUnsId;
static uint32_t ulUrcPub;

/* kapcsolat */
static char caClientId[wanmqttID_MAX + 1U];
static uint32_t ulBackoffMs;
static uint32_t ulNoConnSince;
static uint16_t usMsgId;
static wanmqtt_sub_t *pxSubList;
static wanmqtt_sub_t *pxSubCur;
/* leiratkozasra varo szurok (masolat: a hivo a szuro szoveget ujra hasznalhatja) */
static char caaUnsFilter[wanmqttSUB_MAX][wanmqttTOPIC_MAX + 1U];
static UBaseType_t uyUnsCount;
static UBaseType_t uyUnsTries;
static uint32_t ulUnsRetryAt;

/* kuldes (egyszerre egy) */
static E_WANMQTT_PUB_T ePub;
static char caPubTopic[wanmqttTOPIC_MAX + 1U];
static uint8_t ucaPubData[wanmqttPAYLOAD_MAX];
static uint32_t ulPubLen;
static uint32_t ulPubSent;
static uint8_t ucPubQos;
static E_BOOL_T ePubRetain;
static uint16_t usPubId;
static uint32_t ulPubTime;
static wanmqtt_pub_done_t vPubDone;
static E_BOOL_T eNoConnSeen;  /* egy kuldes 130-cal bukott: a kapcsolat elveszett */

/* statisztika (MQTT parancs) */
static uint32_t ulConnects;
static uint32_t ulFails;
static uint32_t ulLastRes;
static uint32_t ulLastErrCode;
static E_WANMQTT_STATE_T eFailedIn;
static uint32_t ulCardResets;
static uint32_t ulDeadResets;
static uint32_t ulRdyCount;
static uint32_t ulPathChanges;
static uint32_t ulDropTotal;
static uint32_t ulLostCount;
static uint32_t ulPubOk;
static uint32_t ulPubFail;
static uint32_t ulLastPubRes;
static uint32_t ulRxCount;
static uint32_t ulRxBadTo;    /* hibas keret: a hossz nem telt be wanmqttT_BIN_MS alatt */
static uint32_t ulRxBadTrail; /* hibas keret: nem CR LF zarja */
static uint32_t ulUnsDone;
static uint32_t ulLastUnsRes;
static uint32_t ulConnectedSince;

/* a konzolos proba */
static wanmqtt_sub_t xTestSub;
static char caTestFilter[wanmqttTOPIC_MAX + 1U];
static char caTestTopic[wanmqttTOPIC_MAX + 1U];
static uint8_t ucaTestData[48];
static uint32_t ulTestLen;
static uint32_t ulTestRx;

/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
threadSTATIC_FUNCTION(prveCliCmdMqtt(UBaseType_t uy_argc, char *pca_argv[], cli_cmd_vars_t *px_vars));
void vWanMqttAddSubscribe(wanmqtt_sub_t *px_sub);
void vWanMqttRemoveSubscribe(wanmqtt_sub_t *px_sub);
E_BOOL_T eWanMqttPublish(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len, uint8_t uc_qos, E_BOOL_T e_retain, wanmqtt_pub_done_t v_done);
E_BOOL_T eWanMqttIsConnected(void);
E_BOOL_T eWanMqttIsIdle(void);
const char *pcWanMqttGetClientId(void);
E_BOOL_T eWanMqttInitialize(void);
E_BOOL_T eWanMqttPostInitialize(void);

#endif /* defined THIS_IS_WANMQTT */

#ifndef THIS_IS_WANMQTT
/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
void vWanMqttAddSubscribe(wanmqtt_sub_t *px_sub);
void vWanMqttRemoveSubscribe(wanmqtt_sub_t *px_sub);
E_BOOL_T eWanMqttPublish(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len, uint8_t uc_qos, E_BOOL_T e_retain, wanmqtt_pub_done_t v_done);
E_BOOL_T eWanMqttIsConnected(void);
E_BOOL_T eWanMqttIsIdle(void);
const char *pcWanMqttGetClientId(void);
E_BOOL_T eWanMqttInitialize(void);
E_BOOL_T eWanMqttPostInitialize(void);

#endif /* not defined THIS_IS_WANMQTT */

#endif /* not defined WANMQTT_H */
