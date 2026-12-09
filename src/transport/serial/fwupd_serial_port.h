#ifndef FWUPD_SERIAL_PORT_H
#define FWUPD_SERIAL_PORT_H

/*------------------------------------------------------------------------------
 * A soros szallitas portja: amit a szallitas (fwupd_serial.c) egy soros
 * vonaltol ker (D-006). A projekt valositja meg a sajat UART-jara (pl. a
 * MasterGood WAN-kartyan a USART6-ra).
 *
 * A hivasok a fwupd feladatabol jonnek (kooperativ utemezes), egyik sem
 * blokkolhat.
 *----------------------------------------------------------------------------*/

#include "fwupd_defs.h"

/* A beerkezett bajtok kiolvasasa: legfeljebb ul_max bajt a puc_buf-ba; a
 * kiolvasott bajtok szama (0, ha nincs).
 * fwupdSERIAL_CLI mellett nem kell: a sorokat az FWU CLI-parancs adja at. */
uint32_t ulFwupdSerialPortRead(uint8_t *puc_buf, uint32_t ul_max);
/* Egy sor kuldese. A puffer a kuldes vegeig ervenyes marad (a szallitas nem
 * irja at, amig az eFwupdSerialPortTxDone() hamis). Hamis, ha az elozo kuldes
 * meg tart. */
E_BOOL_T eFwupdSerialPortSend(const uint8_t *puc_data, uint32_t ul_len);
/* Igaz, ha az utolso kuldes minden bajtja kiment a vonalra (F4: TC). A
 * torles csak ezutan kezdodhet (D-006). */
E_BOOL_T eFwupdSerialPortTxDone(void);

#endif /* not defined FWUPD_SERIAL_PORT_H */
