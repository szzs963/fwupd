#ifndef FWUPD_UTIL_H
#define FWUPD_UTIL_H

/*------------------------------------------------------------------------------
 * Segedfuggvenyek: szoveg epitese, hexa, Base64, CRC-32/MPEG-2.
 *----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Global
 *----------------------------------------------------------------------------*/
#include "fwupd_defs.h"

#define fwupdCRC_POLY  (0x04C11DB7UL)  /* CRC-32/MPEG-2: nem tukrozott, nincs kimeneti XOR */
#define fwupdCRC_INIT  (0xFFFFFFFFUL)

/* Szoveg epitese egy pufferbe; a vege mindig lezart, a tulcsordulo resz elvesz. */
typedef struct {
  char *pcBuf;
  uint32_t ulSize;
  uint32_t ulLen;
  E_BOOL_T eOverflow;  /* valami nem fert el (a szoveg csonka) */
} fwupd_txt_t;

/* Mezo-olvaso a "k1=v1 k2=v2" alakhoz, kotott sorrenddel. */
typedef struct {
  const char *pcPos;   /* a kovetkezo mezo eleje */
  const char *pcEnd;   /* az uzenet vege */
} fwupd_rd_t;

#ifdef THIS_IS_FWUPD_UTIL
/*------------------------------------------------------------------------------
 * Constants
 *----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
void vFwupdTxtInit(fwupd_txt_t *px_txt, char *pc_buf, uint32_t ul_size);
void vFwupdTxtChar(fwupd_txt_t *px_txt, char c_char);
void vFwupdTxtStr(fwupd_txt_t *px_txt, const char *pc_str);
void vFwupdTxtDec(fwupd_txt_t *px_txt, uint32_t ul_value);
void vFwupdTxtHex(fwupd_txt_t *px_txt, const uint8_t *puc_data, uint32_t ul_len);
void vFwupdRdInit(fwupd_rd_t *px_rd, const char *pc_msg, uint32_t ul_len);
E_BOOL_T eFwupdRdField(fwupd_rd_t *px_rd, const char *pc_key, const char **ppc_val, uint32_t *pul_len);
E_BOOL_T eFwupdRdAtEnd(const fwupd_rd_t *px_rd);
static int32_t prvlHexDigit(char c_char);
E_BOOL_T eFwupdParseHex(const char *pc_val, uint32_t ul_valLen, uint8_t *puc_out, uint32_t ul_bytes);
E_BOOL_T eFwupdParseDec(const char *pc_val, uint32_t ul_valLen, uint32_t *pul_out);
static int32_t prvlB64Digit(char c_char);
E_BOOL_T eFwupdBase64Decode(const char *pc_val, uint32_t ul_valLen, uint8_t *puc_out, uint32_t ul_outSize, uint32_t *pul_outLen);
uint32_t ulFwupdCrc32(uint32_t ul_crc, const uint8_t *puc_data, uint32_t ul_len);
E_BOOL_T eFwupdBytesEq(const uint8_t *puc_a, const uint8_t *puc_b, uint32_t ul_len);
void vFwupdBytesCopy(uint8_t *puc_dst, const uint8_t *puc_src, uint32_t ul_len);
uint32_t ulFwupdStrLen(const char *pc_str);

#endif /* defined THIS_IS_FWUPD_UTIL */

#ifndef THIS_IS_FWUPD_UTIL
/*------------------------------------------------------------------------------
 * Prototypes
 *----------------------------------------------------------------------------*/
/* Szoveg epitese */
void vFwupdTxtInit(fwupd_txt_t *px_txt, char *pc_buf, uint32_t ul_size);
void vFwupdTxtChar(fwupd_txt_t *px_txt, char c_char);
void vFwupdTxtStr(fwupd_txt_t *px_txt, const char *pc_str);
void vFwupdTxtDec(fwupd_txt_t *px_txt, uint32_t ul_value);
void vFwupdTxtHex(fwupd_txt_t *px_txt, const uint8_t *puc_data, uint32_t ul_len);

/* Mezo-olvaso */
void vFwupdRdInit(fwupd_rd_t *px_rd, const char *pc_msg, uint32_t ul_len);
/* A kovetkezo mezo kulcsa pc_key? Ha igen, az ertek elejet es hosszat adja, es
 * tovalep. Ha mas a kulcs (vagy nincs tobb mezo), E_BOOL_FALSE, nem lep. */
E_BOOL_T eFwupdRdField(fwupd_rd_t *px_rd, const char *pc_key, const char **ppc_val, uint32_t *pul_len);
E_BOOL_T eFwupdRdAtEnd(const fwupd_rd_t *px_rd);

/* Pontosan ul_bytes bajtnyi hexa (2 * ul_bytes jegy, kis- vagy nagybetu). */
E_BOOL_T eFwupdParseHex(const char *pc_val, uint32_t ul_valLen, uint8_t *puc_out, uint32_t ul_bytes);
/* Tizes szam, elojel es vezeto nulla nelkul (a "0" kivetel), legfeljebb 9 jegy. */
E_BOOL_T eFwupdParseDec(const char *pc_val, uint32_t ul_valLen, uint32_t *pul_out);
/* Base64 (RFC 4648, kitoltessel). Hamis, ha hibas vagy nem fer el. */
E_BOOL_T eFwupdBase64Decode(const char *pc_val, uint32_t ul_valLen, uint8_t *puc_out, uint32_t ul_outSize, uint32_t *pul_outLen);

uint32_t ulFwupdCrc32(uint32_t ul_crc, const uint8_t *puc_data, uint32_t ul_len);

E_BOOL_T eFwupdBytesEq(const uint8_t *puc_a, const uint8_t *puc_b, uint32_t ul_len);
void vFwupdBytesCopy(uint8_t *puc_dst, const uint8_t *puc_src, uint32_t ul_len);
uint32_t ulFwupdStrLen(const char *pc_str);

/*------------------------------------------------------------------------------
 * Variables
 *----------------------------------------------------------------------------*/

#endif /* not defined THIS_IS_FWUPD_UTIL */

#endif /* not defined FWUPD_UTIL_H */
