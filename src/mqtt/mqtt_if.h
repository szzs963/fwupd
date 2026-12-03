#ifndef MQTT_IF_H
#define MQTT_IF_H

/*------------------------------------------------------------------------------
 * MQTT-felulet: amit a fwupd (es az alkalmazas) egy MQTT-klienstol ker.
 *
 * Modemenkent egy megvalositas (src/modem/<modem>/), a projekt pontosan egyet
 * fordit be. A megvalositas tartja a kapcsolatot (kapcsolodas, a feliratkozasok
 * ujra felvetele ujrakapcsolodaskor); a topicokat es a tartalmat a hivo adja.
 *
 * A visszahivasok a megvalositas feladatabol jonnek (kooperativ utemezes): a
 * vReceive ne blokkoljon; az adat csak a hivas idejere ervenyes.
 *----------------------------------------------------------------------------*/

#include "fwupd_defs.h"

/* Feliratkozas: a hivo tolti ki es regisztralja; a pcFilter es a visszahivas
 * a regisztracio utan nem valtozhat. */
typedef struct mqttif_sub mqttif_sub_t;
struct mqttif_sub {
  const char *pcFilter;  /* " \ es vezerlokarakter nelkul */
  uint8_t ucQos;         /* 0 vagy 1 */
  void (*vReceive)(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len);
  /* a megvalositas tolti */
  E_BOOL_T eConfirmed;   /* a broker elfogadta (a kapcsolat megszunesekor torlodik) */
  uint32_t ulResult;     /* az utolso feliratkozas eredmenye (a megvalositas kodja) */
  mqttif_sub_t *pxNext;
};

/* A kuldes eredmenye: 0 = QoS 1-nel a broker nyugtazta, QoS 0-nal a modem
 * atvette; mas: a megvalositas hibakodja. */
typedef void (*mqttif_pub_done_t)(uint32_t ul_result);

void vMqttIfAddSubscribe(mqttif_sub_t *px_sub);
void vMqttIfRemoveSubscribe(mqttif_sub_t *px_sub);
/* Egyszerre egy kuldes: E_BOOL_FALSE, ha az elozo meg tart, vagy nincs kapcsolat. */
E_BOOL_T eMqttIfPublish(const char *pc_topic, const uint8_t *puc_data, uint32_t ul_len, uint8_t uc_qos, E_BOOL_T e_retain, mqttif_pub_done_t v_done);
E_BOOL_T eMqttIfIsConnected(void);
/* Igaz, ha a modem csendes (nincs folyo parancs, kuldes, vetel): ekkor a
 * flash-torles alatti allas a legkevesbe art. */
E_BOOL_T eMqttIfIsIdle(void);
const char *pcMqttIfGetClientId(void);
/* A legnagyobb fogadhato uzenet (bajt). */
uint32_t ulMqttIfRxMax(void);

#endif /* not defined MQTT_IF_H */
