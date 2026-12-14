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
 * kapcsolatot (pl. fwupd_mqtt_port.h) a projekt. Soros szallitas konzollal
 * kozos vonalon: fwupdSERIAL_CLI (az FWU CLI-parancs; a mysc CLI-jenek a
 * cli_cmd_vars_t pcLine / ulLineLen mezoje kell, es a cliCMD_ARRAY_SIZE
 * legalabb fwupdSERIAL_LINE_MAX + 2; a
 * soros port eFwupdSerialPortSend()-je a CLI TX FIFO-jaba irjon, kulonben a
 * valasz megelozheti a CLI "---"-jat). A vonal (pl. egy kozvetito fele) es
 * a konzol egyszerre: fwupdSERIAL_CLI_CMD (D-012); ugyanez az FWU parancs, a
 * szallitas a vonalrol is olvas, a valasz utjat az eFwupdSerialSrc() adja.
 *----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Global
 *----------------------------------------------------------------------------*/
#include "fwupd_defs.h"
#include "flash.h"
#include "hashes.h"
#include "ed25519.h"
#include "fwupd_port.h"
#include "fwupd_util.h"
#include "fwupd_transport.h"
#if defined(fwupdSERIAL_CLI) or defined(fwupdSERIAL_CLI_CMD)
#include "fwupd_serial.h"     /* eFwupdSerialLine(), fwupdSERIAL_LINE_MAX */
/* a CLI sorpufferebe a leghosszabb FWU-sor is beferjen, es a csonkolt sor
 * (ulLineLen = cliCMD_ARRAY_SIZE - 1) biztosan hosszabb legyen nala */
#if (cliCMD_ARRAY_SIZE < (fwupdSERIAL_LINE_MAX + 2UL))
#error "fwupd: fwupdSERIAL_CLI(_CMD): a cliCMD_ARRAY_SIZE (myscopts.h) legalabb fwupdSERIAL_LINE_MAX + 2"
#endif
#endif
#ifdef fwupdRELAY_TYPE
#include "fwupd_relay.h"      /* kozvetito (D-005): a projekt fwupd_config.h-ja kapcsolja be */
#endif

/* A futo program verzioja (st=run v=) */
#ifndef fwupdSW_VERSION
#define fwupdSW_VERSION       strgSwVersion
#endif

#ifdef THIS_IS_FWUPD_MYSC
/*------------------------------------------------------------------------------
 * Constants
 *----------------------------------------------------------------------------*/
/* a firmware-kepek alairo kulcsanak nyilvanos fele (static const tomb) */
#include fwupdPUBKEY_HEADER

/* A kep elso ennyi bajtjaban keresi a bootloader a programinformacios tablat */
#define fwupdmyscTABLE_SEARCH (0x200UL)
/* Az azonosito (tabla-MD5) ellenorzesenek lepese */
#define fwupdmyscMD5_STEP     (4096UL)

#define fwupdTHREAD_ID_CMD_FW (fwupdTHREAD_ID_BASE bitor 0x01U)

static const char strFwupdTaskName[] = "FWUPD";
static const char strCmdFwName[] = "FW";
static const char strCmdFwDesc[] = "firmware update";
static const char strCmdFwHelp[] = "FW               : status\r\n"
                                   "FW ABORT         : abort the download";
static const char strFwCrLf[] = "\r\n";
#if defined(fwupdSERIAL_CLI) or defined(fwupdSERIAL_CLI_CMD)
#define fwupdTHREAD_ID_CMD_FWU (fwupdTHREAD_ID_BASE bitor 0x02U)
static const char strCmdFwuName[] = "FWU";
static const char strCmdFwuDesc[] = "firmware update line (host)";
static const char strCmdFwuHelp[] = "FWU <kind> ...*<crc> : one line of the serial protocol, sent by the host";
#endif

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/
static sys_task_t xTaskFwupd;
static cli_cmd_t xCliCmdFw;
#if defined(fwupdSERIAL_CLI) or defined(fwupdSERIAL_CLI_CMD)
static cli_cmd_t xCliCmdFwu;
#endif

static hash_t xMd5;
static uint32_t ulIdStep;
static uint32_t ulIdPos;
static uint32_t ulTableIdx;
static uint32_t ulEraseAddr;     /* a kovetkezo torlendo szektor eleje; 0: nem torol */
static ed25519_verify_t xSigVer;

/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
static void prvvFlushDCache(void);
static E_FWUPD_RES_T prveThreadRes(E_THREAD_RET_T e_ret);
static uint32_t prvulSectorSize(uint32_t ul_addr);
static uint32_t prvulLe32(const uint8_t* puc_p);
static void prvvMd5Bytes(uint32_t ul_h0, uint32_t ul_h1, uint32_t ul_h2, uint32_t ul_h3, uint8_t* puc_out);
E_FWUPD_RES_T eFwupdPortErase(void);
E_FWUPD_RES_T eFwupdPortWrite(uint32_t ul_ofs, const uint8_t* puc_data, uint32_t ul_len);
void vFwupdPortRead(uint32_t ul_ofs, uint8_t* puc_data, uint32_t ul_len);
E_FWUPD_RES_T eFwupdPortCheckId(const uint8_t* puc_id, uint32_t ul_len);
E_BOOL_T eFwupdPortOwnId(uint8_t* puc_id);
E_BOOL_T eFwupdPortStoreStale(void);
#ifdef fwupdSTALE_INVALIDATE
E_FWUPD_RES_T eFwupdPortInvalidateStore(void);
#endif
const char* pcFwupdPortVersion(void);
void vFwupdPortSigStart(const uint8_t* puc_sig);
void vFwupdPortSigAdd(const uint8_t* puc_data, uint32_t ul_len);
E_BOOL_T eFwupdPortSigFinish(void);
uint32_t ulFwupdPortMs(void);
void vFwupdPortReset(void);
static void prvvTask(sys_task_vars_t* px_pars);
threadSTATIC_FUNCTION(prveCliCmdFw(UBaseType_t uy_argc, char* pca_argv[], cli_cmd_vars_t* px_vars));
#if defined(fwupdSERIAL_CLI) or defined(fwupdSERIAL_CLI_CMD)
static E_BOOL_T prveFwuLine(cli_cmd_vars_t* px_vars);
threadSTATIC_FUNCTION(prveCliCmdFwu(UBaseType_t uy_argc, char* pca_argv[], cli_cmd_vars_t* px_vars));
#endif
E_BOOL_T eFwupdMyscInitialize(void);

#endif /* defined THIS_IS_FWUPD_MYSC */

#ifndef THIS_IS_FWUPD_MYSC
/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
E_BOOL_T eFwupdMyscInitialize(void);

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/

#endif /* not defined THIS_IS_FWUPD_MYSC */

#endif /* not defined FWUPD_MYSC_H */
