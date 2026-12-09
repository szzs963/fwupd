#ifndef FWUPD_CONFIG_H
#define FWUPD_CONFIG_H
/* Az UDP-szallitas gazdagepes probajanak beallitasa (nem mysc) */
#define fwupdTYPE             "ethlan"
#define fwupdSTORE_SIZE       (65536UL)
#define fwupdCHUNK_MIN        (32UL)
#define fwupdCHUNK_MAX        (1024UL)
#define fwupdWIN_BYTES        (64UL)
#define fwupdDEVICE_ID_MAX    (15UL)   /* IPv4 pontozva: a data igy fer 1472 B-ba */
#define fwupdT_POLL_MS        (5000UL)
#define fwupdUDP_STEP_DONE    (1)
extern const char* pcTestDevId;
extern const char* pcTestHwId;
#define fwupdDEVICE_ID()      (pcTestDevId)
#define fwupdHW_ID()          (pcTestHwId)
#endif
