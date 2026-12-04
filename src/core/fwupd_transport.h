#ifndef FWUPD_TRANSPORT_H
#define FWUPD_TRANSPORT_H

/*------------------------------------------------------------------------------
 * A szallitas kozos felulete (D-004): egy buildben egy szallitas
 * (src/transport/<t>/) valositja meg; a platformport (pl.
 * src/port/mysc/fwupd_mysc.c) csak ezeket hivja.
 *
 * Hasznalat: indulaskor egyszer eFwupdTransportInit(), utana a
 * vFwupdTransportTask() rendszeresen a platform feladatabol.
 *----------------------------------------------------------------------------*/

#include "fwupd_defs.h"
#include "fwupd_util.h"

/* Egyszer, indulaskor; a kapcsolatnak meg nem kell elnek lennie. Hamis, ha a
 * kapcsolat nem fogad akkora uzenetet, amekkora darabot a beallitas enged
 * (fwupdCHUNK_MAX). */
E_BOOL_T eFwupdTransportInit(void);
/* Rendszeresen, a platform feladatabol: a mag lepese es a jelentesek. */
void vFwupdTransportTask(void);
/* A folyo letoltes megszakitasa (konzolparancs). */
void vFwupdTransportAbort(void);
/* Allapot a konzolhoz (tobb sor, CR LF-fel elvalasztva). */
void vFwupdTransportStatusText(fwupd_txt_t *px_txt);

#endif /* not defined FWUPD_TRANSPORT_H */
