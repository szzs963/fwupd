#ifndef FWUPD_MQTT_PORT_H
#define FWUPD_MQTT_PORT_H

/*------------------------------------------------------------------------------
 * Az MQTT-szallitas portja: amit a szallitas (fwupd_mqtt.c) egy MQTT-
 * kapcsolattol ker (D-001).
 *
 * Az MQTT-kapcsolat a projekte, nem a fwupd-e: a projekt valositja meg ezeket
 * a fuggvenyeket a sajat MQTT-klienseire (pl. MasterGood: a WAN-kartya kezeloje,
 * szzs_sw_eth_ksz8863_wan_host). A kapcsolat tartasa (kapcsolodas, a
 * feliratkozasok ujrafelvetele ujrakapcsolodaskor) a megvalositase; a
 * topicokat es a tartalmat a szallitas adja.
 *
 * A visszahivasok a megvalositas feladatabol jonnek (kooperativ utemezes): a
 * vReceive ne blokkoljon; az adat csak a hivas idejere ervenyes.
 *----------------------------------------------------------------------------*/

#include "fwupd_defs.h"

/* Feliratkozas: a szallitas tolti ki es regisztralja; a pcFilter es a
 * visszahivas a regisztracio utan nem valtozik. */
typedef struct fwupd_mqtt_sub fwupd_mqtt_sub_t;
struct fwupd_mqtt_sub {
  const char *pcFilter;  /* " \ es vezerlokarakter nelkul */
  uint8_t ucQos;         /* 0 vagy 1 */
  void (*vReceive)(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len);
  void *pvImpl;          /* a megvalositas sajat adata (pl. a kliens feliratkozasa) */
};

/* A kuldes eredmenye: 0 = QoS 1-nel a broker nyugtazta, QoS 0-nal a kliens
 * atvette; mas: a megvalositas hibakodja. */
typedef void (*fwupd_mqtt_pub_done_t)(uint32_t ul_result);

void vFwupdMqttPortSubscribe(fwupd_mqtt_sub_t *px_sub);
void vFwupdMqttPortUnsubscribe(fwupd_mqtt_sub_t *px_sub);
/* Igaz, ha a broker a feliratkozast elfogadta (a kapcsolat megszunesekor
 * hamis lesz, az ujrafelvetel utan ujra igaz). */
E_BOOL_T eFwupdMqttPortIsSubscribed(const fwupd_mqtt_sub_t *px_sub);
/* Egyszerre egy kuldes: E_BOOL_FALSE, ha az elozo meg tart, vagy nincs kapcsolat. */
E_BOOL_T eFwupdMqttPortPublish(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len, uint8_t uc_qos, E_BOOL_T e_retain, fwupd_mqtt_pub_done_t v_done);
E_BOOL_T eFwupdMqttPortIsConnected(void);
/* Igaz, ha a kapcsolat csendes (nincs folyo parancs, kuldes, vetel): ekkor a
 * flash-torles alatti allas a legkevesbe art. */
E_BOOL_T eFwupdMqttPortIsIdle(void);
/* A legnagyobb fogadhato uzenet (bajt). */
uint32_t ulFwupdMqttPortRxMax(void);

#endif /* not defined FWUPD_MQTT_PORT_H */
