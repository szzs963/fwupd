#ifndef FWUPD_RELAY_PORT_H
#define FWUPD_RELAY_PORT_H

/*------------------------------------------------------------------------------
 * A kozvetito portja: amit a kozvetito (fwupd_relay.c) a gazda soros
 * vonalatol ker a kozvetitett eszkoz fele (D-005, D-006). A projekt
 * valositja meg (pl. RTUM/RTUC: UART5 a WAN-kartya USART6-ja fele).
 *
 * A hivasok a fwupd feladatabol jonnek (kooperativ utemezes), egyik sem
 * blokkolhat.
 *----------------------------------------------------------------------------*/

#include "fwupd_defs.h"

/* A beerkezett bajtok kiolvasasa: legfeljebb ul_max bajt; a szamuk. */
uint32_t ulFwupdRelayPortRead(uint8_t *puc_buf, uint32_t ul_max);
/* Egy sor kuldese; a puffer a kuldes vegeig ervenyes marad. Hamis, ha az
 * elozo kuldes meg tart. */
E_BOOL_T eFwupdRelayPortSend(const uint8_t *puc_data, uint32_t ul_len);
/* Igaz, ha az utolso kuldes minden bajtja kiment. */
E_BOOL_T eFwupdRelayPortTxDone(void);
/* Igaz: az eszkoz torolhet (a CPU-ja all, a beerkezo bajtjai elvesznek) vagy
 * a bootloadere masol; amig ujra hamissal nem hivjuk, a projekt ne kuldjon
 * neki mas forgalmat (WAN-kartya: AT a USART1-en), es a valaszok hianya miatt
 * ne inditsa ujra (WAN-kartya: a wanhost tapelvetele). A kozvetito ilyenkor
 * MQTT-re sem kuld. Legfeljebb T_BUSY_MAX, illetve T_REBOOT_MAX ideig tart. */
void vFwupdRelayPortHold(E_BOOL_T e_hold);

#endif /* not defined FWUPD_RELAY_PORT_H */
