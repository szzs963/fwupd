# CLAUDE.md

@/media/wrkvol/Projects/claude/sw/sw.md

@/media/wrkvol/Projects/claude/sw/my_c_style.md

@README.md

## A projekt sajátosságai

- A közös csomag a firmware-frissítéshez és az MQTT-hez (D-010 a rtum_io
  `DECISIONS.md`-jében). A projektekbe rögzített verziójú másolatként kerül.
- A protokoll egyetlen leírása: `docs/protokoll.md`; a fw_server
  (`../satrax/MasterGoodProject/szzs_sw_fw_server`) erre hivatkozik.
- Első fogyasztó, padpróbával: a rtum_io (`szzs-sw-rtum-io-*` munkamenet; a
  padot a `szzs-sys-testlab` kezeli).
- A verzió forrása: `src/core/fwupd_version.h`. Kiadás előtt: `bash test/run.sh`
  hibátlan, és legalább egy fogyasztó projektben (rtum_io) fordul és padon fut.
- A kódban csak ASCII (`claude/common/dokumentacio.md`).
