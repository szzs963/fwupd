# CLAUDE.md

@/media/wrkvol/Projects/claude/sw/sw.md

@/media/wrkvol/Projects/claude/sw/my_c_style.md

@README.md

## A projekt sajátosságai

- Csak firmware-frissítés (D-001); a kapcsolat (MQTT-kliens) és a platform a
  projekté, portokon át. A projektekbe rögzített verziójú másolatként kerül
  (rtum_io D-010).
- A protokoll egyetlen leírása: `docs/protokoll.md` (üzenetek) és a
  szállításonkénti `docs/protokoll_{mqtt,serial,udp}.md` (D-009); a fw_server
  (`../fwupd_server`, postacím: `Projects/fwupd_server`) erre hivatkozik.
- Első fogyasztó, padpróbával: a rtum_io (`szzs-sw-rtum-io-*` munkamenet; a
  padot a `szzs-sys-testlab` kezeli).
- A verzió forrása: `src/core/fwupd_version.h`. Kiadás előtt: `bash test/run.sh`
  hibátlan, és legalább egy fogyasztó projektben (rtum_io) fordul és padon fut.
- A kódban csak ASCII (`claude/common/dokumentacio.md`).
- A modulok a mysc `skeleton.h` szerint (Global / Private / External), de az
  őrmakró és a `THIS_IS_` a `FWUPD_` előtaggal: `FWUPD_SERIAL_H`,
  `THIS_IS_FWUPD_SERIAL` (D-007).
