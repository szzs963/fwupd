#define THIS_IS_FWUPD_MYSC

#include "fwupd_defs.h"
#include "fwupd_mysc.h"

/*------------------------------------------------------------------------------
 * Segedek
 *----------------------------------------------------------------------------*/
/* A csalad valasztasa (D-010): a SAMS70-es mysc (mysc_sam_s70) flash.h-ja
 * megadja az egyforma torlesi egyseget (flashERASE_UNIT), az STM32F4-ese nem. */
#ifdef flashERASE_UNIT
/* SAMS70: a Cortex-M7 adat-cache-e a tar soraibol regi tartalmat adhat a
 * torles / iras utan (a mysc_sam_s70 flash.c a sajat muveletei utan mar
 * ervenyteleniti; ez a visszaolvasas es az ellenorzes elotti biztositek).
 * Kikapcsolt D-cache mellett nincs teendo. */
static void prvvFlushDCache(void) {
  if ((SCB->CCR bitand SCB_CCR_DC_Msk) not_eq 0UL) {
    SCB_InvalidateDCache_by_Addr((void*)fwupdSTORE_ADDR, (int32_t)fwupdSTORE_SIZE);
  } else { ; }
}
#else
/* A flash adat-cache uritese: az F4 a programozas / torles utan nem
 * ervenyteleniti (RM0090 3.5.2); a visszaolvasas es az ellenorzes elott. */
static void prvvFlushDCache(void) {
  if ((FLASH->ACR bitand FLASH_ACR_DCEN) not_eq 0UL) {
    FLASH->ACR and_eq compl(FLASH_ACR_DCEN);
    FLASH->ACR or_eq FLASH_ACR_DCRST;
    FLASH->ACR and_eq compl(FLASH_ACR_DCRST);
    FLASH->ACR or_eq FLASH_ACR_DCEN;
  } else {
    FLASH->ACR or_eq FLASH_ACR_DCRST;
    FLASH->ACR and_eq compl(FLASH_ACR_DCRST);
  }
}
#endif
/*----------------------------------------------------------------------------*/

/* Egy mysc-szal (threadFUNCTION) eredmenye: csak az ENDED es az EXITED a vege
 * (WAITING-et es YIELDING-et is adhat). */
static E_FWUPD_RES_T prveThreadRes(E_THREAD_RET_T e_ret) {
  if (e_ret eq_eq E_THREAD_ENDED) { prvvFlushDCache(); return E_FWUPD_RES_OK; } else { ; }
  if (e_ret eq_eq E_THREAD_EXITED) { prvvFlushDCache(); return E_FWUPD_RES_ERR; } else { ; }
  return E_FWUPD_RES_BUSY;
}
/*----------------------------------------------------------------------------*/

#ifdef flashERASE_UNIT
/* SAMS70: a torles egysege 8 KB (EEFC EPA, 16 lap; mysc_sam_s70 flash.h
 * flashERASE_UNIT). Egy lepes alatt a CPU a RAM-bol fut, a megszakitasok
 * tiltva (flash.c prveEefcCommand). */
static uint32_t prvulSectorSize(uint32_t ul_addr) {
  (void)ul_addr;
  return flashERASE_UNIT;
}
#else
/* Az STM32F4 szektorai (mysc flash.c, RM0090 3.3): 4 x 16 KB, 64 KB, utana
 * 128 KB-osak. A szektor merete, amelynek az eleje ul_addr. */
static uint32_t prvulSectorSize(uint32_t ul_addr) {
  uint32_t ul_Ofs;

  ul_Ofs = ul_addr - IFLASH_ADDR;
  if (ul_Ofs < (64UL * 1024UL)) { return 16UL * 1024UL; } else { ; }
  if (ul_Ofs < (128UL * 1024UL)) { return 64UL * 1024UL; } else { ; }
  return 128UL * 1024UL;
}
#endif
/*----------------------------------------------------------------------------*/

static uint32_t prvulLe32(const uint8_t* puc_p) {
  return ((uint32_t)puc_p[0]) bitor ((uint32_t)puc_p[1] << 8) bitor ((uint32_t)puc_p[2] << 16) bitor ((uint32_t)puc_p[3] << 24);
}
/*----------------------------------------------------------------------------*/

/* Az MD5 a szabvanyos bajtsorrendben (H0..H3, mindegyik little endian). */
static void prvvMd5Bytes(uint32_t ul_h0, uint32_t ul_h1, uint32_t ul_h2, uint32_t ul_h3, uint8_t* puc_out) {
  uint32_t ula_H[4];
  uint32_t ul_I;

  ula_H[0] = ul_h0; ula_H[1] = ul_h1; ula_H[2] = ul_h2; ula_H[3] = ul_h3;
  for (ul_I = 0UL; ul_I < 4UL; ul_I++) {
    puc_out[(4UL * ul_I) + 0UL] = (uint8_t)(ula_H[ul_I] bitand 0xffUL);
    puc_out[(4UL * ul_I) + 1UL] = (uint8_t)((ula_H[ul_I] >> 8) bitand 0xffUL);
    puc_out[(4UL * ul_I) + 2UL] = (uint8_t)((ula_H[ul_I] >> 16) bitand 0xffUL);
    puc_out[(4UL * ul_I) + 3UL] = (uint8_t)((ula_H[ul_I] >> 24) bitand 0xffUL);
  }
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Portolasi reteg (fwupd_port.h)
 *----------------------------------------------------------------------------*/
/* Lepesenkent egy szektor (SAMS70: egy 8 KB-os torlesi egyseg): a torles
 * alatt a CPU all (STM32F4: a kod a flash-rol fut; SAMS70: a RAM-bol var,
 * a megszakitasok tiltva), igy az eFlashErase() egy hivassal az egesz tarat
 * megszakitas nelkul torolne; a mag pedig minden lepes elott csendre var. */
E_FWUPD_RES_T eFwupdPortErase(void) {
  E_THREAD_RET_T e_Ret;
  uint32_t ul_Size;

  if (ulEraseAddr eq_eq 0UL) { ulEraseAddr = fwupdSTORE_ADDR; } else { ; }
  ul_Size = prvulSectorSize(ulEraseAddr);
  if ((ulEraseAddr + ul_Size) > (fwupdSTORE_ADDR + fwupdSTORE_SIZE)) {
    /* a tar vege nem szektorhatar */
    ulEraseAddr = 0UL;
    return E_FWUPD_RES_ERR;
  } else { ; }
  e_Ret = eFlashErase(ulEraseAddr, ul_Size);
  if (e_Ret eq_eq E_THREAD_EXITED) {
    ulEraseAddr = 0UL;
    prvvFlushDCache();
    return E_FWUPD_RES_ERR;
  } else { ; }
  if (e_Ret not_eq E_THREAD_ENDED) { return E_FWUPD_RES_BUSY; } else { ; }
  ulEraseAddr += ul_Size;
  if (ulEraseAddr < (fwupdSTORE_ADDR + fwupdSTORE_SIZE)) { return E_FWUPD_RES_BUSY; } else { ; }
  ulEraseAddr = 0UL;
  prvvFlushDCache();
  return E_FWUPD_RES_OK;
}
/*----------------------------------------------------------------------------*/

E_FWUPD_RES_T eFwupdPortWrite(uint32_t ul_ofs, const uint8_t* puc_data, uint32_t ul_len) {
  return prveThreadRes(eFlashWrite(fwupdSTORE_ADDR + ul_ofs, (uint8_t*)puc_data, ul_len));
}
/*----------------------------------------------------------------------------*/

void vFwupdPortRead(uint32_t ul_ofs, uint8_t* puc_data, uint32_t ul_len) {
  vFwupdBytesCopy(puc_data, (const uint8_t*)(fwupdSTORE_ADDR + ul_ofs), ul_len);
}
/*----------------------------------------------------------------------------*/

/* A mysc-es kep azonositoja: a bootloader modszere (mysc bootloader.c). MD5 a
 * kep 0-tol a programhosszig, a programinformacios tabla MD5-mezojenek 16
 * bajtja helyen nullakkal; a tablaban az MD5 forditott bajtsorrendben all, a
 * programhossz a bejelentett hossz. Lepesenkent fwupdmyscMD5_STEP bajt. */
E_FWUPD_RES_T eFwupdPortCheckId(const uint8_t* puc_id, uint32_t ul_len) {
  static const uint8_t ucas_Zero[16] = { 0U };
  const uint8_t* puc_Img;
  uint8_t uca_Md5[16];
  uint32_t ul_End;
  uint32_t ul_N;
  uint32_t ul_I;

  puc_Img = (const uint8_t*)fwupdSTORE_ADDR;
  if (ulIdStep eq_eq 0UL) {
    prvvFlushDCache();
    /* a tabla: 55 55 55 55 ... aa aa aa aa */
    for (ulTableIdx = 0UL; ulTableIdx < (fwupdmyscTABLE_SEARCH - 32UL); ulTableIdx++) {
      if ((prvulLe32(ptr(puc_Img[ulTableIdx])) eq_eq 0x55555555UL) and (prvulLe32(ptr(puc_Img[ulTableIdx + 28UL])) eq_eq 0xaaaaaaaaUL)) { break; } else { ; }
    }
    if ((ulTableIdx >= (fwupdmyscTABLE_SEARCH - 32UL)) or (prvulLe32(ptr(puc_Img[ulTableIdx + 8UL])) not_eq ul_len)) { return E_FWUPD_RES_ERR; } else { ; }
    for (ul_I = 0UL; ul_I < 16UL; ul_I++) {
      if (puc_Img[ulTableIdx + 12UL + ul_I] not_eq puc_id[15UL - ul_I]) { return E_FWUPD_RES_ERR; } else { ; }
    }
    vHashMd5Iitialize(ptr(xMd5));
    ulIdPos = 0UL;
    ulIdStep = 1UL;
    return E_FWUPD_RES_BUSY;
  } else { ; }
  if (ulIdPos < ul_len) {
    if (ulIdPos eq_eq (ulTableIdx + 12UL)) {
      vHashMd5AddData(ptr(xMd5), (uint8_t*)ucas_Zero, 16UL);
      ulIdPos += 16UL;
    } else {
      ul_End = (ulIdPos < (ulTableIdx + 12UL)) ? (ulTableIdx + 12UL) : ul_len;
      ul_N = ul_End - ulIdPos;
      if (ul_N > fwupdmyscMD5_STEP) { ul_N = fwupdmyscMD5_STEP; } else { ; }
      vHashMd5AddData(ptr(xMd5), (uint8_t*)ptr(puc_Img[ulIdPos]), ul_N);
      ulIdPos += ul_N;
    }
    return E_FWUPD_RES_BUSY;
  } else { ; }
  ulIdStep = 0UL;
  vHashMd5Calculate(ptr(xMd5));
  prvvMd5Bytes(xMd5.ulH0, xMd5.ulH1, xMd5.ulH2, xMd5.ulH3, uca_Md5);
  return (eFwupdBytesEq(uca_Md5, puc_id, 16UL) eq_eq E_BOOL_TRUE) ? E_FWUPD_RES_OK : E_FWUPD_RES_ERR;
}
/*----------------------------------------------------------------------------*/

/* A futo program MD5-je: a bootloader szamolta (xgNoInitRam). */
E_BOOL_T eFwupdPortOwnId(uint8_t* puc_id) {
  prvvMd5Bytes(xgNoInitRam.ulaMd5App[0], xgNoInitRam.ulaMd5App[1], xgNoInitRam.ulaMd5App[2], xgNoInitRam.ulaMd5App[3], puc_id);
  return ((xgNoInitRam.ulMd5Status bitand 0xff00ff00UL) eq_eq 0x5500aa00UL) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

/* Az AppStore ervenyes es a futo programmal egyezik (egy frissites utan). */
E_BOOL_T eFwupdPortStoreStale(void) {
  return (((xgNoInitRam.ulMd5Status bitand 0xffff0000UL) eq_eq 0x55aa0000UL)
          and (xgNoInitRam.ulaMd5AppStore[0] eq_eq xgNoInitRam.ulaMd5App[0]) and (xgNoInitRam.ulaMd5AppStore[1] eq_eq xgNoInitRam.ulaMd5App[1])
          and (xgNoInitRam.ulaMd5AppStore[2] eq_eq xgNoInitRam.ulaMd5App[2]) and (xgNoInitRam.ulaMd5AppStore[3] eq_eq xgNoInitRam.ulaMd5App[3]))
         ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

#ifdef fwupdSTALE_INVALIDATE
/* Csak a tar elso szektora (SAMS70: egy 8 KB-os torlesi egyseg), D-011: a
 * bootloader a programinformacios tablat csak a tar elso PATT_SEARCH_LENGTH
 * (0x200) bajtjaban keresi; ha nincs meg, nem masol, es az AppStore MD5-je
 * sem egyezik tobbe a futo programeval. Igy egy megszakitas-tiltas a 30
 * helyett (SAMS70: 15-35 ms lepesenkent). Az ulEraseAddr-hez nem nyul: a
 * kovetkezo eFwupdPortErase() a tar elejetol torol. */
E_FWUPD_RES_T eFwupdPortInvalidateStore(void) {
  return prveThreadRes(eFlashErase(fwupdSTORE_ADDR, prvulSectorSize(fwupdSTORE_ADDR)));
}
/*----------------------------------------------------------------------------*/
#endif

const char* pcFwupdPortVersion(void) {
  return fwupdSW_VERSION;
}
/*----------------------------------------------------------------------------*/

void vFwupdPortSigStart(const uint8_t* puc_sig) {
  vEd25519VerifyStart(ptr(xSigVer), puc_sig, fwupdPUBKEY);
}
/*----------------------------------------------------------------------------*/

void vFwupdPortSigAdd(const uint8_t* puc_data, uint32_t ul_len) {
  vEd25519VerifyAddData(ptr(xSigVer), puc_data, ul_len);
}
/*----------------------------------------------------------------------------*/

E_BOOL_T eFwupdPortSigFinish(void) {
  return eEd25519VerifyFinish(ptr(xSigVer));
}
/*----------------------------------------------------------------------------*/

uint32_t ulFwupdPortMs(void) {
  return ulGetTickInMs();
}
/*----------------------------------------------------------------------------*/

void vFwupdPortReset(void) {
  systemRESET();
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Feladat es konzol
 *----------------------------------------------------------------------------*/
static void prvvTask(sys_task_vars_t* px_pars) {
  (void)px_pars;
  vFwupdTransportTask();
#ifdef fwupdRELAY_TYPE
  vFwupdRelayTask();
#endif
}
/*----------------------------------------------------------------------------*/

threadSTATIC_FUNCTION(prveCliCmdFw(UBaseType_t uy_argc, char* pca_argv[], cli_cmd_vars_t* px_vars)) {
  fwupd_txt_t x_Txt;
  E_BOOL_T e_Ok;

  threadBEGIN(ptr(px_vars->xPt), fwupdTHREAD_ID_CMD_FW)
  px_vars->pcStr = (char*)strFwCrLf;
  threadYIELD(ptr(px_vars->xPt))
  e_Ok = E_BOOL_TRUE;
  if (uy_argc eq_eq 1U) { ; }
  else if ((uy_argc eq_eq 2U) and (yMylibStringCompare2(pca_argv[1], "ABORT") eq_eq 0)) { vFwupdTransportAbort(); }
  else { e_Ok = E_BOOL_FALSE; }
  if (uy_argc not_eq 1U) {
    px_vars->pcStr = (e_Ok eq_eq E_BOOL_TRUE) ? (char*)"OK" : (char*)"ERROR";
    threadYIELD(ptr(px_vars->xPt))
  } else {
    vFwupdTxtInit(ptr(x_Txt), (char*)px_vars->ucaBuffer, cliVARS_BUFFER_ARRAY_SIZE);
    vFwupdTransportStatusText(ptr(x_Txt));
#ifdef fwupdRELAY_TYPE
    vFwupdTxtStr(ptr(x_Txt), "\r\n");
    vFwupdRelayStatusText(ptr(x_Txt));
#endif
    px_vars->pcStr = (char*)px_vars->ucaBuffer;
    threadYIELD(ptr(px_vars->xPt))
  }
  threadEND(ptr(px_vars->xPt))
}
/*----------------------------------------------------------------------------*/

#if defined(fwupdSERIAL_CLI) or defined(fwupdSERIAL_CLI_CMD)
/* Egy FWU-sor atadasa a soros szallitasnak; hamis, ha az elozo valasz meg
 * megy. A CLI a sort szavakra bontja (a szokozok helyen NUL), a nyers sort a
 * cli_cmd_vars_t pcLine / ulLineLen adja (mysc CLI): a szokozok visszaallnak.
 * A csonkolt sort (a CLI a puffer vegen a sor veget az utolso helyre irja) a
 * szallitas tul hosszukent dobja el (lovf=), nem CRC-hibakent. Minden
 * hivaskor ujra: a CLI a mezoket a kezelo hivasai elott ujratoltheti. */
static E_BOOL_T prveFwuLine(cli_cmd_vars_t* px_vars) {
  char* pc_Line;
  uint32_t ul_Len;
  uint32_t ul_I;

  pc_Line = (char*)px_vars->pcLine;
  ul_Len = px_vars->ulLineLen;
  for (ul_I = 0UL; ul_I < ul_Len; ul_I++) {
    if (pc_Line[ul_I] eq_eq (char)CHAR_CODE_NULL) { pc_Line[ul_I] = ' '; } else { ; }
  }
  if (ul_Len >= (cliCMD_ARRAY_SIZE - 1U)) { ul_Len = fwupdSERIAL_LINE_MAX + 1UL; } else { ; }
  return eFwupdSerialLine((const uint8_t*)pc_Line, ul_Len);
}
/*----------------------------------------------------------------------------*/

/* FWU <fajta> ...*<crc>: egy FWU-sor a konzolrol (CLI-s port, D-006). A
 * valaszt a szallitas a portjan at irja ki (eFwupdSerialPortSend), a CLI
 * semmit sem ir hozza. Amig az elozo valasz megy, var. */
threadSTATIC_FUNCTION(prveCliCmdFwu(UBaseType_t uy_argc, char* pca_argv[], cli_cmd_vars_t* px_vars)) {
  (void)uy_argc;
  (void)pca_argv;
  threadBEGIN(ptr(px_vars->xPt), fwupdTHREAD_ID_CMD_FWU)
  threadWAIT_UNTIL(ptr(px_vars->xPt), prveFwuLine(px_vars))
  threadEND(ptr(px_vars->xPt))
}
/*----------------------------------------------------------------------------*/
#endif

/* Indulaskor, a projekt kapcsolatanak (pl. MQTT-kliens) inditasa utan. Hamis,
 * ha a kapcsolat nem fogad akkora uzenetet, amekkora darabot a beallitas
 * enged (fwupdCHUNK_MAX). */
E_BOOL_T eFwupdMyscInitialize(void) {
  E_BOOL_T e_Ok;

  ulIdStep = 0UL;
  ulEraseAddr = 0UL;
  e_Ok = eFwupdTransportInit();
#ifdef fwupdRELAY_TYPE
  if (eFwupdRelayInit() not_eq E_BOOL_TRUE) { e_Ok = E_BOOL_FALSE; } else { ; }
#endif
  xTaskFwupd.pcTaskName = strFwupdTaskName;
  xTaskFwupd.vHandler = prvvTask;
  vMyscAddTask(ptr(xTaskFwupd));
  xCliCmdFw.pcCmdName = strCmdFwName;
  xCliCmdFw.pcCmdDesc = strCmdFwDesc;
  xCliCmdFw.pcCmdHelp = strCmdFwHelp;
  xCliCmdFw.eHandler = prveCliCmdFw;
  vCliAddCmd(ptr(xCliCmdFw));
#if defined(fwupdSERIAL_CLI) or defined(fwupdSERIAL_CLI_CMD)
  xCliCmdFwu.pcCmdName = strCmdFwuName;
  xCliCmdFwu.pcCmdDesc = strCmdFwuDesc;
  xCliCmdFwu.pcCmdHelp = strCmdFwuHelp;
  xCliCmdFwu.eHandler = prveCliCmdFwu;
  vCliAddCmd(ptr(xCliCmdFwu));
#endif
  return e_Ok;
}
/*----------------------------------------------------------------------------*/
