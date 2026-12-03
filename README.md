# fwupd

Firmware-frissítés és MQTT közös csomagja beágyazott eszközökhöz. Rétegek: frissítési mag (szállítástól független) → szállítás (MQTT-darabprotokoll; később LoRaWAN) → MQTT-felület → modem-megvalósítás (sw_wan; később Quectel). Portolási réteg: flash, hash, Ed25519, idő, újraindítás.

## Állapot

fejlesztés alatt. Utolsó kiadás: nincs (lásd `CHANGELOG.md`).

## Felépítés

```
src/core/          mag, portolási réteg (fwupd_port.h), segédek
src/mqtt/          MQTT-darabprotokoll (2. változat), MQTT-felület (mqtt_if.h)
src/port/mysc/     mysc-es illesztés (port, feladat, FW parancs)
src/modem/sw_wan/  MQTT a sw_wan WAN-kártyán (wanmqtt)
config/            a projektben maradó beállító fejlécek mintái
test/              gazdagépes próba (bash test/run.sh)
tools/             fwupd_copy.sh: másolat egy projektbe
docs/              protokoll.md, architektura.md, mysc.md, sw_wan.md
```

## Fordítás

Önállóan nem fordul firmware-ré: a projektbe másolva, a projekt buildjével
(`docs/architektura.md`, „Beillesztés”). A gazdagépes próba:
`bash test/run.sh` (gcc, ASan/UBSan).

A verziószám forrása: `src/core/fwupd_version.h` (`fwupdVERSION`).

## Használat

`bash tools/fwupd_copy.sh --port mysc --modem sw_wan <projekt>/fwupd`, utána
a beállító fejlécek és az indítás a `docs/architektura.md` szerint.

## Függőségek

- mysc-es portnál: mysc ≥ 1.22.0 (`flash.h`, `hashes.h`, `ed25519.h`), a
  projekt saját példányából.

## Dokumentáció

- `CHANGELOG.md` — változások verziónként
- `TODO.md` — teendők, ismert hibák
- `DECISIONS.md` — tervezési döntések
- `docs/` — modulleírások; `docs/notes/` — mérések, hibakeresések
