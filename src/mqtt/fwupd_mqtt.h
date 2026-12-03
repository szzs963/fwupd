#ifndef FWUPD_MQTT_H
#define FWUPD_MQTT_H

/*------------------------------------------------------------------------------
 * Szallitas: az MQTT-darabprotokoll 2. valtozata (docs/protokoll.md) a mag
 * (src/core) es az MQTT-felulet (mqtt_if.h) kozott.
 *
 * Hasznalat: a modem MQTT-megvalositasanak inditasa utan (a kliensazonosito
 * ekkor mar kesz) egyszer eFwupdMqttInit(), utana a vFwupdMqttTask()
 * rendszeresen (pl. a mysc feladatabol, src/port/mysc/fwupd_mysc.c).
 *----------------------------------------------------------------------------*/

#include "fwupd_defs.h"
#include "fwupd_util.h"

#define fwupdPROTO           "2"
#define fwupdINFO_MAX        (300UL)   /* a leghosszabb elfogadott info */

typedef struct {
  uint32_t ulInfos;    /* beerkezett info */
  uint32_t ulInfoErr;  /* nem ertelmezheto info */
  uint32_t ulRx;       /* beerkezett data */
  uint32_t ulFmtErr;   /* nem ertelmezheto data (mezok, Base64, hossz, index) */
  uint32_t ulCrcErr;
  uint32_t ulOther;    /* mas kep darabja (img) */
  uint32_t ulReqs;     /* elkuldott req */
  uint32_t ulTrunc;    /* csonka (el nem kuldott) req vagy status: hibas meretezes */
} fwupd_mqtt_stat_t;

E_BOOL_T eFwupdMqttInit(void);
void vFwupdMqttTask(void);
void vFwupdMqttAbort(void);
const fwupd_mqtt_stat_t *pxFwupdMqttStat(void);
/* Allapot a konzolhoz (tobb sor, CR LF-fel elvalasztva). */
void vFwupdMqttStatusText(fwupd_txt_t *px_txt);

#endif /* not defined FWUPD_MQTT_H */
