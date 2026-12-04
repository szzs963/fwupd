#ifndef FWUPD_RELAY_H
#define FWUPD_RELAY_H

/*------------------------------------------------------------------------------
 * Kozvetito (D-005, D-006): a gazda (pl. RTUM, RTUC) egy kozvetitett eszkoz
 * (pl. a WAN-kartya) neveben szol a fw_server fele MQTT-n, es soros vonalon,
 * FWU-sorokban vezerli az eszkozt (docs/protokoll.md, "Soros keretezes").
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
 * Az idok alaperteke a docs/protokoll.md szerint (fwupdRELAY_T_*).
 *----------------------------------------------------------------------------*/

#include "fwupd_defs.h"
#include "fwupd_util.h"
#include "fwupd_v2.h"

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

/* Indulaskor, az MQTT-kliens inditasa utan. Hamis, ha az MQTT-kliens nem
 * fogad akkora uzenetet, amekkora darabot a kozvetito tovabbit. */
E_BOOL_T eFwupdRelayInit(void);
void vFwupdRelayTask(void);
const fwupd_relay_stat_t *pxFwupdRelayStat(void);
/* Allapot a konzolhoz (tobb sor, CR LF-fel elvalasztva). */
void vFwupdRelayStatusText(fwupd_txt_t *px_txt);

#endif /* not defined FWUPD_RELAY_H */
