#ifndef FWUPD_CONFIG_H
#define FWUPD_CONFIG_H
/* A soros szallitas gazdagepes probajanak beallitasa (nem mysc) */
#define fwupdTYPE             "ethwan"
#define fwupdSTORE_SIZE       (65536UL)
#define fwupdCHUNK_MIN        (32UL)
#define fwupdCHUNK_MAX        (512UL)
#define fwupdWIN_BYTES        (16UL)
/* az eszkozazonositot a gazda adja (FWU id), a hardverazonositot a proba */
const char *pcFwupdSerialDeviceId(void);
extern const char *pcTestHwId;
#define fwupdDEVICE_ID()      (pcFwupdSerialDeviceId())
#define fwupdHW_ID()          (pcTestHwId)
#endif
