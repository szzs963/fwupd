# fwupd

Firmware-frissítés és MQTT közös csomagja beágyazott eszközökhöz. Rétegek: frissítési mag (szállítástól független) → szállítás (MQTT-darabprotokoll; később LoRaWAN) → MQTT-felület → modem-megvalósítás (sw_wan; később Quectel). Portolási réteg: flash, hash, Ed25519, idő, újraindítás.

## Állapot

fejlesztés alatt. Utolsó kiadás: nincs (lásd `CHANGELOG.md`).

## Felépítés

```
src/    ...
docs/   modulleírások, fejlesztési napló (docs/notes/)
```

## Fordítás

```sh
cmake -B build
cmake --build build
```

<Eszközök és verzióik (toolchain), a fordítás előfeltételei.>

A verziószám forrása: <pl. `CMakeLists.txt`, `PROJ_VERSION_*`>.

## Használat

<Letöltés a célhardverre, indítás, alapvető parancsok. Részletek: `docs/`.>

## Függőségek

- <pl. mysc X.Y.Z — elérése, hogyan van bekötve>

## Dokumentáció

- `CHANGELOG.md` — változások verziónként
- `TODO.md` — teendők, ismert hibák
- `DECISIONS.md` — tervezési döntések
- `docs/` — modulleírások; `docs/notes/` — mérések, hibakeresések
