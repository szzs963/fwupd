#define THIS_IS_FWUPD_UTIL

#include "fwupd_defs.h"
#include "fwupd_util.h"

/*------------------------------------------------------------------------------
 * Szoveg
 *----------------------------------------------------------------------------*/
void vFwupdTxtInit(fwupd_txt_t* px_txt, char* pc_buf, uint32_t ul_size) {
  px_txt->pcBuf = pc_buf;
  px_txt->ulSize = ul_size;
  px_txt->ulLen = 0UL;
  px_txt->eOverflow = E_BOOL_FALSE;
  pc_buf[0] = (char)CHAR_CODE_NULL;
}
/*----------------------------------------------------------------------------*/

void vFwupdTxtChar(fwupd_txt_t* px_txt, char c_char) {
  if ((px_txt->ulLen + 1UL) < px_txt->ulSize) {
    px_txt->pcBuf[px_txt->ulLen] = c_char;
    px_txt->ulLen++;
    px_txt->pcBuf[px_txt->ulLen] = (char)CHAR_CODE_NULL;
  } else { px_txt->eOverflow = E_BOOL_TRUE; }
}
/*----------------------------------------------------------------------------*/

void vFwupdTxtStr(fwupd_txt_t* px_txt, const char* pc_str) {
  while (*pc_str not_eq (char)CHAR_CODE_NULL) { vFwupdTxtChar(px_txt, *pc_str); pc_str++; }
}
/*----------------------------------------------------------------------------*/

void vFwupdTxtDec(fwupd_txt_t* px_txt, uint32_t ul_value) {
  char ca_Dig[10];
  uint32_t ul_N;

  ul_N = 0UL;
  do { ca_Dig[ul_N] = (char)('0' + (ul_value % 10UL)); ul_value /= 10UL; ul_N++; } while ((ul_value not_eq 0UL) and (ul_N < 10UL));
  while (ul_N > 0UL) { ul_N--; vFwupdTxtChar(px_txt, ca_Dig[ul_N]); }
}
/*----------------------------------------------------------------------------*/

void vFwupdTxtHex(fwupd_txt_t* px_txt, const uint8_t* puc_data, uint32_t ul_len) {
  static const char cas_Hex[] = "0123456789abcdef";
  uint32_t ul_I;

  for (ul_I = 0UL; ul_I < ul_len; ul_I++) {
    vFwupdTxtChar(px_txt, cas_Hex[(puc_data[ul_I] >> 4) bitand 0x0fU]);
    vFwupdTxtChar(px_txt, cas_Hex[puc_data[ul_I] bitand 0x0fU]);
  }
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * Mezok
 *----------------------------------------------------------------------------*/
void vFwupdRdInit(fwupd_rd_t* px_rd, const char* pc_msg, uint32_t ul_len) {
  px_rd->pcPos = pc_msg;
  px_rd->pcEnd = pc_msg + ul_len;
}
/*----------------------------------------------------------------------------*/

E_BOOL_T eFwupdRdField(fwupd_rd_t* px_rd, const char* pc_key, const char** ppc_val, uint32_t* pul_len) {
  const char* pc_P;
  const char* pc_V;

  pc_P = px_rd->pcPos;
  while (*pc_key not_eq (char)CHAR_CODE_NULL) {
    if ((pc_P >= px_rd->pcEnd) or (*pc_P not_eq *pc_key)) { return E_BOOL_FALSE; } else { ; }
    pc_P++;
    pc_key++;
  }
  if ((pc_P >= px_rd->pcEnd) or (*pc_P not_eq '=')) { return E_BOOL_FALSE; } else { ; }
  pc_P++;
  pc_V = pc_P;
  while ((pc_P < px_rd->pcEnd) and (*pc_P not_eq ' ')) { pc_P++; }
  *ppc_val = pc_V;
  *pul_len = (uint32_t)(pc_P - pc_V);
  /* egy szokoz utan a kovetkezo mezo; a zaro szokoz hiba */
  if (pc_P < px_rd->pcEnd) {
    pc_P++;
    if (pc_P >= px_rd->pcEnd) { return E_BOOL_FALSE; } else { ; }
  } else { ; }
  px_rd->pcPos = pc_P;
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

E_BOOL_T eFwupdRdAtEnd(const fwupd_rd_t* px_rd) {
  return (px_rd->pcPos >= px_rd->pcEnd) ? E_BOOL_TRUE : E_BOOL_FALSE;
}
/*----------------------------------------------------------------------------*/

static int32_t prvlHexDigit(char c_char) {
  if ((c_char >= '0') and (c_char <= '9')) { return (int32_t)(c_char - '0'); } else { ; }
  if ((c_char >= 'a') and (c_char <= 'f')) { return (int32_t)(c_char - 'a' + 10); } else { ; }
  if ((c_char >= 'A') and (c_char <= 'F')) { return (int32_t)(c_char - 'A' + 10); } else { ; }
  return -1L;
}
/*----------------------------------------------------------------------------*/

E_BOOL_T eFwupdParseHex(const char* pc_val, uint32_t ul_valLen, uint8_t* puc_out, uint32_t ul_bytes) {
  uint32_t ul_I;
  int32_t l_Hi;
  int32_t l_Lo;

  if (ul_valLen not_eq (2UL * ul_bytes)) { return E_BOOL_FALSE; } else { ; }
  for (ul_I = 0UL; ul_I < ul_bytes; ul_I++) {
    l_Hi = prvlHexDigit(pc_val[2UL * ul_I]);
    l_Lo = prvlHexDigit(pc_val[(2UL * ul_I) + 1UL]);
    if ((l_Hi < 0L) or (l_Lo < 0L)) { return E_BOOL_FALSE; } else { ; }
    puc_out[ul_I] = (uint8_t)(((uint32_t)l_Hi << 4) bitor (uint32_t)l_Lo);
  }
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

E_BOOL_T eFwupdParseDec(const char* pc_val, uint32_t ul_valLen, uint32_t* pul_out) {
  uint32_t ul_I;
  uint32_t ul_V;

  if ((ul_valLen eq_eq 0UL) or (ul_valLen > 9UL)) { return E_BOOL_FALSE; } else { ; }
  if ((ul_valLen > 1UL) and (pc_val[0] eq_eq '0')) { return E_BOOL_FALSE; } else { ; }
  ul_V = 0UL;
  for (ul_I = 0UL; ul_I < ul_valLen; ul_I++) {
    if ((pc_val[ul_I] < '0') or (pc_val[ul_I] > '9')) { return E_BOOL_FALSE; } else { ; }
    ul_V = (ul_V * 10UL) + (uint32_t)(pc_val[ul_I] - '0');
  }
  *pul_out = ul_V;
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

static int32_t prvlB64Digit(char c_char) {
  if ((c_char >= 'A') and (c_char <= 'Z')) { return (int32_t)(c_char - 'A'); } else { ; }
  if ((c_char >= 'a') and (c_char <= 'z')) { return (int32_t)(c_char - 'a' + 26); } else { ; }
  if ((c_char >= '0') and (c_char <= '9')) { return (int32_t)(c_char - '0' + 52); } else { ; }
  if (c_char eq_eq '+') { return 62L; } else { ; }
  if (c_char eq_eq '/') { return 63L; } else { ; }
  return -1L;
}
/*----------------------------------------------------------------------------*/

E_BOOL_T eFwupdBase64Decode(const char* pc_val, uint32_t ul_valLen, uint8_t* puc_out, uint32_t ul_outSize, uint32_t* pul_outLen) {
  uint32_t ul_I;
  uint32_t ul_J;
  uint32_t ul_Pad;
  uint32_t ul_Acc;
  uint32_t ul_N;
  int32_t l_D;

  if ((ul_valLen eq_eq 0UL) or ((ul_valLen % 4UL) not_eq 0UL)) { return E_BOOL_FALSE; } else { ; }
  ul_Pad = 0UL;
  if (pc_val[ul_valLen - 1UL] eq_eq '=') { ul_Pad++; } else { ; }
  if (pc_val[ul_valLen - 2UL] eq_eq '=') { ul_Pad++; } else { ; }
  ul_N = ((ul_valLen / 4UL) * 3UL) - ul_Pad;
  if (ul_N > ul_outSize) { return E_BOOL_FALSE; } else { ; }
  ul_J = 0UL;
  for (ul_I = 0UL; ul_I < ul_valLen; ul_I += 4UL) {
    ul_Acc = 0UL;
    for (l_D = 0L; l_D < 4L; l_D++) {
      int32_t l_V;
      char c_C;
      c_C = pc_val[ul_I + (uint32_t)l_D];
      if ((c_C eq_eq '=') and ((ul_I + 4UL) eq_eq ul_valLen) and (((uint32_t)l_D + ul_Pad) >= 4UL)) { l_V = 0L; }
      else { l_V = prvlB64Digit(c_C); }
      if (l_V < 0L) { return E_BOOL_FALSE; } else { ; }
      ul_Acc = (ul_Acc << 6) bitor (uint32_t)l_V;
    }
    if (ul_J < ul_N) { puc_out[ul_J] = (uint8_t)((ul_Acc >> 16) bitand 0xffUL); ul_J++; } else { ; }
    if (ul_J < ul_N) { puc_out[ul_J] = (uint8_t)((ul_Acc >> 8) bitand 0xffUL); ul_J++; } else { ; }
    if (ul_J < ul_N) { puc_out[ul_J] = (uint8_t)(ul_Acc bitand 0xffUL); ul_J++; } else { ; }
  }
  *pul_outLen = ul_N;
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

/*------------------------------------------------------------------------------
 * CRC-32/MPEG-2, bitenkent ("123456789" -> 0x0376E6E7). Folytathato: a
 * kovetkezo hivas ul_crc-je az elozo eredmenye.
 *----------------------------------------------------------------------------*/
uint32_t ulFwupdCrc32(uint32_t ul_crc, const uint8_t* puc_data, uint32_t ul_len) {
  uint32_t ul_I;
  uint32_t ul_B;

  for (ul_I = 0UL; ul_I < ul_len; ul_I++) {
    ul_crc xor_eq ((uint32_t)puc_data[ul_I] << 24);
    for (ul_B = 0UL; ul_B < 8UL; ul_B++) {
      if ((ul_crc bitand 0x80000000UL) not_eq 0UL) { ul_crc = (ul_crc << 1) xor fwupdCRC_POLY; }
      else { ul_crc <<= 1; }
    }
  }
  return ul_crc;
}
/*----------------------------------------------------------------------------*/

E_BOOL_T eFwupdBytesEq(const uint8_t* puc_a, const uint8_t* puc_b, uint32_t ul_len) {
  uint32_t ul_I;

  for (ul_I = 0UL; ul_I < ul_len; ul_I++) {
    if (puc_a[ul_I] not_eq puc_b[ul_I]) { return E_BOOL_FALSE; } else { ; }
  }
  return E_BOOL_TRUE;
}
/*----------------------------------------------------------------------------*/

void vFwupdBytesCopy(uint8_t* puc_dst, const uint8_t* puc_src, uint32_t ul_len) {
  uint32_t ul_I;

  for (ul_I = 0UL; ul_I < ul_len; ul_I++) { puc_dst[ul_I] = puc_src[ul_I]; }
}
/*----------------------------------------------------------------------------*/

uint32_t ulFwupdStrLen(const char* pc_str) {
  uint32_t ul_N;

  ul_N = 0UL;
  while (pc_str[ul_N] not_eq (char)CHAR_CODE_NULL) { ul_N++; }
  return ul_N;
}
/*----------------------------------------------------------------------------*/
