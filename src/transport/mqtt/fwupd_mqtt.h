#ifndef FWUPD_MQTT_H
#define FWUPD_MQTT_H

/*------------------------------------------------------------------------------
 * Szallitas: az MQTT-darabprotokoll 2. valtozata (docs/protokoll.md) a mag
 * (src/core) es az MQTT-kapcsolat (fwupd_mqtt_port.h, a projekt adja) kozott.
 *
 * Hasznalat: indulaskor egyszer eFwupdMqttInit(), utana a vFwupdMqttTask()
 * rendszeresen (pl. a mysc feladatabol, src/port/mysc/fwupd_mysc.c).
 *
 * A projekt fwupd_config.h-jaban kotelezo (D-002), mindketto const char *-ot
 * ad, a [A-Za-z0-9_.-] halmazbol; amig valamelyik ures vagy hibas, sem status,
 * sem req nem megy ki:
 *   fwupdDEVICE_ID()  az eszkozazonosito: a status topicban es a req id=
 *                     mezojeben (MasterGood: a fix IP)
 *   fwupdHW_ID()      a hardverazonosito: a status hw= mezoje (D-003)
 *----------------------------------------------------------------------------*/

#include "fwupd_defs.h"
#include "fwupd_util.h"

#ifndef fwupdDEVICE_ID
#error "fwupd: a fwupdDEVICE_ID() kotelezo (fwupd_config.h, D-002)"
#endif
#ifndef fwupdHW_ID
#error "fwupd: a fwupdHW_ID() kotelezo (fwupd_config.h, D-002)"
#endif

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
