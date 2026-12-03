#ifndef FWUPD_CONFIG_H
#define FWUPD_CONFIG_H
/* A gazdagepes proba beallitasa (nem mysc) */
#define fwupdTYPE             "test"
#define fwupdSTORE_SIZE       (65536UL)
#define fwupdCHUNK_MIN        (32UL)
#define fwupdCHUNK_MAX        (1024UL)
#define fwupdWIN_BYTES        (64UL)  /* a legnagyobb ablak: a req a leghosszabb */
/* az azonositok: a proba allitja (test_host.c) */
extern const char *pcTestDevId;
extern const char *pcTestHwId;
#define fwupdDEVICE_ID()      (pcTestDevId)
#define fwupdHW_ID()          (pcTestHwId)
#endif
