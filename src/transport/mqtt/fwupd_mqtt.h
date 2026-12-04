#ifndef FWUPD_MQTT_H
#define FWUPD_MQTT_H

/*------------------------------------------------------------------------------
 * Szallitas: a darabprotokoll 2. valtozata MQTT-n (docs/protokoll.md) a v2-
 * menet (src/core/fwupd_v2.c) es az MQTT-kapcsolat (fwupd_mqtt_port.h, a
 * projekt adja) kozott: a topicok, a data-feliratkozas es a kuldes.
 *
 * A kozos szallitasi feluletet (fwupd_transport.h, D-004) valositja meg; a
 * platformport (pl. src/port/mysc/fwupd_mysc.c) azon at hivja.
 *----------------------------------------------------------------------------*/

#include "fwupd_defs.h"
#include "fwupd_util.h"
#include "fwupd_v2.h"

/* A szamlalok (a v2-menete; a konzol a vFwupdTransportStatusText()-en at
 * latja oket). */
const fwupd_v2_stat_t *pxFwupdMqttStat(void);

#endif /* not defined FWUPD_MQTT_H */
