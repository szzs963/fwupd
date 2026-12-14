# Changelog

A projekt minden említésre érdemes változása ebben a fájlban szerepel.
Formátuma a [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), verziószámozása a
[Semantic Versioning](https://semver.org/spec/v2.0.0.html) ajánlásán alapul; a részletes
szabályokat a `/media/wrkvol/Projects/claude/common/changelog.md` írja le.

## [Unreleased]

### Added

### Changed

### Deprecated

### Removed

### Fixed

### Security

### Dependencies

### Verification

- A 0.8.0 `fwupdSERIAL_CLI_CMD`-je kártyán: szzs_sw_mbmc (ATSAMS70Q20, v311; `fwupdSTALE_INVALIDATE`, D-cache be) a J9-en át, a SAM9X60 sdaqd-jének relay-ével (fwupd 0.7.0, MQTT), fw_server 0.1.1-dev, chunk 512; 1 frissítés OK (405 darab, 69 s, kb. 3 kB/s; datadrop 0, badline 0, lost 0). A mérés a javasolt lekérdezéssel (`eFwupdCoreState()`, `eFwupdCoreStartupDone()`) a törlés előtt leállt, 0 elveszett blokk. A konzolos út (`FWU` CLI-parancs) a 8f4789b-vel (kódban azonos a 0.8.0-val): 1 frissítés OK. Részletek: sw_sam9x60_app *docs/notes/2026-12-14-fwu-proba.md*, szzs_sw_mbmc *docs/notes/2026-12-14-fwu-j9-proba.md*.

## [0.8.0] - 2026-12-14 17:21

### Added

- Új opció, `fwupdSERIAL_CLI_CMD`: a soros szállítás a saját vonaláról (pl. egy közvetítőtől) és a konzol `FWU` CLI-parancsából is fogad sorokat; a válasz az utolsó kérés útján megy (*fwupd_serial.c*, *fwupd_mysc.c*).
  - új függvény: `eFwupdSerialSrc()` (`E_FWUPD_SERIAL_SRC_LINE` / `E_FWUPD_SERIAL_SRC_CLI`); a projekt `eFwupdSerialPortSend()` / `eFwupdSerialPortTxDone()`-ja e szerint választ utat
  - alapértéke: nincs megadva; a sima soros mód és a `fwupdSERIAL_CLI` változatlan; a `fwupdSERIAL_CLI` és a `fwupdSERIAL_CLI_CMD` együtt fordítási hiba
  - egyszerre egy gazda frissít
  - Részletek: DECISIONS.md D-012, *docs/protokoll_serial.md*, *docs/architektura.md*

### Verification

- `fwupdSERIAL_CLI_CMD`: gazdagépes próba (`test_serial_clicmd`, vonal és konzol váltakozva, 0 rossz útú válasz); ARM-fordítás a mysc_sam_s70 beállításaival. Kártyán még nem.
- Az opciót nem használó fogyasztó: rtum_io (STM32F4, MQTT) fordul.
- A 0.7.0 `fwupdSTALE_INVALIDATE`-je kártyán: szzs_sw_mbmc (ATSAMS70Q20, v311), mysc_sam_s70 0.2.0.dev.1, soros szállítás a konzolon, fw_server; 4 frissítés, mind OK. Az első induláskor egy 8 KB-os törlés, 0 elveszett ADC-blokk (előtte frissítésenként 10–11); a bootloader az érvénytelenített tárat nem másolta vissza. Részletek: szzs_sw_mbmc *docs/notes/2026-12-14-overrun-flashtorles.md*.

## [0.7.0] - 2026-12-14 15:26

### Added

- Új opció, `fwupdSTALE_INVALIDATE`: a frissítés utáni első induláskor a mag az elavult tárnak csak az elejét törli (mysc: az első szektort, SAMS70-en egy 8 KB-os egységet), a teljes törlés helyett (*fwupd_core.c*, *fwupd_mysc.c*).
  - alapértéke: nincs megadva; a viselkedés változatlan (teljes törlés)
  - a port új függvénye, `eFwupdPortInvalidateStore()`, csak az opcióval kell; a mysc-es port megadja
  - SAMS70-en 30 megszakítás-tiltás (8 KB-onként 15–35 ms) helyett egy
  - Részletek: DECISIONS.md D-011, *docs/mysc.md*

### Verification

- `fwupdSTALE_INVALIDATE`: gazdagépes próba (*test_host.c* 10., opcióval és anélkül); opcióval és anélkül fordul a szzs_sw_rtum_io-ban (STM32F4) és a mysc_sam_s70 template beállításaival (SAMS70). Kártyán még nem próbáltuk; az első kártyás próba a szzs_sw_mbmc-ben lesz.

## [0.6.0] - 2026-12-09 15:24

### Added

- A mysc-es port a SAMS70-en (Cortex-M7, mysc_sam_s70) is fordul: `--port mysc`, a családot a mysc `flash.h`-ja választja (`flashERASE_UNIT`) (*fwupd_mysc.c*).
  - SAMS70-en a törlés lépése a 8 KB-os törlési egység, a tár visszaolvasása előtt a Cortex-M7 D-cache-ét érvényteleníti
  - az STM32F4-es ág változatlan; a tár eleje és vége ott is törlési-egység-határ legyen
  - Részletek: DECISIONS.md D-010, *docs/mysc.md* „Törlés”
- Soros szállítás konzollal közös (CLI-s) porton: `fwupdSERIAL_CLI` opció és `eFwupdSerialLine()` (*fwupd_serial.c*, *fwupd_serial.h*).
  - a fwupd ekkor nem olvas a vonalról; a sort a projekt `FWU` CLI-parancsa adja át, a válasz a `eFwupdSerialPortSend()`-en megy
  - alapban nincs bekapcsolva: aki nem adja meg, annál a soros szállítás változatlan
  - a mysc-es portban az `FWU` CLI-parancs (*fwupd_mysc.c*); ehhez mysc ≥ 1.26.0 vagy mysc_sam_s70 (a CLI a nyers sort is átadja), és a `cliCMD_ARRAY_SIZE` legalább `fwupdSERIAL_LINE_MAX + 2` (fordítási hiba, ha kisebb)
  - Részletek: *docs/protokoll_serial.md* „CLI-s port”

### Verification

- SAMS70: a mysc_sam_s70 mintaprojektjének (template) fordítási beállításaival `arm-none-eabi-gcc`-vel fordul; az előfeldolgozott forrás a projekt eddigi saját példányáétól csak a protothread-sorszámokban tér el. Kártyán: lásd lent (szzs_sw_mbmc).
- STM32F4: az ág a v0.5.0-étól csak megjegyzésben tér el; `bash test/run.sh` hibátlan.
- CLI-s soros út, mysc-es `FWU` parancs: a mysc_sam_s70 template beállításaival (munkapéldány, CLI-bővítéssel) `fwupdSERIAL_CLI`-vel és `cliCMD_ARRAY_SIZE=800U`-val fordul; a 192U-s alapérték a várt fordítási hibát adja.
- CLI-s soros út: gazdagépen (`bash test/run.sh`, a soros próba CLI-modellel is: a sorokat a `eFwupdSerialLine()` kapja) hibátlan.
- SAMS70, kártyán (2026-12-09): a szzs_sw_mbmc (v311, fwupd f6a6625, `--transport serial --port mysc`, `fwupdSERIAL_CLI`) a konzollal közös porton (J-Link VCOM, 115200 baud, 256 B-os darab) a fwupd_server PC-s gazdájával frissült: törlés 11 s, 252 darab 76 s alatt ismétlés nélkül, újraindulás után FRISSÍTVE; az aláírás ellenőrzése rendben. Részletek: fwupd_server *docs/notes/2026-12-09-mbmc-soros-padproba.md*.

## [0.5.0] - 2026-12-06 15:55

### Added

- A topicok gyökere fordítási opció: `fwupdTOPIC_ROOT` (*fwupd_config.h*), többszintű is lehet (MasterGood: `"mg/fw"`); az MQTT-szállításra és a közvetítőre is érvényes.
  - alapértéke `"fw"`: aki nem adja meg, annál a topicok változatlanok
  - a topic-pufferek mérete a gyökér és a típus hosszából számolódik (eddig az info/req/data fix 48 bájt)
  - Részletek: *docs/protokoll_mqtt.md* „Topicok”

### Verification

- Gazdagépen (`bash test/run.sh`): az MQTT-szállítás és a közvetítő próbája `fw` és `mg/fw` gyökérrel is hibátlan.
- Padon, a rtum_io-ban (develop 7f59a82, fwupd 4b3a770, `fwupdTOPIC_ROOT "mg/fw"`; 2026-12-06): a fw_server `--prefix mg/fw`-vel frissítette a pad RTUM_IO-ját az A-képről a B-re (102384 B, chunk 512, újrakérés nélkül; reboot után 25 s-mal st=run az új képpel); minden status az `mg/fw/rtumio/<IP>/status` alatt. A közvetítő (`mg/fw/ethwan/...`) padon még nem futott.
  - Részletek: a fw_server levele (posta 20261206-155443-19e3), a szerver naplója az R9-en: `~/fwserver-2026-12-06d.out`

## [0.4.0] - 2026-12-05 17:16

### Added

- UDP-szállítás: a darabprotokoll UDP-datagramokban, az eszköz kérdez (`poll`), a szerver a feladónak válaszol (*src/transport/udp/*, `fwupd_copy.sh --transport udp`, D-008).
  - a kapcsolatot a projekt adja: `fwupd_udp_port.h`, a vétel a `vFwupdUdpReceive()`-vel
  - új beállítások: `fwupdT_POLL_MS` (alap 60 s), `fwupdUDP_STEP_DONE` (alap 0)
  - a protokoll: *docs/protokoll_udp.md*
- A mag a törlés minden csendre vart lépése után meghívhat egy visszahívást (`vFwupdCoreSetStepDoneFn()`); alapból nincs, a többi szállítás viselkedése változatlan (*fwupd_core.c*).
- `eFwupdCoreStartupDone()`: igaz, ha a mag elhagyta az indulást, és az indulási törlés (elavult tár, csendre várás nélkül) is véget ért; a projekt eddig visszatarthatja, amit a törlés zavarna (*fwupd_core.c*, D-008).

### Changed

- A protokoll leírása szétvált: a közös üzenetek a *docs/protokoll.md*-ben, a keretezés szállításonként a *docs/protokoll_mqtt.md*, *docs/protokoll_serial.md*, *docs/protokoll_udp.md*-ben (D-009).
  - a protokoll nem változott; a korábbi szakaszok új helyét a *docs/protokoll.md* eleje sorolja fel
  - akinek a hivatkozása a „Topicok”, „Soros keretezés” vagy „UDP-keretezés” szakaszra mutat, igazítsa át
- A modulok fejléce háromrészes lett a mysc `skeleton.h` szerint (Global, Private, External); a modul állapota és prototípusai a fejléc Private részében (*src/\*/\*.h*, D-007).
  - a működés nem változott; a nyilvános függvények és típusok ugyanazok
  - a *fwupd_mysc.h* belső makrói (`fwupdmyscTABLE_SEARCH`, `fwupdmyscMD5_STEP`, `fwupdTHREAD_ID_CMD_FW`) a modulon kívül nem látszanak

### Fixed

- Egy frissítés után a szerver nem kapta meg az új kép `st=run`-ját, ha az indulási status elveszett (UDP-n az ARP miatt): az eszköz a saját képre szóló bejelentésre csak 10 perc múlva ismételte; most az indulás utáni első ilyen bejelentésre mindig küldi (*fwupd_v2.c*).
  - minden szállításon; induláskor legfeljebb egy fölösleges `st=run` (ha az indulási nem veszett el)
  - 0.1.0 óta (a `p=2` óta)
- A mysc-es port a tárat egy lépésben törölte, ezért a mag csak az első szektor előtt várt a kapcsolat csendjére: a többi szektor törlése alatt (LAN-kártyán kb. 2,4 s egyben) a soros sorok és a datagramok elveszhettek; most egy lépés egy szektor (*fwupd_mysc.c*).
  - a csendre várás most minden szektor előtt érvényesül (D-006, D-008)
  - a teljes törlés ideje nem változik, csak szektoronként szakad meg
  - 0.3.0 óta (azóta vár a mag lépésenként; addig a törlés elején várt, és ez a port egy lépésében érvényesült)

### Verification

- A szektoronkénti törlés (*fwupd_mysc.c*): a rtum_io egy másolatában ARM-ra figyelmeztetés nélkül fordul (Arm GNU Toolchain 14.2.rel1); `bash test/run.sh` hibátlan (a mysc-es portot nem fedi).
- Az `st=run`-javítás és a szektoronkénti törlés padon a LAN-kártyán (sw_lan 7c03fb4 a fwupd `c6444f5`-tel, UDP, fw_server az R9-en), két frissítés: mindkettő `st=run`-nal zárult (26,7 s-mal a reboot után, a poll előtt; az első `info` után még egy); a szektoronként törlő képnél két lépés, a GOOSE-kiesés 1,0 s és 0,1 s (egy lépésben 2,1 s volt), az erase–dl köz 2,5 s-ról 7,2 s-ra nőtt (a két szektor közt kb. 4 s csendvárás). Részletek: testlab *docs/notes/2026-12-05-lan-udp-szektoronkent.md*.
- Ugyanez MQTT-n és a közvetítőn át az RTUC-0001-en (rtuc_slave 439dfc9 a fwupd `c6444f5`-tel, mqtt + relay; sw_wan 2bed671, soros): az RTUC saját frissítése és a WAN-kártya két frissítése sikeres, `cardresets=0`, a GOOSE nem esett ki. Az RTUC két `st=run`-t küldött (induláskor és az első `info`-ra); a kártya egyet, mert soros vonalon az `id` előtt nem jelent, és a közvetítő utána rögtön továbbadja a tárolt `info`-t. A kártya szektoronkénti törlése alatt a közvetítő `busy` +1, `timeouts` +4 (mint a régi maggal). A rtum_io-ban padon nem futott. Részletek: testlab *docs/notes/2026-12-05-fwupd04-rtuc.md*.
- Az UDP-szállítás: `bash test/run.sh` (*test/test_udp.c*: 60 000 B, 1024 B-os darab, minden datagram kétszer, 5% veszteség; idegen és hibás datagram; kapcsolat nélkül).
- Az UDP-szállítás padon a LAN-kártyán (sw_lan a fwupd `b2b5244`-vel, mysc 1.22.2.dev.1, fw_server az R9-en): három frissítés, az utolsó kettő `st=run`-nal zárult (167 KB, chunk 1024, 40 ms-os ütemmel 6,5 s); az elsőnél az `st=run` az ARP miatt elveszett, a sw_lan portja javította (*docs/notes/2026-12-05-padproba-udp-lan-kartya.md*).
- A szerkezetváltás (D-007): `bash test/run.sh` hibátlan; a rtum_io egy másolatában ARM-ra fordul (Arm GNU Toolchain 14.2.rel1), a fwupd-modulok tárgykódja a debug-információ nélkül bájtra egyezik a 0.3.0-éval, a *fwupd_mysc.c*-é a protothread `__LINE__`-értékein kívül. Padon nem futott.

## [0.3.0] - 2026-12-04 16:35

### Added

- Soros szállítás (*src/transport/serial/*, D-006): a v2-üzenetek
  „FWU <fajta> ...*<CRC>” sorokban, az eszköz passzív (a gazda vezérel: `id`,
  `info`, `data`, `poll`; válasz: `req`, `status`, `ok`, `busy`, `noid`).
  Port: *fwupd_serial_port.h*; másolás: `fwupd_copy.sh --transport serial`.
  - az eszközazonosítót a gazda adja: `pcFwupdSerialDeviceId()`
  - gazdagépes próba: *test/test_serial.c* (rontott sorok, több ablak, törlés)
  - az `id`-re az eszköz az állapotával (`status`) válaszol

- Közvetítő (*src/relay/*, D-005, D-006): a gazda (pl. RTUM, RTUC) egy soros
  vonalon lévő eszköz (WAN-kártya, `ethwan`) nevében szól a fw_server felé, a
  saját MQTT-portján, a saját frissítésével közösen. Port:
  *fwupd_relay_port.h* (vonal + „tartás”); másolás:
  `fwupd_copy.sh --transport mqtt --port mysc --relay`.
  - bekapcsolja a `fwupdRELAY_TYPE` a *fwupd_config.h*-ban; nélküle a mysc-es
    port viselkedése változatlan
  - az `FW` kimenet a közvetítő két sorával bővül (`relay ...`)
  - a „tartás” (`vFwupdRelayPortHold()`) a kártya törlése alatt és
    `st=reboot` után a `noid`-ig (legfeljebb `fwupdRELAY_T_REBOOT_MAX_MS`,
    60 s) tart: a gazda ne forgalmazzon felé és ne indítsa újra
  - a tárolt `info`-t a kártya újraindulása után csak 150 s-ig adja tovább
    (`fwupdRELAY_T_INFO_MAX_MS`): leállt szervernél nem indít letöltést
  - gazdagépes próba: *test/test_relay.c* (gazda és kártya együtt)

### Changed

- A tár törlése minden lépése (mysc: szektor) előtt csendes kapcsolatra vár,
  lépésenként legfeljebb `fwupdT_IDLEWAIT_MS`-ig; eddig csak a törlés
  kezdetén (*fwupd_core.c*). MQTT-n a WAN-kártya „csendes?” jelzését így
  szektoronként nézi; a soros szállítás ezzel enged egy szektort a válasza
  kimenete után.

- A v2-üzenetek eszközoldali menete (info és data értelmezése, status, req,
  ablak, idők, számlálók) az MQTT-szállításból a szállítástól független
  *src/core/fwupd_v2.c*-be került; az MQTT-szállításban a topicok, a
  data-feliratkozás és a küldés maradt. Előkészület a soros szállításhoz
  (D-006).
  - a projekt felé a viselkedés és az `FW` kimenet változatlan; a fordításba
    a *core/fwupd_v2.c* is bekerül (a `core/*.c` ezt lefedi)
  - a `fwupd_mqtt_stat_t` helyett `fwupd_v2_stat_t` (`pxFwupdMqttStat()`
    marad)

### Fixed

- A bejelentett verzió (`info v=`) 23 karakter fölött az egész `info`-t
  érvénytelenné tette: az eszköz nem kezdett letöltést, csak az `infoerr`
  nőtt (0.1.0 óta; pl. `1.3.2-dev.5+gd3f182a.dirty`). Most 47 karakterig
  elfogadja (`fwupdVER_MAX`, beállítható), és az `FW` kimenet az `infoerr`
  után a hibás mezőt is mutatja (`infoerr=3/v`) (*fwupd_v2.c*,
  *fwupd_core.h*, *fwupd_config_default.h*).

### Verification

- `bash test/run.sh` hibátlan (MQTT, soros, közvetítő).
- Padon a WAN-kártya frissítése a rtum_io-n át (R9, fw_server bd9816f):
  kártya sw_wan + fwupd 3dea395 (serial), gazda rtum_io cc71791 (fwupd b717a9d
  `--relay`, wanhost 259ef69); 165 972 B, 60 s, wanhost-újraindítás nélkül.
  Utána padon: a verziókorlát (04587cd, 27 karakteres `v=`), és a kártyán a
  válasz alatt beérkező kérdés kivárása (535753e: a letöltés alatt 0
  időtúllépés). Padon nem próbált: a tárolt `info` lejárata (9ebf2be), és a
  rtum_io saját frissítése ezzel a fwupd-del (a lépésenkénti csendvárás
  MQTT-n). Részletek: *docs/notes/2026-12-04-padproba-wan-kartya.md*.

## [0.2.0] - 2026-12-04 12:43

### Added

- `tools/fwupd_copy.sh --rev <tag>`: a másolat egy tag (vagy commit) tartalmából.
- `hw=<hardverazonosító>` mező minden `status`-ban, az `st=` után
  (*fwupd_mqtt.c*, *docs/protokoll.md*); a fw-szerver ebből ismeri fel a
  hardvercserét.
  - a `p=2` marad; a fw-szerver `parse_status`-a a mezőt elfogadja
  - DECISIONS.md D-003
- *src/core/fwupd_transport.h*: a szállítás közös felülete
  (`eFwupdTransportInit`, `vFwupdTransportTask`, `vFwupdTransportAbort`,
  `vFwupdTransportStatusText`), amelyet a platformport hív; előkészület a
  további szállításokhoz (UDP, CAN, Modbus, soros).
  - a projekt felé nincs változás: `eFwupdMyscInitialize()`, `FW` parancs,
    *fwupd_config.h*, *fwupd_mqtt_port.h* ugyanaz; az MQTT-szállítás
    `eFwupdMqttInit`, `vFwupdMqttTask`, `vFwupdMqttAbort`,
    `vFwupdMqttStatusText` függvényei ezekre változtak
  - DECISIONS.md D-004
- Az `FW` konzolparancs második sora a két azonosító: `dev=`, `hw=` (`(none)`,
  ha üres vagy hibás).

### Changed

- [TÖRÉS] A status topic és a `req` `id=` mezője az eszközazonosító, amelyet a
  projekt ad a kötelező `fwupdDEVICE_ID()`-val; a hardverazonosítót a kötelező
  `fwupdHW_ID()` (*fwupd_config.h*). Eddig mindkét helyen a kliensazonosító állt.
  - teendő: a projekt `fwupd_config.h`-jába a két makró (minta:
    *config/fwupd_config.h.example*); hiányuk fordítási hiba
  - amíg valamelyik üres vagy hibás (`[A-Za-z0-9_.-]`, 1–64 karakter), sem
    `status`, sem `req` nem megy ki
  - a `fwupdCLIENT_ID_MAX` helyett `fwupdDEVICE_ID_MAX` (és új `fwupdHW_ID_MAX`);
    a régi név megadása fordítási hiba
  - DECISIONS.md D-002
- [TÖRÉS] Új szerkezet: `src/mqtt/` → `src/transport/mqtt/`; az MQTT-felület
  (`mqtt_if.h`) helyett a szállítás portja, *fwupd_mqtt_port.h*, amelyet a
  projekt valósít meg a saját MQTT-kliensére.
  - függvények: `vFwupdMqttPortSubscribe`, `vFwupdMqttPortUnsubscribe`,
    `eFwupdMqttPortPublish`, `eFwupdMqttPortIsConnected`,
    `eFwupdMqttPortIsIdle`, `ulFwupdMqttPortRxMax`, és az `eConfirmed` mező
    helyett `eFwupdMqttPortIsSubscribed`; típus: `fwupd_mqtt_sub_t` (a
    megvalósítás mezői helyett egy `pvImpl`)
  - a `pcMqttIfGetClientId()` megszűnt: a kliensazonosító a kliens beállítása
  - másolás: `fwupd_copy.sh --transport mqtt --port mysc` (a `--modem` helyett);
    a szkript a korábbi másolat megszűnt könyvtárait is törli
  - DECISIONS.md D-001

### Removed

- [TÖRÉS] A WAN-kártya kezelője (`src/modem/sw_wan/`, `wanmqtt`,
  *config/wanmqtt_config.h.example*, *docs/sw_wan.md*) kikerült: saját repója
  `../satrax/MasterGoodProject/szzs_sw_eth_ksz8863_wan_host` (modul: `wanhost`).
  - teendő: a projekt onnan veszi át, és valósítja meg rá a *fwupd_mqtt_port.h*-t
  - az ott folytatódó `rxbadto`/`rxbadtrail` bontás (601e9af) ezzel innen kikerült
  - DECISIONS.md D-001

### Verification

- `bash test/run.sh` hibátlan, új esettel: késve megjelenő azonosítók.
- A rtum_io-ban (be551b7, wanhost 0.1.0-dev 20f213a, illesztés:
  *src/fwupd_mqtt_wanhost.c*) hibátlanul fordul (2026-12-03).
- Padon (2026-12-04, RTUM + WAN-kártya, R9 pad-bróker, fwupd `ae6ff61`):
  teljes frissítés MQTT-n, 190 × 512 B, hiba nélkül; újraindulás az új
  képpel, a status topic az IP-vel, `hw=` a `status`-ban (a `run` üzenet
  szó szerint is). Nem igazolt: az `rxbad` bontása hibás üzenettel.
  - Részletek: *docs/notes/2026-12-04-padproba-0.2.0-dev.md*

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
