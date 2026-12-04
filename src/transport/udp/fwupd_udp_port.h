#ifndef FWUPD_UDP_PORT_H
#define FWUPD_UDP_PORT_H

/*------------------------------------------------------------------------------
 * Az UDP-szallitas portja: amit a szallitas (fwupd_udp.c) egy UDP-kapcsolattol
 * ker (D-004, D-008). A projekt valositja meg a sajat halozati retegere (pl. a
 * MasterGood LAN-kartyan egy projekthelyi lwIP-pcb-vel).
 *
 * A szerver cimet (IP, port) a megvalositas tudja; a szallitas csak a
 * szervernek kuld, es csak a szerver felol erkezo datagramot kapja meg.
 *
 * A vetel: a projekt a sajat vetelekor hivja a vFwupdUdpReceive()-et
 * (fwupd_udp.h), egy datagrammal; a szallitas a hivas alatt kimasolja vagy
 * feldolgozza, a puffer utana nem kell. A hivasok egyike sem blokkolhat
 * (kooperativ utemezes).
 *----------------------------------------------------------------------------*/

#include "fwupd_defs.h"

/* Egy datagram a szervernek. Hamis, ha most nem ment ki (nincs kapcsolat,
 * nincs puffer); a szallitas kesobb ujra probalja. Az adat a hivas idejere
 * ervenyes. */
E_BOOL_T eFwupdUdpPortSend(const uint8_t *puc_data, uint32_t ul_len);
/* Igaz, ha kuldhetunk: a link el, a sajat cim es a szerver cime ismert. */
E_BOOL_T eFwupdUdpPortIsReady(void);
/* Igaz, ha a torles egy lepese (a CPU allasa, F4: 1-2 s) most a legkevesbe
 * art (D-008). A mag minden csendre vart lepes elott hivja, legfeljebb
 * fwupdT_IDLEWAIT_MS-ig, utana barhogy torol. */
E_BOOL_T eFwupdUdpPortIsIdle(void);
/* A legnagyobb fogadhato datagram (bajt). */
uint32_t ulFwupdUdpPortRxMax(void);

/* Opcionalis: a torles egy csendre vart lepese utan (az allas vege). Csak ha
 * a fwupd_config.h-ban fwupdUDP_STEP_DONE 1. */
void vFwupdUdpPortEraseStepDone(void);

#endif /* not defined FWUPD_UDP_PORT_H */
