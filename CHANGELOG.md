# Changelog

A projekt minden említésre érdemes változása ebben a fájlban szerepel.
Formátuma a [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), verziószámozása a
[Semantic Versioning](https://semver.org/spec/v2.0.0.html) ajánlásán alapul; a részletes
szabályokat a `/media/wrkvol/Projects/claude/common/changelog.md` írja le.

## [Unreleased]

### Added

- `tools/fwupd_copy.sh --rev <tag>`: a másolat egy tag (vagy commit) tartalmából.
- Az `MQTT` konzolparancs a hibás keretek számát (`rxbad`) okonként is kiírja:
  `rxbadto` (az adat nem ért be `wanmqttT_BIN_MS` alatt), `rxbadtrail` (rossz
  záró `<CR><LF>`) (*wanmqtt.c*).
  - az `rxbad=` megmarad, értéke a kettő összege

### Changed

### Deprecated

### Removed

### Fixed

### Security

### Dependencies

### Verification

## [0.1.0] - 2026-12-03 16:07

### Added

- A csomag a rtum_io develop 01469df `fwmqtt` és `wanmqtt` moduljából, rétegekre
  bontva: mag (`src/core`), portolási réteg (`fwupd_port.h`), MQTT-szállítás
  (`src/mqtt`), MQTT-felület (`mqtt_if.h`), sw_wan-megvalósítás
  (`src/modem/sw_wan`), mysc-es illesztés (`src/port/mysc`).
- Az MQTT-darabprotokoll 2. változata (`docs/protokoll.md`): `p=2` mező,
  szöveges `data` Base64-gyel (`img=`, `i=`, `crc=`, `d=`), darabméret 32–1024,
  ablakos `req` (`from=`, legfeljebb `fwupdWIN_BYTES` bájtos bittérkép), a
  `req` ismétlése előrehaladás nélküli idő után.
- Beállító fejlécek a projektben: `fwupd_config.h`, `wanmqtt_config.h`
  (minták a `config/`-ban), alapértékek a `fwupd_config_default.h`-ban.
- `tools/fwupd_copy.sh`: rögzített verziójú másolat `info.txt`-vel, a kézi
  eltérés jelzésével.
- Gazdagépes próba (`test/`).

### Fixed

- A `req` puffere a leghosszabb kliensazonosítóra és a teljes ablakra kicsi volt
  (224 B): a `miss=` vége csonkult, a szerver eldobta a kérést, a letöltés
  1000/3004 darabnál megállt (padpróba, chunk=32). A puffer most
  `fwupdCLIENT_ID_MAX`-ból számolt; a csonka `req` és `status` nem megy ki, a
  `trunc=` számláló (FW) mutatja. A gazdagépes próba a valódi hosszú
  kliensazonosítóval és 64 B-os ablakkal fut.

### Verification

- Gazdagépen: `bash test/run.sh` hibátlan (gcc 13, ASan/UBSan, 7 eset); a mag,
  a segédek és a szállítás C++17-ként is hiba nélkül fordul.
- ARM-ra a rtum_io `build_satA` beállításaival (arm-gnu-toolchain 14.3, mysc
  1.22.1.dev.1) minden forrás figyelmeztetés nélkül fordul (a mysc `thread.h`
  szokásos fall-through jelzésén kívül).
- Padon (839ca47, RTUM_IO, rtum_io d11905a, sw_wan, fw_server p=2): chunk=1024
  kb. 40 s; chunk=32 hat ablakkal, WAN-megszakítás után folytatás törlés
  nélkül; idegen kulccsal aláírt kép: `why=sig`; csonka `req` nem volt. Jegyzet:
  rtum_io `docs/notes/2026-12-03-fwupd-p2-padproba.md`.
