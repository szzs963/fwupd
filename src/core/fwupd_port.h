#ifndef FWUPD_PORT_H
#define FWUPD_PORT_H

/*------------------------------------------------------------------------------
 * Portolasi reteg: amit a mag es a szallitas az eszkoztol ker.
 *
 * Minden eszkoz egyszer valositja meg (mysc-es eszkoz: src/port/mysc/).
 * A hosszu muveletek (torles, iras, a kep-azonosito ellenorzese) lepesenkent
 * futnak: E_FWUPD_RES_BUSY-t adnak, amig tartanak, es a mag ujra hivja oket
 * ugyanazokkal a parameterekkel.
 *
 * A tar (store): ahova az uj kep kerul (mysc: AppStore). Offset 0 a tar eleje.
 *----------------------------------------------------------------------------*/

#include "fwupd_defs.h"

typedef enum {
  E_FWUPD_RES_BUSY = 0,
  E_FWUPD_RES_OK,
  E_FWUPD_RES_ERR
} E_FWUPD_RES_T;

/* A tar torlese (az egesz, fwupdSTORE_SIZE). */
E_FWUPD_RES_T eFwupdPortErase(void);

/* Iras a tarba; a mag csak torolt teruletre ir, egyszer. */
E_FWUPD_RES_T eFwupdPortWrite(uint32_t ul_ofs, const uint8_t* puc_data, uint32_t ul_len);

/* Olvasas a tarbol (az iras es a torles utani allapot, cache nelkul). */
void vFwupdPortRead(uint32_t ul_ofs, uint8_t* puc_data, uint32_t ul_len);

/* A kep azonositojanak ellenorzese a tarban (az eszkoztipus szabalya, docs/
 * protokoll.md "A kep azonositoja"). OK: egyezik; ERR: nem. */
E_FWUPD_RES_T eFwupdPortCheckId(const uint8_t* puc_id, uint32_t ul_len);

/* A futo program azonositoja; E_BOOL_FALSE, ha nem ismert. */
E_BOOL_T eFwupdPortOwnId(uint8_t* puc_id);

/* Igaz, ha a tar indulaskor torlendo (mysc: a tarban a futo program all,
 * egy frissites utan). */
E_BOOL_T eFwupdPortStoreStale(void);

/* A tar ervenytelenitese indulaskor, a teljes torles helyett; csak a
 * fwupdSTALE_INVALIDATE-tel hivja a mag (D-011), mas portnak nem kell.
 * Utana a tar mar nem elavult (mysc: a tar eleje torolve, a bootloader nem
 * talalja a programinformacios tablat), es egy kesobbi eFwupdPortErase() az
 * egesz tarat torli. Lepesenkent, mint az eFwupdPortErase(). */
E_FWUPD_RES_T eFwupdPortInvalidateStore(void);

/* A futo program verzioja (szoveg, a st=run v= mezoje). */
const char* pcFwupdPortVersion(void);

/* Ed25519-ellenorzes (RFC 8032, pure), darabonkent toltve. */
void vFwupdPortSigStart(const uint8_t* puc_sig);
void vFwupdPortSigAdd(const uint8_t* puc_data, uint32_t ul_len);
E_BOOL_T eFwupdPortSigFinish(void);

/* Ido ms-ban (atfordulo szamlalo). */
uint32_t ulFwupdPortMs(void);

/* Ujrainditas: utana a bootloader telepiti a kepet. Nem ter vissza. */
void vFwupdPortReset(void);

#endif /* not defined FWUPD_PORT_H */
