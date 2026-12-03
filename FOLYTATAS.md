# Folytatás (2026-12-03 este)

## Hol tartunk

- A 0.1.0 kiadva és pusholva (tag `v0.1.0` = 261e311, `main`); padon igazolva
  a rtum_io-ban (rtum_io `docs/notes/2026-12-03-fwupd-p2-padproba.md`).
- A develop `0.1.1-dev`; benne: `tools/fwupd_copy.sh --rev <tag>`.
- A rtum_io munkamenetének (`szzs-sw-rtum-io-c7`) szóltam, hogy a
  `v0.1.0`-ra álljon (`fwupd_copy.sh --rev v0.1.0 --port mysc --modem sw_wan`);
  hogy megtette-e, azt a rtum_io repója mutatja (`fwupd/info.txt`).
- A szerver (`szzs_sw_fw_server`) a p=2-t beszéli; a protokoll leírása itt van:
  `docs/protokoll.md`.

## Következő lépések (TODO.md)

1. **rxbad-bontás: kód kész** (develop), padpróba hátra (a rtum_io-ban,
   a hardver mellett, 2026-12-04): `fwupd_copy.sh --port mysc --modem sw_wan`
   a develop-ról, fordítás, `MQTT` parancs: `rxbad=` mellett `rxbadto=`,
   `rxbadtrail=`, és `rxbad` = a kettő összege (pl. a WAN-kártya
   visszakapcsolása után). Utána: CHANGELOG `Verification`, majd az
   azonosítók (lent), és a kiadás.
2. Quectel MQTT-megvalósítás (`src/modem/quectel/`): BC660K (trzj,
   `/media/wrkvol/Projects/satrax/sw/trzj/src/drivers/bc660k/`), BG (RTU6 ccmod).
   Előtte a BC660K `+QMTRECV` vételi korlátjának mérése.
3. Nem mysc-es portolási réteg (trzj), a `fwupd_port.h` szerint.

## Új kérés (2026-12-03, a fw-szerver munkamenetétől)

Azonosítók az alkalmazástól: kliensazonosító (`client_id`), eszközazonosító
(`device_id`, a topicban) és hardverazonosító (`hw_id`, új `hw=` mező a
`status`-ban); a fwupd csak a keretet adja (átadás az
alkalmazástól). Részletek: `TODO.md`. Sorrend (a felhasználó döntése): az 1. pont
(rxbad) után, a Quectel előtt; kódváltozás, így a rtum_io beállító fejléce is
módosul.

## Hasznos

- Gazdagépes próba: `bash test/run.sh`.
- ARM-fordítás próbája a rtum_io flagjeivel: a `build_satA/CMakeFiles/
  rtum_io_app.elf.dir/flags.make` `C_FLAGS`-a, include: a config-minták +
  `src/{core,mqtt,port/mysc,modem/sw_wan}` + a rtum_io include-jai.
- Kiadás: `/media/wrkvol/Projects/claude/sw/kiadas_sw.md`; a verziót a
  felhasználó hagyja jóvá, a pusht ő végzi.

## A felhasználóra vár

- Ennek a commitnak a pusholása (`git push origin develop`).
- A BC660K `+QMTRECV` vételi korlátjának mérése (eszköz kell).
