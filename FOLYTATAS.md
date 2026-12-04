# Folytatás (2026-12-04 délután)

## Hol tartunk

- **0.2.0 kiadva** (tag `v0.2.0`, c14463b; main utánahúzva), padon igazolva a
  rtum_io-ban (docs/notes/2026-12-04-padproba-0.2.0-dev.md). A develop
  `0.2.1-dev`.
- D-004 (szállítás közös felülete, UDP) és D-005 (közvetített frissítés: CAN,
  Modbus, soros; WAN-kártya is) elfogadva; a nyitott protokollkérdések a
  `TODO.md`-ben. Következő: a felhasználóval eldönteni, mivel folytatjuk.

## WAN-kártya frissítése (2026-12-04 délután)

- Eldöntve: D-005 (közvetítés), D-006 (soros keretezés, FWU-sorok); leírás:
  `docs/protokoll.md` „Soros keretezés” (a sw_wan átnézte, 24abd84). Bekötés:
  kártya USART6 ↔ gazda UART5 (RTUM, RTUC 1.0.0 óta, TXS0102). Azonosítók:
  típus `ethwan`, eszközazonosító a gazda fix IP-je, `hw=` a kártya UID-ja
  (mqtt_protocol 1e4a8d5); a `hw=`-t a kártya maga adja.
- **Következő (kód, a felhasználó jóváhagyta):**
  1. ~~a v2-kezelés kiemelése~~ kész: `src/core/fwupd_v2.c` (e113a94),
     gazdagépen igazolva; ARM-fordítás (rtum_io) még nincs;
  2. ~~soros szállítás~~ kész: `src/transport/serial/` (378cf29),
     gazdagépes próba (`test/test_serial.c`); a mag törlése lépésenként vár
     csendre (MQTT-n is: rtum_io-ban fordítás és padpróba kell);
  3. ~~közvetítő~~ kész: `src/relay/` (94e9de2), gazdagépes próba
     (`test/test_relay.c`: gazda és kártya együtt); a mysc-es port
     `fwupdRELAY_TYPE`-ra hívja; `fwupd_copy.sh --relay`. Az `id`-re most
     `status` a válasz. „Tartás” (`vFwupdRelayPortHold`): a kártya törlése
     alatt a gazda nem forgalmaz felé, MQTT-re sem.
- Következő (a fwupd kódja kész, a fogyasztók jönnek):
  - rtum_io: **elkezdve, commitolatlan a rtum_io munkakönyvtárában**:
    fwupd másolat cf4ce86-ról `--relay`-jel, `src/fwupd_relay_uart5.c`
    (+ `.h`), UART5 a `myscopts.h`-ban (PC12/PD2, AF8), `fwupd_config.h`
    (`ethwan`, 512 B), `fwupdwhSUB_MAX` 4, `Filelists.cmake`; hibátlanul
    fordul. Hiányzik: a wanhost tartás-függvénye (`vWanHostHold`, kérve a
    wan_host munkamenettől: a wanhost a ~10 s-ig néma kártyát tápelvétellel
    újraindítaná, a bootloader-másolás alatt is) — addig a
    `vFwupdRelayPortHold()` üres (`//todo`), a kártya frissítése padon NEM
    próbálható. A rtum_io saját frissítésének padpróbája mehet (a mag törlése
    most lépésenként vár csendre). A rtum_io CHANGELOG/TODO még nincs írva;
    a commit a felhasználó jóváhagyásával;
  - sw_wan: `--transport serial` (mysc-es port), USART6 a
    `fwupd_serial_port.h`-ra, `fwupdTYPE "ethwan"`, `fwupdCHUNK_MAX 512`;
  - fw_server: `ethwan` típus és kulcs (a hw= commit jóváhagyása a saját
    munkamenetében);
  - padpróba a testlabon át, az R9 brókerével (a sw_wan UID-sorrendjének
    ellenőrzése is).

## A felhasználóra vár

- Push: `git push origin develop main && git push origin v0.2.0`, majd
  `git ls-remote --tags origin | grep v0.2.0`.
- fw_server: a `hw=` naplózás commitjának jóváhagyása az ottani munkamenetben.
- Javasolt CLAUDE.md-sor: a tesztkörnyezethez csak a `szzs-sys-testlab`
  munkamenetén át (`../satrax/MasterGoodProject/CLAUDE.md`).

## Korábbi (2026-12-03/04)

## Hol tartunk

- A 0.1.0 kiadva (tag `v0.1.0`), a rtum_io-ban padon igazolva.
- A develop `0.2.0-dev`: a fwupd csak firmware-frissítés (D-001), új szerkezet
  (`src/core`, `src/transport/mqtt` a `fwupd_mqtt_port.h`-val, `src/port/mysc`),
  a két kötelező azonosító (`fwupdDEVICE_ID()`, `fwupdHW_ID()`, D-002), `hw=` a
  `status`-ban (D-003). Gazdagépes próba hibátlan; fogyasztóban még nem fordult.
- A WAN-kártya kezelője (`wanmqtt`) kikerült: új repó
  `../satrax/MasterGoodProject/szzs_sw_eth_ksz8863_wan_host` (modul `wanhost`,
  munkamenet `szzs-sw-eth-ksz8863-wan-host-*`). Kiinduló kódja a fwupd
  601e9af-ben (`src/modem/sw_wan/`; benne az rxbad-bontás, padon nem próbált).

## Kire vár mi

- **wan_host:** az első verzió kész (a6dd66a, 0.1.0-dev); a port elkészültét
  jeleztem neki (1b1c436).
- **rtum_io** (`szzs-sw-rtum-io-0b`): átállt, hibátlanul fordul, még
  commitolatlan (illesztés: `src/fwupd_mqtt_wanhost.c`; rtum_io D-012). Eredeti
  lépések: `fwupd_copy.sh --transport mqtt --port mysc` a
  develop-ról (vagy a 0.2.0 tagről), `fwupd_config.h`-ba a két azonosító, a
  `fwupd_mqtt_port.h` megvalósítása a `wanhost`-ra, a rtum_io D-010 átvezetése.
- **fw-szerver:** a `hw=` naplózása (szóltam: a protokoll.md rögzíti).
- **Padpróba (holnap, 2026-12-04, a hardver mellett):** a rtum_io-ban a
  fwupd 0.2.0-dev + wanhost; letöltés végig, a status topic az IP-vel, `hw=`,
  az `FW` kimenetben `dev=`/`hw=`; a wanhost `MQTT`-jében `rxbad` =
  `rxbadto` + `rxbadtrail`. Utána CHANGELOG `Verification`, és a 0.2.0 kiadása
  (a verziót a felhasználó hagyja jóvá).

## UDP-szállítás (2026-12-04)

- D-004 elfogadva: egy buildben egy szállítás, közös felület
  (`src/core/fwupd_transport.h`), UDP ugyanazzal a fw_serverrel. Nyitott
  protokollkérdések: `TODO.md`.
- D-005 elfogadva: közvetített frissítés (RTUM/RTUC a modul nevében, átmenő,
  tár nélkül); lefelé egy protokoll klasszikus CAN, saját Modbus és saját
  soros keretezéssel (a WAN-kártya is így frissül); `src/relay/`. Nyitott
  pontok: `TODO.md`.
- A szétválasztás kész (ae6ff61, `src/core/fwupd_transport.h`), a
  felhasználó döntése szerint (2026-12-04): a szerkezet most, a lefelé
  irányuló protokoll részletei később.

## Padpróba (2026-12-04, sikeres: docs/notes/2026-12-04-padproba-0.2.0-dev.md)

- rtum_io (`szzs-sw-rtum-io-47`): fwupd másolat ae6ff61-ről, két kép: A
  (SWD-n, testlab), B (magasabb verzió, fw_pack-kel a fw_server data/pad
  tárába current-ként).
- testlab (`szzs-sys-testlab-88`): a pad be, R9 broker; SWD-beírás a
  `probers_flash.sh`-val (rtum_io repó).
- fw_server (`szzs-sw-fw-server-c4`): a hw= naplózás kész, commitolatlan (a
  felhasználóra vár).
- A sikeres próba után: CHANGELOG `Verification`, a 0.2.0 kiadása (a
  verziót a felhasználó hagyja jóvá).

## Hasznos

- Gazdagépes próba: `bash test/run.sh`.
- Kiadás: `/media/wrkvol/Projects/claude/sw/kiadas_sw.md`; a pusht a
  felhasználó végzi.

## A felhasználóra vár

- A push: `git push origin develop`.
