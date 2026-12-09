# fwupd

Firmware-frissítés beágyazott eszközökhöz (D-001). Rétegek: frissítési mag
(szállítástól független) → szállítás (MQTT, soros vonal, UDP; később LoRaWAN).
Amit a fwupd a projekttől kér, azt portokon át kéri: a platformot
(`fwupd_port.h`: flash, hash, Ed25519, idő, újraindítás) és a kapcsolatot (pl.
`fwupd_mqtt_port.h`). Az MQTT-kliens a projekté (MasterGood:
`szzs_sw_eth_ksz8863_wan_host`).

## Állapot

fejlesztés alatt. Utolsó kiadás: 0.5.0 (lásd `CHANGELOG.md`).

## Felépítés

```
src/core/            mag, platformport (fwupd_port.h), segédek
src/transport/mqtt/  MQTT-darabprotokoll (2. változat), a kapcsolat portja (fwupd_mqtt_port.h)
src/transport/serial/ soros keretezés (FWU-sorok, D-006), a vonal portja (fwupd_serial_port.h)
src/transport/udp/   UDP-keretezés (FWU-datagramok, D-008), a kapcsolat portja (fwupd_udp_port.h)
src/relay/           közvetítő a gazdában (D-005): egy soros eszköz nevében MQTT-n
src/port/mysc/       a platformport mysc-es megvalósítása (+ feladat, FW parancs); STM32F4 és SAMS70
config/              a projektben maradó beállító fejléc mintája
test/                gazdagépes próba (bash test/run.sh)
tools/               fwupd_copy.sh: másolat egy projektbe
docs/                protokoll.md (+ _mqtt, _serial, _udp), architektura.md, mysc.md
```

## Fordítás

Önállóan nem fordul firmware-ré: a projektbe másolva, a projekt buildjével
(`docs/architektura.md`, „Beillesztés”). A gazdagépes próba:
`bash test/run.sh` (gcc, ASan/UBSan).

A verziószám forrása: `src/core/fwupd_version.h` (`fwupdVERSION`).

## Használat

`bash tools/fwupd_copy.sh --transport mqtt --port mysc <projekt>/fwupd`,
utána a beállító fejléc, a kapcsolat portja és az indítás a
`docs/architektura.md` szerint.

## Függőségek

- mysc-es portnál: mysc ≥ 1.22.0 (`flash.h`, `hashes.h`, `ed25519.h`), a
  projekt saját példányából; SAMS70-en a mysc_sam_s70
  (`/media/wrkvol/Projects/mysc_sam_s70`).
  A konzollal közös soros porthoz (`fwupdSERIAL_CLI`, `FWU` CLI-parancs)
  mysc ≥ 1.26.0, illetve a mysc_sam_s70 CLI-bővítéssel.
- MQTT-szállításnál: egy MQTT-kliens a projektben, amelyre a projekt a
  `fwupd_mqtt_port.h`-t megvalósítja (MasterGood:
  `../satrax/MasterGoodProject/szzs_sw_eth_ksz8863_wan_host`).

## Dokumentáció

- `CHANGELOG.md` — változások verziónként
- `TODO.md` — teendők, ismert hibák
- `DECISIONS.md` — tervezési döntések
- `docs/` — modulleírások; `docs/notes/` — mérések, hibakeresések
