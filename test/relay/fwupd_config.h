#ifndef FWUPD_CONFIG_H
#define FWUPD_CONFIG_H
/* A kozvetito gazdagepes probaja: a kozvetito (gazda) es a soros szallitas
 * (kartya) egy programban (nem mysc) */
#define fwupdTYPE             "ethwan"
#define fwupdSTORE_SIZE       (65536UL)
#define fwupdCHUNK_MIN        (32UL)
#define fwupdCHUNK_MAX        (512UL)
#define fwupdWIN_BYTES        (16UL)
/* a kartya: az eszkozazonositot a gazda adja */
const char *pcFwupdSerialDeviceId(void);
extern const char *pcTestHwId;
#define fwupdDEVICE_ID()      (pcFwupdSerialDeviceId())
#define fwupdHW_ID()          (pcTestHwId)
/* a gazda: a kozvetito */
extern const char *pcTestHostIp;
#define fwupdRELAY_TYPE       "ethwan"
#define fwupdRELAY_DEVICE_ID() (pcTestHostIp)
#endif
