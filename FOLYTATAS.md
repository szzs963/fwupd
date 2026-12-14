# Folytatás (2026-12-14)

## 0.8.0 kiadva (2026-12-14) — ITT TARTUNK

- v0.8.0 (2bce4a0): `fwupdSERIAL_CLI_CMD`. A develop most 0.8.1-dev.
- A verziót megírtam a sam9x60-nak és az mbmc-nek (-f0cd, -0545).
- Kártyán sikeres a J9-es út (sam9x60, -1e4c): CHANGELOG [Unreleased]
  Verification. Az mbmc (-f96b) a konzolos utat is (8f4789b), OK.
- A felhasználóra vár: push (develop, main, v0.7.0, v0.8.0).

## fwupdSERIAL_CLI_CMD: vonal és konzol egyszerre (2026-12-14)

- A felhasználó jóváhagyta (a sam9x60 -b7e5 levele nyomán): az mbmc a
  J9-en (SAM-közvetítő, sima soros mód) és a konzolon (`FWU`) is
  frissüljön. Az mbmc-vel egyeztetve (-49a3, -bd11, válasz -a529).
- Commitolva: 8f4789b (develop; `fwupdSERIAL_CLI_CMD`, `eFwupdSerialSrc()`,
  D-012, docs, `test_serial_clicmd`). Kártyán még nem.
- Az mbmc (-200b): a lekérdezés elég, visszahívás nem kell; a 0.8.0-t
  várja (J9 két kerettípusa, próba a sam9x60-nal).
- A sam9x60 (-2967) a kiadást kérdezte; válasz (-91d1): a felhasználó
  dönt, a relay a v0.7.0 óta változatlan, nem kell átvenni.

## sam9x60: az S70 frissítése a SAM-on át, MQTT-n (2026-12-14)

- Kérés: sam9x60, -70eb (a fwupd_server is megkapta). Az S70 (mbmc)
  konzolja nincs a SAM-hoz kötve, csak a J9 (COBS + CRC-32, 11 Mbaud).
  Válasz: -f8a9, a fwupd véleménye, döntés nincs:
  - járható fwupd-változás nélkül: a J9-keret kezelője `eFwupdSerialLine()`,
    a válasz a projekt `Send`-jén J9-be csomagolva;
  - felajánlva (**a felhasználó dönt**): a `fwupdSERIAL_CLI` szétbontása
    („a sorok kívülről jönnek” ↔ `FWU` CLI-parancs);
  - közvetítő: (a) a C `src/relay/` Linuxos porttal (libmosquitto) a
    javaslat, nem a (b) Python;
  - darab 512 B; törlés alatt `Hold`, a mérés STOP-ja az mbmc és a
    felhasználó döntése; topic-gyökér pl. `sdaq/fw`.

## 0.7.0 kiadva: induláskor csak a tár érvénytelenítése (2026-12-14) — ITT TARTUNK

- Kérés: mbmc, -4ed3 (SAMS70-en a 30 × 8 KB-os indulási törlés
  `Overrun`-t és UART-bájtvesztést okoz). A felhasználó a 2. változatot
  választotta: `fwupdSTALE_INVALIDATE` (alapértéke ki), a port új
  függvénye `eFwupdPortInvalidateStore()`, a mysc-portban a tár első
  szektora (D-011; 1e881e8).
- A felhasználó jóváhagyta: **0.7.0** (tag `v0.7.0`, 30d6cff; main
  utánahúzva; a develop `0.7.1-dev`). Kipróbálva: `test/run.sh`; az
  rtum_io (STM32F4) és a mysc_sam_s70 template (SAMS70) fordul, opcióval
  és anélkül. Kártyán még nem.
- Válasz az mbmc-nek: -fcf1 (átállás `--rev v0.7.0`, a felhasználó
  dönt). Tisztázás (-ec46, válasz -e438): a `--port mysc` a
  mysc_sam_s70-re is jó, ≥ v0.1.1; az átállást a felhasználó jóváhagyta.
  Nyitott: a kártyás eredményük → CHANGELOG `Verification`.
- **Push a felhasználóé:** develop, main, `v0.7.0`.

## mbmc: why=md5 soros frissítésnél (2026-12-13)

- Az mbmc kérdezte (-d97f), válasz (-0360): töréspont a `prvvSetWhy("md5")`-n,
  mert rossz kép után a kártya maga törli a tárat (BADERASE).
- Eredmény (-2ed2): az ok a mysc_sam_s70 `eFlashWrite`-ja D-cache mellett (a
  lap második felének WP-je után 1–2 hibás 128 bites szó az első félben, ECC-
  hibajelző); D-cache nélkül hibátlan. A javítás a mysc_sam_s70-é, az mbmc
  szólt nekik. A fwupd-ben nincs teendő.
- TODO.md „Ötletek”: külön why-kódok a CheckId hibaágaira (a felhasználó dönt).

## 0.6.0 kiadva (2026-12-09)

- A felhasználó jóváhagyta: **0.6.0** (tag `v0.6.0`, 55ed601; main
  utánahúzva; a develop `0.6.1-dev`). Tartalma: SAMS70-es mysc-port (D-010)
  és a konzollal közös soros port (`fwupdSERIAL_CLI`); a forrás a f6a6625-tól
  csak a verziószámban tér el.
- Értesítve: fwupd_server (-ec35; a felhasználó jóváhagyta a D-012
  commitjukat), mysc_sam_s70 (-9065), szzs_sw_mbmc (-7ca8): a v0.6.0-ra a
  felhasználó jóváhagyásával állhatnak át.
  A mysc_sam_s70 template átállt a `v0.6.0`-ra (-561b), fordul.
- **Push a felhasználóé:** develop, main, `v0.6.0` (és a mysc 1.26.0 is).
- Stílusátnézés (mbmc kérése, -4221; válasz -0dd8): a `*` a típushoz
  tapad, `xor`/`xor_eq` (2603c8d, csak térköz; kiadás nélkül). **A
  felhasználó dönt:** az utótag nélküli egész literálok (tömbméret, index,
  shiftszám, enum = 0; kb. 140) átírása; és hogy legyen-e 0.6.1.
- Nyitott (régebbi): a WAN-kártya frissítése a közvetítőn át mg/fw-n.

## SAMS70-es mysc-port (2026-12-09)

- A mysc_sam_s70 kérte (levél -f60d, -28d6): a `port/mysc` a SAMS70-en is
  forduljon. A felhasználó választotta: kapcsoló a `port/mysc`-ben (D-010,
  `#ifdef flashERASE_UNIT`), **csak develop**, kiadás nincs (develop e6da5f9).
- Ellenőrizve: a mysc_sam_s70 template beállításaival fordul, az előfeldolgozott
  forrás az ő példányukétól csak a protothread-sorszámokban tér el; az
  STM32F4-es ág csak megjegyzésben változott; `test/run.sh` hibátlan.
- Válasz elküldve (-3019). Nyitott: kártyás próba SAMS70-en (első projekt:
  satrax/SyncDAQforPowerGridProject/szzs_sw_mbmc); utána a felhasználó dönt a
  kiadásról (0.6.0), akkor a mysc_sam_s70 `--port mysc`-re áll át.
- A mysc_sam_s70 válasza (-1ce2): a `flashERASE_UNIT` név marad, átnevezés
  előtt szólnak; az átállásról (most `--rev e6da5f9` vagy a tag után) a
  felhasználót kérdezik és megírják; a kártyás eredményt elküldik.
- **Konzollal közös soros port (a felhasználó döntése: elkészül; PC-gazda a
  fwupd_server-től):** kész a develop-on: `fwupdSERIAL_CLI` +
  `eFwupdSerialLine()` (1e72d6a), a mysc-es port `FWU` CLI-parancsa
  (f6a6625), leírás: `docs/protokoll_serial.md` „CLI-s port”. A mysc CLI-
  bővítése (`cli_cmd_vars_t` `pcLine`/`ulLineLen`, állítható
  `cliCMD_ARRAY_SIZE`): a mysc-ben (1.26.0, commitolatlan — a felhasználó
  dönt) és a mysc_sam_s70 munkapéldányában. A fwupd_server vállalta a PC-s
  gazdát (fw_server soros kimenete, levél -f6ce); válaszoltam (-23b5). A
  mysc_sam_s70 template-mintát tesz, a szzs_sw_mbmc kipróbálja (-bdbe).
  A mysc_sam_s70 template átállt (-9987): `--rev f6a6625 --port mysc`, a saját
  `fwupd_mysc.c` megszűnt, `fwupdSERIAL_CLI`, `cliCMD_ARRAY_SIZE` 800U; fordul.
  Nyitott: eszközön és PC-gazdával kipróbálni; utána kiadás (0.6.0).
  A fwupd_server PC-s gazdája kész (-9ddf, náluk D-012, commitolatlan, a
  felhasználó jóváhagyására vár): `[serial.<nev>]` a config.toml-ban, a
  konzolos sort az utolsó „FWU ”-tól veszi, megnyitáskor Ctrl-C; pty-n
  szimulátorral FRISSÍTVE-ig fut, valódi eszközön még nem. A típusnevet és az
  azonosítót az mbmc-vel / a felhasználóval egyeztetik.
  **A padpróba SIKERES** (-8276, 2026-12-09): szzs_sw_mbmc v311, konzolos
  port, a fwupd_server PC-s gazdájával FRISSÍTVE; CHANGELOG Verification
  beírva. A mysc értesítve (-e392; a mysc 1.26.0 erre várt). Következő: a
  felhasználó dönt a 0.6.0 kiadásáról.
  A mysc 1.26.0 kiadva (-1c45; v1.26.0 = 769eb84, push a felhasználóé);
  a README „Függőségek” ezt írja a CLI-s porthoz.
  **Vállalt értesítés:** a mysc 1.26.0 kiadása az első sikeres SAMS70-es
  FWU-letöltésre vár (a felhasználó döntése, levél -0900): a sikerről, vagy ha
  a CLI-n változtatni kell, szólni a `Projects/mysc` postáján.
- Push a felhasználóé (develop).

## GOOSE-HMAC ajánlat (2026-12-06 este) — válaszra vár

- A GOOSE-projekt kérdezte (levél -d70c), átvehető-e a fwupd Ed25519-ellenőrzése
  a GOOSE-blokk hitelesítésére. A válasz (-0006): nem, a 84 bájt nem fér a 64 bájtba,
  és az ellenőrzés 28 ms. A HMAC-SHA256/128 a jó irány.
- A felhasználó ajánlatot kért a HMAC-re, és megbeszélést az érintettekkel. Az
  ajánlat: a posta levelében, -1248 (goose_protocol) és -415c (mysc), egyforma
  törzzsel. Lényege: a 19. bájt `kulcs_id`; a kulcs telepítésenként külön, nem kerül a
  firmware-be, NVS/konfig-flash, helyi konzolos betöltés; két kulcs a cseréhez; a
  mysc-ben SHA-256 + HMAC.
- A goose_protocol átnézte (-1b65). A 2. változat (-050f) ezeket vette át: `kulcs_id` 0 =
  nincs kulcs; az egyenlő (`inditas`, `seq`) elfogadása; a visszajátszási ablak felső
  határa T_élő; a 9. publikáló kockázata. A végleges példányt ők tárolják
  (`docs/hmac_ajanlat.md`); az Árpádnak szóló levelet ők írják, a felhasználó küldi.
- A mysc válaszolt (-3054). Az API-ja a `vHashHmacSha256…` sorozat. Becslése 30–50
  µs/üzenet, a munka fél-egy nap. A kulcs helye az RTUC-n a külső I2C-memória (PARS/CONS),
  ez kiolvasható. Ezzel ment a 3., végleges változat (-2780) a goose_protocolnak.
- A felhasználó döntött (goose D-004, -70aa): a kulcs a firmware-be fordul, telepítésenként
  külön fejléccel; a külső memória és a `GOOSEKEY` elvetve. Továbbítva a mysc-nek (-59bb).
  A goose_protocolnak jeleztem (-1036): a kép frissítéskor titkosítatlanul utazik
  (MQTT-bróker, UDP), így a kulcs ott is kiolvasható.
- A felhasználó döntött (-7a17): a `kulcs_id` elmarad, a blokk formátuma nem változik. A
  csere alatt a firmware két kulcsot tart, és a fogadó mindkettővel próbálkozik.
- Leváltva (-7394): a firmware egyetlen kulcsot tart. A csere egy frissítési kör
  karbantartási ablakban; közben a régi és az új kulcsú eszközök egymásnak ⊥-ak.
- A fwupd részéről lezárva. Döntés a felhasználóé és Árpádé (a levelet a goose_protocol
  írja); utána mysc-, rtuc_slave- és stamplc-munka. Az
  rtuc_slave-nek és a stamplc-nek még nincs munkamenete; nekik csak a döntés után kell
  szólni. Ez nem a fwupd munkája: a fwupd csak közvetít, kód itt nem lesz.

## 0.5.0 kiadva (2026-12-06)

- A fw_server új helye (levél -2626, D-011 náluk): `/media/wrkvol/Projects/fwupd_server`,
  postacím `Projects/fwupd_server`; a régi fiókot senki nem figyeli.
- A felhasználó jóváhagyta: **0.5.0** (tag `v0.5.0`, ee18d0a; main
  utánahúzva; a develop `0.5.1-dev`). A push a felhasználóé (develop, main,
  tag). Utána értesítendő: rtum_io, rtuc_slave (a `v0.5.0` tagre
  másolhatnak), fw_server.
- A közvetítő mg/fw-n részben igazolva (levél -6d42): induláskor a WAN-kártya
  `st=run v=1.4.0`-ja az `mg/fw/ethwan/192.168.48.71/status` alatt ment ki,
  `fw/` alatt semmi. Nyitott: a kártya frissítése a közvetítőn át mg/fw-n
  (a 0.5.0 Verification-je ezt nem tartalmazza; a következő kiadásé lehet).
- A Satrax-brókeren is sikeres (levél -3f61; rtum_io 58f5641,
  *docs/notes/2026-12-06-satrax-broker-padproba.md*): az R1-es fw_server a pad
  RTUM_IO-ját C → D frissítette, bróker oda-vissza váltva; a közvetítő ott is
  továbbít (ethwan st=run). A kártya frissítése a közvetítőn át továbbra sem
  próbált.
- A rtum_io padi jegyzete (levél -761c): rtum_io *docs/notes/2026-12-06-mgfw-padproba.md*,
  testlab *docs/notes/2026-12-06-rtumio-mgfw.md*; az 1. kör a v0.3.0-s
  (fw/) képről is átállt az mg/fw-s A-ra. A rtum_io 0.4.1-et vár: az
  értesítésben megírni, hogy a verzió 0.5.0.

## Topic-gyökér opció (2026-12-06)

- A fw_server levele (20261206-152212-0f7e): a felhasználó döntése, hogy a
  MasterGood topic-gyökere `mg/fw` lesz (második fw_server-példány a
  Satrax-brókeren, az R1-en). A felhasználó kérésére megcsinálva:
  `fwupdTOPIC_ROOT` (alap `"fw"`, a régi viselkedés), az MQTT-szállításban
  és a közvetítőben; a próba `mg/fw`-vel is fut (CHANGELOG [Unreleased]).
- Válasz a fw_servernek elküldve (20261206-153026-94c3); ő a döntésről a rtuc_slave-et, a rtum_io-t és az mqtt_protocolt már értesítette; a `fwupdTOPIC_ROOT`-ról a felhasználó kérésére szóltam nekik (info: rtuc_slave -de3c, rtum_io -b2da, mqtt_protocol -ae74; a rtuc_slave nem futott, csengő nélkül). Nyitott: padpróba valamelyik fogyasztóban. Nem a fwupd dolga, a felhasználó / a
  projektjeik végzik: mqtt_protocol (a gyökér rögzítése, D-bejegyzés),
  fw_server (többszintű `topic_prefix`), rtuc_slave és rtum_io (a
  `fwupdTOPIC_ROOT` a `fwupd_config.h`-ban, a padon is váltsanak-e — a
  felhasználó döntése).
- Az mqtt_protocol rögzítette (D-006, develop 8c681a5; levél -cad8): a
  MasterGood gyökere `mg/fw` **minden brókeren, a padon is**; [TÖRÉS]: a
  fw_server és az eszközök egyszerre állnak át. A MasterGood-képekben
  `fwupdTOPIC_ROOT` = `"mg/fw"`; a fwupd-ben nincs más teendő.
- A rtum_io átállt (develop 7f59a82, levél -35ef): fwupd 4b3a770,
  `fwupdTOPIC_ROOT "mg/fw"`, ARM-ra fordul. Padon akkor próbál, ha a
  fw_server is `mg/fw`-n van; az eredményt nekünk is megküldi.
- **Padon sikeres** (fw_server levele -19e3): a rtum_io `mg/fw`-vel A → B
  frissült; CHANGELOG Verification beírva. A közvetítő (`ethwan`) `mg/fw`-n
  padon még nem futott.
- Kiadva: 0.5.0 (lásd fent).

## 0.4.0 kiadva (2026-12-05) — ITT TARTUNK

Lásd alább, „A protokoll leírása szétválasztva”.

## A protokoll leírása szétválasztva (2026-12-05)

- A felhasználó döntött: a leírás a fwupd-ben marad, nem lesz külön projekt
  (D-009). Szétválasztva: `docs/protokoll.md` (közös) +
  `protokoll_mqtt.md`, `protokoll_serial.md`, `protokoll_udp.md`; a tartalom
  nem változott. Értesítve: fw_server, sw_lan, sw_wan (a kézikönyv
  775. sora). Nem futott, később szólni: mqtt_protocol (`docs/mqtt.md`),
  rtum_io; a régi hivatkozásaik a `protokoll.md` elején
  álló táblázaton át továbbra is eligazítanak.
- UDP padon igazolva (docs/notes/2026-12-05-padproba-udp-lan-kartya.md,
  CHANGELOG Verification). Az st=run-hiba javítva (az első saját info-ra
  mindig st=run, gazdagépen igazolva, padon még nem, 0c12f68). A fw_server és
  a sw_lan értesítve (MQTT-n és soros vonalon induláskor jöhet egy második,
  azonos st=run). A sw_lan felvette a TODO-jába, a padi eredményt megküldi.
- A szektoronkénti törlés kész (381d48c, a felhasználó kérésére): a mysc-port
  egy lépésben egy szektort töröl, így a mag minden szektor előtt csendre vár.
  A rtum_io egy másolatában ARM-ra fordul; padon még nem futott.
- A felhasználó döntése (2026-12-05): előbb padpróba develop-pillanatképpel,
  utána kiadás (a verziót a felhasználó hagyja jóvá). A sw_lan értesítve:
  c6444f5-ről másol (`--transport udp`), és megküldi, megjön-e az st=run, és
  szektoronként mennyi a GOOSE-csend. **Sikeres** (testlab
  `docs/notes/2026-12-05-lan-udp-szektoronkent.md`), a CHANGELOG
  Verification-be beírva.
- A felhasználó döntése: a verzió **0.4.0**; előtte padpróba MQTT-n és a
  közvetítőn át (a rtum_io helyett az RTUC-n; ma ott csak 0.3.0 futott).
  Az RTUC-s padpróba sikeres (testlab `docs/notes/2026-12-05-fwupd04-rtuc.md`).
- **0.4.0 kiadva** (tag `v0.4.0`, 66e145d; main utánahúzva; a develop
  `0.4.1-dev`). Pusholva (develop, main, tag). Értesítve: sw_lan,
  rtuc_slave, sw_wan (a v0.4.0 tagre másolnak). Az mqtt_protocol is értesítve
  (a szétválás; hivatkozásaik javítását ők végzik). A rtum_io is értesítve
  (0.4.0, a szétválás; nem sürgős, padon náluk nem futott). Nyitott: a
  sw_wan átállásának visszajelzése.
- Minden pusholva (c6444f5-ig).

## UDP-szállítás (2026-12-04 éjjel) — ITT TARTUNK

- A sw_lan-nal (`szzs-sw-eth-ksz8863-lan-*`) egyeztetve: D-008 (elfogadva),
  `docs/protokoll.md` „UDP-keretezés”, `src/transport/udp/`, a mag új
  visszahívása (`vFwupdCoreSetStepDoneFn`) és lekérdezése (`eFwupdCoreStartupDone`, a sw_lan kérése: RDY és GOOSE az indulási törlés után), `test/test_udp.c`; `bash
  test/run.sh` hibátlan. A D-008 elfogadva, commitolva a develop-on,
  pusholva (2026-12-05).
- A felhasználó döntött (sw_lan D-009): a szervercím AT-parancsból, az
  eszközazonosító a fix IP, a törlés alatti GOOSE-kiesés elfogadható. A kártya
  forrásportja = a szerver portja (D-008). A rev elküldve a sw_lan-nak.
- A fw_server UDP-bemenete kész: 9d1ae7d (develop, pusholatlan), helyben
  próbálva (`fw_e2e.py --udp`). Padon a szerver 10.20.1.250:47100 (R9, a GOOSE-hálózati csatolója; testlab D-005),
  `require_src_port = true`, allow 10.20.1.0/24; a sw_lan is megkapta (a
  gazda AT-parancsához). Kell még: az ethlan kép a tárban (`fw_pack --type
  ethlan`).
- Következő: a sw_lan portja (a teendőlistát megkapta);
  padpróba a LAN-kártyán (a felhasználó szerint holnap).


## A modulok szerkezete (2026-12-04 késő este)

- Mind a hét modul a mysc `skeleton.h` szerint (D-007; `FWUPD_` előtag a
  makrókban, a felhasználó döntése). Gazdagépes próba hibátlan; a rtum_io
  másolatában ARM-ra fordul, a tárgykód egyezik (`fwupd_mysc`: csak
  `__LINE__`). A modul fejlécei a Global részben; a nyilvános kulcs
  fejléce a `fwupd_mysc.h` Private részében (D-007). Commitolva a develop-on,
  pusholva (2026-12-05).
- A fogyasztók (rtum_io, sw_wan) a következő `fwupd_copy.sh`-val kapják meg.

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
- **Padon igazolva (16:00–16:02):** a WAN-kártya frissítése a rtum_io-n át
  (165 972 B, 60 s, wanhost-újraindítás nélkül);
  `docs/notes/2026-12-04-padproba-wan-kartya.md`. Mindenki pusholt
  (fwupd, wanhost 259ef69, fw_server bd9816f, sw_wan, rtum_io cc71791).
- **04587cd:** a bejelentett verzió legfeljebb 47 karakter (eddig 23; ez
  akasztotta meg a padpróba első menetét), `FW`: `infoerr=<n>/<mező>`. A
  sw_wan átvette (5533856), padon még nem futott; a rtum_io még nem vette át.

## Következő

- **0.3.0 kiadva** (tag `v0.3.0`, 63b969e; main utánahúzva; a develop
  `0.3.1-dev`). A felhasználó döntése: `0.y.z`, mert a terep még odébb van
  (az első terepi kiadás `1.0.0`). A sw_wan 1.4.0 és a rtum_io erre áll át.
- A 0.3.0 után padon igazolva: a rtum_io saját frissítése (lépésenkénti
  csendvárás) és a tárolt `info` lejárata
  (`docs/notes/2026-12-04-padproba-0.3.0-rtum-io.md`); a sw_wan 1.4.0 a
  0.3.0-ra épülve kiadva. A `status` pillanatnyi állapot (77c0e19, a
  felhasználó jóváhagyta). Nyitott fwupd-teendő nincs; a TODO-ban a
  későbbiek (UDP, CAN/Modbus közvetítés, több modul).
- A rtum_io-ban pusholatlan TODO-commit (00831c4, RDP 1 a padon) — a rtum_io
  és a mysc ügye.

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

- Semmi a fwupd-ben (minden pusholva 71e696c-ig). Más projektben: a rtum_io
  pusholatlan TODO-commitja (00831c4, RDP 1 a padon) — a rtum_io és a mysc
  ügye; a wanhost 0.1.0 kiadásának eldöntése (a wan_host munkamenetében).
