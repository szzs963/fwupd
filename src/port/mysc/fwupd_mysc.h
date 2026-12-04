#ifndef FWUPD_MYSC_H
#define FWUPD_MYSC_H

/*------------------------------------------------------------------------------
 * mysc-es illesztes: a portolasi reteg (flash, MD5, Ed25519, ido, reset) a
 * mysc-re, a fwupd feladata es az FW konzolparancs.
 *
 * A projektben: fwupd_config.h (fwupdMYSC, fwupdTYPE, fwupdSTORE_*), az
 * app_thread_id.h-ban fwupdTHREAD_ID_BASE, a fwupdPUBKEY_HEADER fejlec. Inditas:
 * a projekt kapcsolatanak inditasa utan eFwupdMyscInitialize(). A szallitast
 * a forditasba vett src/transport/<t>/ adja (fwupd_transport.h, D-004), a
 * kapcsolatot (pl. fwupd_mqtt_port.h) a projekt.
 *----------------------------------------------------------------------------*/

#include "fwupd_defs.h"

/* A futo program verzioja (st=run v=) */
#ifndef fwupdSW_VERSION
#define fwupdSW_VERSION       strgSwVersion
#endif

/* A kep elso ennyi bajtjaban keresi a bootloader a programinformacios tablat */
#define fwupdmyscTABLE_SEARCH (0x200UL)
/* Az azonosito (tabla-MD5) ellenorzesenek lepese */
#define fwupdmyscMD5_STEP     (4096UL)

#define fwupdTHREAD_ID_CMD_FW (fwupdTHREAD_ID_BASE bitor 0x01U)

E_BOOL_T eFwupdMyscInitialize(void);

#endif /* not defined FWUPD_MYSC_H */
