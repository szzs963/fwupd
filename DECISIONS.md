# Döntések

Szabályok: `/media/wrkvol/Projects/claude/common/feljegyzesek.md`.
A bejegyzések csak bővülnek; egy döntés megváltozásakor új bejegyzés készül.

<!--
## D-001: <a döntés tárgya> (ÉÉÉÉ-HH-NN)

**Állapot:** elfogadva

**Helyzet:**

**Döntés:**

**Indoklás és elvetett lehetőségek:**

**Következmények:**
-->

## D-001: A fwupd csak firmware-frissítés; a kapcsolatot a projekt adja (2026-12-03)

**Állapot:** elfogadva (a felhasználó, 2026-12-03)

**Helyzet:** a csomag a rtum_io D-010-e szerint „a firmware-frissítés és az
MQTT közös csomagja” volt: benne a frissítési mag, az MQTT-darabprotokoll, egy
MQTT-felület (`mqtt_if.h`) és a WAN-kártya kezelője (`src/modem/sw_wan/`,
`wanmqtt`). A könyvtárnevek nem mondták meg, mi van bennük (`src/mqtt/`-ben a
frissítés szállítása és az MQTT-kliens felülete együtt), és egy LoRaWAN-os vagy
WiFi-s (szoftveres MQTT-klienses) projekt is használni fogja.

**Döntés:**
- A fwupd csak firmware-frissítés. A kapcsolat (MQTT-kliens: WAN-kártya,
  Quectel-modem, szoftveres kliens) és a platform a projekté; a fwupd a
  portjain át kéri őket.
- Szerkezet: `src/core/` (mag + `fwupd_port.h`), `src/transport/<t>/`
  (szállításonként, saját porttal; ma `mqtt/` a `fwupd_mqtt_port.h`-val, később
  pl. `lorawan/`), `src/port/<p>/` (a `fwupd_port.h` megvalósítása; ma `mysc/`).
  Másolás: `fwupd_copy.sh --transport <t> --port <p>`.
- A WAN-kártya kezelője saját repót kap:
  `../satrax/MasterGoodProject/szzs_sw_eth_ksz8863_wan_host` (modul: `wanhost`),
  mert a kártya MasterGood-specifikus, és az MQTT-t maga a kártya valósítja meg;
  a kezelő a kártyát kezeli, nem MQTT-kliens. A fwupd-ből kikerül.

**Indoklás és elvetett lehetőségek:**
- Elvetve: az MQTT-kliens mint a csomag közös szolgáltatása (`src/mqtt_client/`
  a fwupd-ben) — a fwupd így nem a frissítésről szólna, és a frissítéstől
  független kódot tartana karban.
- Elvetve: a kezelő vissza a rtum_io-ba — a kézi másolást a rtum_io D-008 →
  D-010 már elvetette.
- Elvetve: az átnevezés későbbre halasztása — még nincs több fogyasztó, most a
  legolcsóbb.

**Következmények:**
- A projekt valósítja meg a `fwupd_mqtt_port.h`-t a saját MQTT-kliensére (a
  rtum_io a `wanhost`-ra). A kliensazonosító a kliens beállítása, a fwupd nem
  látja.
- A rtum_io D-010 a csomag tartalmát illetően leváltva (a rtum_io munkamenete
  vezeti át).
- A `fwupd_mysc.c` a feladatból az MQTT-szállítást hívja; egy második
  szállításnál ez szétválasztandó.

## D-002: Az eszköz- és a hardverazonosítót a projekt adja, kötelezően (2026-12-03)

**Állapot:** elfogadva (a felhasználó, 2026-12-03)

**Helyzet:** a fwupd a kliensazonosítót írta a status topicba és a `req`
`id=` mezőjébe. A MasterGood szabálya (`../satrax/MasterGoodProject/
szzs_sys_mqtt_protocol`, D-002, D-003) három azonosítót különít el:
kliensazonosító (a kapcsolat neve), eszközazonosító (a fix IP) és
hardverazonosító (`MG-<UID base64url>`); a trzj-ben mások (TRID). A képzésük
rendszerenként más, és bármelyik kettő egyezhet vagy eltérhet.

**Döntés:**
- A `fwupd_config.h`-ban kötelező: `fwupdDEVICE_ID()` (status topic, `req`
  `id=`) és `fwupdHW_ID()` (`status` `hw=`), `const char *`-ot adnak. Hiányuk
  fordítási hiba (`#error`); nincs alapérték.
- Érvényes: 1–64 karakter (`fwupdDEVICE_ID_MAX`, `fwupdHW_ID_MAX`) az
  `[A-Za-z0-9_.-]` halmazból. Amíg valamelyik nem érvényes, sem `status`, sem
  `req` nem megy ki; az értéket a fwupd minden küldés előtt kiolvassa (az IP a
  WAN-kártya indulása után derül ki).
- A fwupd egyik azonosítót sem képzi, és nem tételezi fel, hogy bármelyik kettő
  egyenlő. Base64-kódoló ezért nem kell a fwupd-ben.

**Indoklás és elvetett lehetőségek:**
- Tudatos eltérés a közös szabálytól („közös könyvtár változásánál az
  alapérték a régi viselkedés”, `claude/sw/sw.md`): ha ez a felépítés lett
  volna az első, nem volna régi viselkedés; a kliensazonosítóra való
  visszaesés csendben hibás eszközazonosítót adna. Egyetlen fogyasztó van (a
  rtum_io, rögzített másolattal), az átállást be is tervezte (rtum_io D-011),
  és a 0.x fejlesztési szakasz.
- Elvetve: config-makró helyett port-függvény (`fwupd_port.h`) — a mysc-es
  portnak is a projekttől kellene kérnie, egy réteggel több.
- Elvetve: a `fwupdCLIENT_ID_MAX` megtartása — megadása most fordítási hiba,
  hogy a régi beállítás ne maradjon észrevétlenül hatástalan.

**Következmények:** a rtum_io `fwupd_config.h`-jába a két makró kerül (a
MasterGoodban: `pcWanHostGetIp()` és a saját `MG-` szövege); a frissítés
`[TÖRÉS]`.

## D-003: A `hw=` mező minden `status`-ban, az `st=` után (2026-12-03)

**Állapot:** elfogadva (a felhasználó, 2026-12-03)

**Helyzet:** a fw-szerver a hardvercserét (ugyanaz az eszközazonosító, új
panel) a hardverazonosítóból ismeri fel; a kérés legalább a `run` (induláskori)
jelentést nevezte meg.

**Döntés:** `p=2 st=<állapot> hw=<hardverazonosító> ...` minden állapotban;
a `p=2` marad. A `req`-ben nincs `hw=`.

**Indoklás és elvetett lehetőségek:** elvetve: csak a `run`-ban — egy letöltés
naplójában (`dl`, `bad`) nem látszana, melyik panelről van szó. A többlet 23
bájt üzenetenként (a `dl` 5 s-onként). A `p=2` maradhat: a szerver
status-feldolgozója (`parse_status`) a további mezőt elfogadja.

**Következmények:** a fw-szerver a `hw=`-t naplózhatja, és jelezheti a cserét.

## D-004: Több szállítás, egy buildben egy; UDP ugyanazzal a fw_serverrel (2026-12-04)

**Állapot:** elfogadva (a felhasználó, 2026-12-04)

**Helyzet:** MQTT mellett UDP-n is szeretnénk frissíteni. A `fwupd_mysc.c` ma
közvetlenül az MQTT-szállítást hívja (`eFwupdMqttInit`, `vFwupdMqttTask`,
`vFwupdMqttAbort`, `vFwupdMqttStatusText`); a D-001 ezt egy második
szállításnál szétválasztandónak jelölte. Egy eszközön egyszerre csak egy
szállítás kell.

**Döntés:**
- Egy buildben egy szállítás. Mindegyik ugyanazt a felületet valósítja meg
  (`src/core/fwupd_transport.h`): `eFwupdTransportInit`,
  `vFwupdTransportTask`, `vFwupdTransportAbort`, `vFwupdTransportStatusText`.
  A platformport (`fwupd_mysc.c`) csak ezeket hívja; a választás a fordításba
  vett `transport/<t>/` könyvtár (`fwupd_copy.sh --transport <t>`).
- Az UDP-szállítás helye `src/transport/udp/`, saját portja a
  `fwupd_udp_port.h`; az UDP-kapcsolatot a projekt adja, mint az MQTT-t.
- Szerver: ugyanaz a fw_server, egy UDP-s bemenettel, amely a meglévő
  `core.py`-t használja (a protokoll és a letöltés logikája ott MQTT-független,
  az MQTT-kliens csak a `__main__.py`-ban van). Az üzenetek jelentése (info,
  req, data, status, `p=`) a két szállításon azonos; a keretezés
  szállításonként más, mindkettőt a `docs/protokoll.md` írja le.

**Indoklás és elvetett lehetőségek:**
- Elvetve: függvénymutatós szállításleíró és közvetítő a mag előtt — csak
  egyidejű több szállításhoz kellene (melyiké a folyó letöltés), ilyen igény
  nincs.
- Elvetve: külön UDP-s szerver vagy PC-s eszköz — megkettőzné a kép-, aláírás-
  és állapotkezelést, és két protokoll-leírást kívánna.

**Következmények:**
- A `fwupd_mysc.c` hívásai átnevezésre kerülnek; a projekt felé nincs változás
  (`eFwupdMyscInitialize()`, `FW` parancs marad), a rtum_io-nak nem törés.
- A `docs/protokoll.md` „Darabprotokoll” lesz, MQTT- és UDP-keretezéssel; a
  fw_server erről értesítendő.
- A `fwupd_mqtt.c` szállításfüggetlen részei (bejelentés értelmezése, ablak,
  status szövege) közös segédbe kerülhetnek, hogy az UDP ne másolja őket.
- A UDP-protokoll részletei nyitottak (`TODO.md`).

## D-005: Közvetített frissítés: az RTU a modul nevében, átmenő módon; egy lefelé irányuló protokoll, három keretezéssel (2026-12-04)

**Állapot:** elfogadva (a felhasználó, 2026-12-04)

**Helyzet:** az első alkalmazás a MasterGood. Az RTUM és az RTUC a WAN-kártyán
át MQTT-t használ. A LAN-kártya csak UDP-t és GOOSE-t ismer; a fw_server UDP-n
minden frissítendő eszközt elér. A hálózat nélküli modulok CAN-on (klasszikus
CAN) vagy RS422/485-ön (saját Modbus-megvalósítás) kapcsolódnak egy RTUM-hoz
vagy RTUC-hez. A WAN-kártya az RTU-knak adja az MQTT-t, magának nem tölt le, de
van egy szabad soros csatornája. Minden frissítendő mikrokontrollernek van vagy
lehet AppStore-ja.

**Döntés:**
- **Két szerep.** A közvetlen eszköz maga kéri a darabokat a fw_servertől
  (MQTT, UDP; D-004). A közvetített eszközt egy közvetítő (RTUM vagy RTUC)
  frissíti, mert nincs saját kapcsolata a szerverhez: ma a CAN-os és a
  Modbus-os modulok, valamint a WAN-kártya.
- **A közvetítő átmenő.** A szerver felé a modul nevében szól (típus,
  eszközazonosító): feliratkozik az `info`-ra, küldi a `req`-et és a
  `status`-t; a darabot binárisan adja tovább. A modul saját magja írja az
  AppStore-ba, és ellenőrzi az aláírást. A közvetítőben nincs tár a modul
  képének. A fw_server számára a közvetített eszköz ugyanolyan, mint a
  közvetlen.
- **Az ablakot a modul számolja**, a közvetítő csak továbbítja.
- **Lefelé egy protokoll.** A közvetítő vezérel, a modul passzív. Üzenetek:
  lekérdezés (állapot, a futó kép, a következő ablak), bejelentés, darab,
  megszakítás. Három keretezése van:
  - klasszikus CAN (8 bájtos keret), darabolással;
  - a saját Modbus, egy saját függvénykóddal;
  - saját soros keretezés: a WAN-kártyának, később minden soros porton
    kapcsolódó eszköznek.
- **Kód.** A modulon `src/transport/<can|modbus|serial>/`: a D-004 közös
  szállítási felületét valósítja meg, a lefelé irányuló protokoll közös
  részére építve. A közvetítő `src/relay/`: felfelé a közvetítő eszköz
  szállításának portját használja (ma MQTT), lefelé a keretezéseket. A D-004
  szabálya („egy buildben egy szállítás”) a saját frissítésre vonatkozik; a
  közvetítő mellette fut.

**Indoklás és elvetett lehetőségek:**
- Elvetve: tárolás és továbbítás a közvetítőben — minden RTU-n képnyi szabad
  flash kellene, és egy második ellenőrzési pont. Átmenő módban az aláírás
  végpontok közötti.
- Elvetve: szabványos Modbus-regisztertérkép — csak saját Modbus-megvalósítások
  vannak, így egy saját függvénykód egyszerűbb, és a három keretezés közös
  üzenetkészletet hordozhat.
- Elvetve: a WAN-kártya önfrissítése a saját MQTT-jén — külön port kellene a
  kártya belső kliensére; a soros út más soros eszközre is használható.
- Elvetve: a LAN-kártya közvetítéssel — a fw_server UDP-n eléri.

**Következmények:**
- A közvetítőnek ismernie kell a moduljait (busz, cím, típus): a projekt
  beállítása.
- A közvetített eszköz azonosítóját (`fwupdDEVICE_ID()`) a közvetítő képzi; a
  szabálya a MasterGood protokollleírásába kerül (`szzs_sys_mqtt_protocol`).
- Az MQTT-port egyszerre egy küldést enged: a saját szállítás és a közvetítő
  megosztja.
- A modultípus darabmérete a keretezéséhez igazodik; a fw_server ma is
  típusonként adja.
- A WAN-kártya frissítése a kártyán át fut: a tár törlése alatt az MQTT
  megállhat, az újraindításkor megszakad; a közvetítőnek ezt túl kell élnie
  (folytatás).
- A `docs/protokoll.md` kiegészül a lefelé irányuló protokollal és a három
  keretezéssel.

## D-006: Soros keretezés: ASCII sorok, a gazda vezérel; első alkalmazás a WAN-kártya (2026-12-04)

**Állapot:** elfogadva (a felhasználó, 2026-12-04)

**Helyzet:** a D-005 szerint a WAN-kártyát a gazda (RTUM, RTUC) frissíti a
kártya második soros portján. A bekötés: a kártya USART6-ja (J1.5 TX, J1.6 RX)
a gazda UART5-jére megy (PD2 RX, PC12 TX), TXS0102 szintillesztőn át; minden
kiadott RTUM- és RTUC-panelen így van (hw_rtum, hw_rtuc munkamenet). A kártya
F407VE: az AppStore `0x08040000`-tól 256 KB, a bootloader a mysc-é, nem kell
módosítani. Egy szektor törlése alatt a kártya 1–2 s-ra megáll, minden soros
bájt elvész. Később más soros eszköz is jöhet, akár CLI-s porton (pl. a
programozók virtuális soros portja).

**Döntés:**
- **Üzenetek:** a v2-üzenetek tartalma változatlan (`info`, `req`, `data`,
  `status`; `docs/protokoll.md`), a gazda szó szerint továbbítja őket a
  fw_server és a kártya között. Új: `id` (a gazda megadja a kártya
  eszközazonosítóját; amíg nincs, a kártya nem küld `req`-et és `status`-t,
  D-002) és `poll` (lekérdezés).
- **Keret:** egy ASCII sor: `FWU <fajta> [<tartalom>]*<CRC-32, 8 hexa>\r\n`. A
  CRC a csillag előtti teljes sorra számol, CRC-32/MPEG-2 (mint a `data`-ban,
  próbavektorral rögzítve). A nem `FWU `-val kezdődő vagy rossz CRC-jű sort a
  fogadó eldobja.
- **A gazda vezérel:** egyszerre egy kérés (`id`, `info`, `data`, `poll`). A
  kártya minden kérésre egy sorral válaszol: a kimenő üzenetével (`req`,
  `status`), ha van, különben `ok`; törlés közben `busy`. Időtúllépésnél a
  gazda ismétel (az idők a `docs/protokoll.md`-ben).
- **Törlés:** az `info` után a kártya törli az AppStore-t, közben mindenre
  `busy`; a gazda ezalatt semmit sem küld a kártyának (soroson és AT-tal sem).
- **Az `info` továbbítása:** indításkor, minden változáskor, és amikor a
  kártya újraindulást jelez (`st=run`).
- **CLI-s porton** az `FWU` egy CLI-parancs; a válasz `FWU ` előtagja kiszűri
  a visszhangot és a promptot. CLI nélküli porton egy kis sorolvasó ugyanazt
  a kezelőt hívja.
- **Alapértékek:** 115 200 baud, 8N1; a WAN-kártya típusának darabmérete
  512 B (kb. 750 karakteres sor).

**Indoklás és elvetett lehetőségek:**
- Elvetve: bináris keret (COBS, SLIP) — kb. 25%-kal gyorsabb, de CLI-s porton
  nem működik, és a gazdának át kellene kódolnia a darabot. A sorokkal a gazda
  csak továbbít, a kártyán a v2-értelmező újrahasznosítható. Később második
  keretezésnek felvehető.
- Elvetve: a kártya magától küld (nincs `poll`) — ponttól pontig működne, de a
  Modbuson és a CAN-on a lekérdezés elkerülhetetlen (D-005: egy
  üzenetkészlet), és a törlési szabályhoz a gazda vezérlése illik.
- Elvetve: az STM32 ROM-bootloadere (USART boot) — a BOOT0 nincs kivezetve,
  és nem lenne aláírás és AppStore-os biztonság.
- Elvetve: a USART1 (AT) — az a kártya MQTT-szolgáltatása, a frissítés alatt
  is kell.

**Következmények:**
- fwupd: `src/transport/serial/` (a kártyára, port: `fwupd_serial_port.h`, sor
  küldése és fogadása), `src/relay/` (a gazdára) a soros keretezéssel, a
  `docs/protokoll.md` soros fejezete.
- sw_wan: fwupd-másolat (`--transport serial --port mysc`), portmegvalósítás a
  USART6-ra (sorolvasó, kb. 800 B-os puffer), `fwupd_config.h`, thread-ID.
- rtum_io (később rtuc): a közvetítő a UART5-ön, a gazda „csendes?”
  függvényével.
- Nyitott (`TODO.md`): a WAN-kártya típusneve és eszközazonosítója (MasterGood:
  `szzs_sys_mqtt_protocol`); a pontos időtúllépések és ismétlésszámok.
- Kockázat: a kártya újraindulásakor a gazda MQTT-kapcsolata megszakad; a
  közvetítő ezt túléli, és újrakapcsolódás után továbbítja a kártya `st=run`-
  ját.

## D-007: A modulok a mysc `skeleton.h` szerint; az őrmakró és a `THIS_IS_` a `FWUPD_` előtaggal (2026-12-04)

**Állapot:** elfogadva

**Helyzet:** a modulok (`fwupd_core`, `fwupd_util`, `fwupd_v2`, `fwupd_mqtt`,
`fwupd_serial`, `fwupd_relay`, `fwupd_mysc`) fejléce egyrészes volt, a modul
állapota és konstansai a `.c`-ben álltak. A `my_c_style.md` („File
Organization”) és a mysc `skeleton.h` háromrészes fejlécet ír elő (Global,
Private `THIS_IS_<MODUL>` mellett, External), a változókkal és az összes
prototípussal a Private részben. Az őrmakró és a `THIS_IS_` neve a szabály
szerint a fájlnévből képződik, az alrendszer-előtag (itt: `fwupd_`) nélkül.

**Döntés:** a modulok a `skeleton.h` szerint épülnek fel. Az őrmakró és a
modulmakró **megtartja a `FWUPD_` előtagot**: `FWUPD_SERIAL_H`,
`THIS_IS_FWUPD_SERIAL` (nem `SERIAL_H`, `THIS_IS_SERIAL`). A `.c` eleje:
`#define THIS_IS_FWUPD_<MODUL>`, `#include "fwupd_defs.h"` (a csomag közös
fejléce), a saját fejléc. A fejlécet, amelyre a modulnak szüksége van (más
fwupd-fejléc, port), a Global rész húzza be, a Private részé is, így a
fejléc önmagában fordul, és a Private rész a skeleton szerinti marad.
Kivétel a nyilvános kulcs fejléce (`fwupdPUBKEY_HEADER`): az `static const`
tömböt ad, ezért a `fwupd_mysc.h` Private részének Constants szakaszában
áll (a Global részből minden beemelőbe kerülne egy példány).

**Indoklás és elvetett lehetőségek:** a fwupd másolatként kerül a
projektekbe, a projekt és a mysc fejlécei mellé; egy általános `SERIAL_H`,
`CORE_H` vagy `UTIL_H` ütközhet egy projektbeli fejléccel, és az ütközés
csendes (a második fejléc tartalma kimarad). A felhasználó döntése: a
`FWUPD_` előtag marad, hogy biztosan ne ütközzünk.

**Következmények:** új modul is így készül. A modulon kívül csak a Global és
az External rész látszik; a `fwupd_mysc.h` belső makrói (`fwupdmysc*`,
`fwupdTHREAD_ID_CMD_FW`) a Private részbe kerültek. A tárgykód nem változott
(a `fwupd_mysc` kivételével, ahol a protothread `__LINE__`-értékei; az
előfeldolgozott forrás ott is egyezik).

## D-008: UDP-keretezés: az eszköz kérdez (poll), a szerver a feladónak válaszol; első alkalmazás a LAN-kártya (2026-12-04)

**Állapot:** elfogadva (a felhasználó, 2026-12-04; a sw_lan és a fw_server munkamenettel egyeztetve)

**Helyzet:** a D-004 szerint az MQTT mellett UDP-n is frissítünk, ugyanazzal a
fw_serverrel. Az első eszköz a MasterGood LAN-kártyája (sw_lan): STM32F407VE,
512 KB flash, mysc-bootloader, AppStore a 6–7. szektorban (2 × 128 KB), lwIP
2.2.1; csak UDP-t forgalmaz, fix IP-vel, PRP-lite módon: minden kimenő keret
mindkét porton megy ki, és minden bejövő datagram jellemzően kétszer érkezik.
A legnagyobb datagram 1472 B (nem tördelt Ethernet-keret; a 4000 B-os
lwIP-heap a tördelt datagramot nem bírja). Egy szektor törlése 1–2 s-ra
megállítja a CPU-t: elvesznek a gazda felől jövő UART-bájtok, a vett keretek
egy része, és késik a GOOSE-heartbeat (1 s, TAL 2 s).

**Döntés:**
- **Keret:** egy datagram egy üzenet:
  `FWU <fajta> <típus>/<eszközazonosító>[ <tartalom>]`, a tartalom a
  v2-üzenet szó szerint. Fajták: az eszköztől `poll`, `req`, `status`; a
  szervertől `info`, `data`. Saját CRC nincs (az UDP-ellenőrzőösszeg és a
  `data` CRC-je elég). A szöveg és a Base64 marad.
- **Az eszköz kezdeményez:** letöltésen kívül `fwupdT_POLL_MS`-onként (alap
  60 s), indulás és a kapcsolat visszatérése után azonnal `poll`-t küld a
  szervernek; a szerver a feladó címére válaszol `info`-val, ha a típusnak
  van képe, és a `req`-re is a feladó címére küldi a `data`-t (unicast).
- **Kettőzés:** a kettőzött datagramot mindkét fél elviseli (a második `data`
  eldobódik, a második `info` ugyanarra a képre nem indít semmit; a szerver a
  kettőzött `poll`-ra és `req`-re legfeljebb kétszer válaszol).
- **Törlés:** a mag minden szektortörlés előtt a port „csendes?” kérdésére
  vár (`eFwupdUdpPortIsIdle()`, legfeljebb `fwupdT_IDLEWAIT_MS`), utána
  meghívja az opcionális `vFwupdUdpPortEraseStepDone()`-t
  (`fwupdUDP_STEP_DONE`). A LAN-kártya ezzel értesíti a gazdát (URC), és a
  törlést a GOOSE-heartbeathez igazítja.
- **Azonosítók (MasterGood):** típus `ethlan`, eszközazonosító a kártya fix
  IP-je (a NETWORK-rekord 0. címkészlete), `hw=` az UID (`MG-...`). A
  provizionálatlan kártyának nincs eszközazonosítója, így nem is frissül.
  (A felhasználó döntése, sw_lan D-009; ugyanott: a törlés alatti ritka
  GOOSE-kiesés elfogadható.)
- **A szerver címe** a projekt dolga (a port tudja). A LAN-kártyán a gazda
  adja meg AT-paranccsal, indításkor, nem tartósan (a felhasználó döntése,
  sw_lan D-009); amíg nincs megadva, nincs frissítés. A kártya a szerver
  portjáról küld (szerver IP:P → a kártya P-ről P-re; az AT-parancs
  elutasítja, ha P a modem helyi portja; a felhasználó döntése). A protokoll
  a forrásportot nem rögzíti (NAT mögött változhat): a szerver mindig a
  feladónak válaszol.

**Indoklás és elvetett lehetőségek:**
- Elvetve: a szerver küldi az `info`-t (szórás vagy eszközlista) — NAT mögött
  nem működne, és a szervernek ismernie kellene a címeket; a `poll`-lal az
  első kérdező eszköz a cím is.
- Elvetve: bináris `data` — kb. 25%-kal rövidebb lenne, de külön értelmezőt
  kívánna; 1024 B-os darabbal a szöveges datagram (kb. 1435 B) is elfér
  1472 B-ban.
- Elvetve egyelőre: a bejelentés hitelesítése — zárt LAN-on vagyunk, a kép
  Ed25519-cel aláírt; egy hamis `info` legfeljebb fölösleges törlést és
  `st=bad`-ot okoz (`TODO.md`).
- Elvetve: a soros keretezés (D-006) átvétele CRC-vel és `ok`/`busy`
  válaszokkal — az UDP-n nincs, aki vezérelne, és nincs pontos válasz-pár;
  a `poll` és a v2 ablaka elég.

**Következmények:**
- fwupd: `src/transport/udp/` (port: `fwupd_udp_port.h`), a mag új
  visszahívása (`vFwupdCoreSetStepDoneFn`), a `docs/protokoll.md`
  UDP-fejezete.
- sw_lan: fwupd-másolat (`--transport udp --port mysc`), projekthelyi
  lwIP-pcb, a port megvalósítása, `fwupd_config.h` (`fwupdDEVICE_ID_MAX` 15,
  hogy a `data` elférjen 1472 B-ban), a szerver címe (AT), URC a gazdának a
  törlés köré, `FW` a konzolon.
- fw_server: UDP-bemenet a meglévő `core.py` fölött (külön munkamenet).
- A gazda-firmware-nek a törlés URC-i között tartania kell (a felhasználói
  kézikönyvbe is).
- Az indulás utáni törlés (az elavult AppStore, egy sikeres frissítés után)
  nem vár csendre (LAN-kártya: 2 szektor). A projekt az
  `eFwupdCoreStartupDone()`-ig visszatarthatja, amit a törlés zavarna; a
  LAN-kártya addig nem küld RDY-t, és nem indítja a GOOSE-publikálót (az RDY
  így 2–4 s-mal később jön). Elvetve: az indulási törlés is a „csendes?”
  kérdésen át — akkor a gazda már beszél, és URC kellene.

## D-009: A protokoll leírása a fwupd-ben marad, szállításonként külön fájlban (2026-12-05)

**Állapot:** elfogadva

**Helyzet:** A CAN- és a GOOSE-protokollnak saját leíró projektje van
(`satrax/MasterGoodProject/szzs_sys_can_protocol`, `szzs_sys_goose_protocol`).
Felmerült, hogy a firmware-frissítésé is külön projektbe és munkamenetbe
kerüljön, mert már három szállítása van (MQTT, soros, UDP). A leírás eddig egy
fájl volt (`docs/protokoll.md`, 413 sor), a szállítások keretezése benne
egy-egy fejezetként.

**Döntés:** A leírás a fwupd-ben marad. A `docs/protokoll.md` a közös rész
(üzenetek, azonosítók, a kép ellenőrzése, idők); a keretezés szállításonként
külön fájlban: `docs/protokoll_mqtt.md`, `docs/protokoll_serial.md`,
`docs/protokoll_udp.md`. Új szállítás (pl. LoRaWAN) új fájl.

**Indoklás és elvetett lehetőségek:**
- Elvetve: külön projekt (`szzs_sys_*` vagy általános). A fwupd
  projektfüggetlen (D-001), a protokollja nem MasterGood-rendszerszintű; az
  eszközoldalt és a közvetítőt egyedül a fwupd valósítja meg, a túloldalon a
  fw_server. Egy repóban a protokollváltozás és a megvalósítás egy commitban
  mozog, és a `bash test/run.sh` ellenőrzi; egy harmadik munkamenet csak
  egyeztetést adna. A felhasználó jóváhagyta (2026-12-05).
- Újragondolandó, ha a protokollt a fwupd-től független megvalósítás is
  használja, vagy a könyvtártól külön ütemben kell kiadni; akkor általános (nem
  MasterGood alá tartozó) projektbe.
- A MasterGood-specifikus rész (az `fw/` ág a topicfában, az azonosítók
  képzése) továbbra is a `szzs_sys_mqtt_protocol`-ban.

**Következmények:** A régebbi hivatkozások („Topicok”, „Soros keretezés”,
„UDP-keretezés”) a `docs/protokoll.md` elején felsorolt új helyre mutatnak; a
korábbi DECISIONS-bejegyzések szövege nem változik. A hivatkozó munkamenetek
(fw_server, mqtt_protocol, rtum_io, sw_wan, sw_lan) értesítést kapnak.

## D-010: A SAMS70-es mysc-port a `port/mysc`-ben, a mysc `flash.h`-ja választ (2026-12-09)

**Állapot:** elfogadva

**Helyzet:** A mysc SAMS70-es (Cortex-M7) változata (`mysc_sam_s70`) a
fwupd-t a `port/mysc`-vel használná. A v0.5.0-s `fwupd_mysc.c`-ből két
függvény STM32F4-függő: a flash adat-cache ürítése (`FLASH->ACR`) és a
szektorméret (4 × 16 KB, 64 KB, 128 KB). A SAMS70-en a D-cache a
Cortex-M7-é (SCB), a törlési egység egyforma 8 KB. A mysc_sam_s70 addig a
mintaprojektjében saját példányt tartott (mysc_sam_s70 D-007, D-008; posta
20261208-214722-f60d).

**Döntés:** Egy fájl marad, a két függvénynek két ága van. A választó a
`flashERASE_UNIT`: a mysc_sam_s70 `flash.h`-ja megadja (az egyforma törlési
egység), az STM32F4-es mysc nem. Az STM32F4-es ág a régi kód.

**Indoklás és elvetett lehetőségek:**
- Elvetve: külön `port/mysc_sams70` könyvtár. A fájl ~90%-a közös (MD5,
  aláírás, feladat, FW parancs); minden javítás kétszer kellene.
- Elvetve: csipnév szerinti kapcsoló (`__SAMS70Q21B__` …). Csipenként
  bővülő lista; a `flashERASE_UNIT` azt jelzi, ami a portnak számít: a
  mysc egyforma törlési egységet ad.
- A felhasználó választotta (2026-12-09).

**Következmények:** A SAMS70-es projektek `fwupd_copy.sh --port mysc`-kel
másolnak; a mysc_sam_s70 saját példánya megszűnhet, ha ez kiadott tagbe
kerül. Ha az STM32-es mysc valaha `flashERASE_UNIT`-ot kap, ezt a kapcsolót
újra kell gondolni. Új mysc-család (pl. más Cortex-M7) a két függvény
újabb ágát kéri.

## D-011: Induláskor az elavult tár érvénytelenítése a teljes törlés helyett, opcióval (2026-12-14)

**Állapot:** elfogadva

**Helyzet:** Frissítés után az első induláskor a tárban a futó program áll
(`eFwupdPortStoreStale()`); a mag ezt törli, különben egy későbbi SWD-s
beírás után a bootloader visszamásolná. A mysc-es porton ez a teljes tár
törlése; SAMS70-en (mysc_sam_s70) 30 × 8 KB, egy lépés a RAM-ból fut,
tiltott megszakításokkal, teli blokknál 15–35 ms. Az mbmc-ben (20 ms-os
ADC-blokkok) ez induláskor `Overrun`-t és UART-bájtvesztést okoz (posta
20261214-124740-4ed3; mérés: szzs_sw_mbmc
`docs/notes/2026-12-14-overrun-flashtorles.md`).

**Döntés:** Új opció, `fwupdSTALE_INVALIDATE` (alapértéke: nincs megadva).
Ha meg van adva, a mag induláskor a teljes törlés helyett a port új
függvényét hívja, `eFwupdPortInvalidateStore()`, ugyanabban az `ERASE`
állapotban (`st=erase`, lépésenként). A mysc-es port ebben a tár első
szektorát törli: a mysc bootloadere a programinformációs táblát csak az
első `PATT_SEARCH_LENGTH` (0x200) bájtban keresi (*bootloader.c*
`prvulPatternSearch`), nélküle nem másol, és az AppStore MD5-je sem egyezik
a futó programéval, így a tár a következő induláskor már nem elavult. Egy
letöltés előtt a teljes törlés változatlan.

**Indoklás és elvetett lehetőségek:**
- Elvetve: csak a mysc-portban, rejtett kapcsolattal (a `StoreStale()`
  igaz válasza után a következő `Erase()` csak egy szektort töröl). A mag
  és a port-API nem változott volna, de a két hívás közti függés nem
  látszik a felületen.
- Elvetve: a mag az első `eFwupdPortErase()` lépés után leállítja a
  törlést. A port a törlés helyét megjegyzi (`ulEraseAddr`), a következő
  teljes törlés a tár közepéről folytatódna.
- Az opció alapértéke a régi viselkedés (sw.md, közös könyvtár). A
  függvényt a mag csak az opcióval hívja, így más portnak nem kell
  megvalósítania.
- A felhasználó választotta (2026-12-14).

**Következmények:** Az opció a mysc bootloaderének keresési szabályán
múlik: ha az a táblát valaha a tár más részén is keresné, vagy a tábla az
első szektoron túl kerülne, az érvénytelenítést újra kell gondolni. Más
platformon a port dönti el, mi elég az érvénytelenítéshez.

## D-012: Soros frissítés a saját vonalon és a konzolon egyszerre; a válasz az utolsó kérés útján (2026-12-14)

**Állapot:** elfogadva

**Helyzet:** Az mbmc (SAMS70) ma a konzolján frissül (`fwupdSERIAL_CLI`, a
PC a fw_server soros gazdájával). A SyncDAQ-panelen a SAM9X60 a J9 vonalon
éri el, a konzolt nem; a felhasználó döntése (sam9x60, posta
20261214-154539-b7e5): a SAM a fwupd közvetítője (D-005), MQTT-n az mbmc
nevében, és a J9-en `FWU`-sorokkal frissíti. A konzolos frissítés is
maradjon (SAM nélküli panelen, teszteléskor). A fwupd-ben a két mód kizárta
egymást: a sima soros módban (a fwupd olvassa a vonalat, mint a WAN-
kártyán) nincs `FWU` CLI-parancs, a `fwupdSERIAL_CLI`-nél nincs vonalolvasás.

**Döntés:** Új opció, `fwupdSERIAL_CLI_CMD`: sima soros mód (a fwupd a
`Read` portról olvas), és mellette a mysc-port `FWU` CLI-parancsa is. A
szállítás megjegyzi az utolsó feldolgozott sor forrását; az
`eFwupdSerialSrc()` lekérdezi. A projekt `Send` / `TxDone` portja ez
szerint választ utat (az mbmc-ben: J9-keret vagy konzol TX FIFO). Egyszerre
egy gazda frissít.

**Indoklás és elvetett lehetőségek:**
- A forrást a fwupd jegyzi meg, nem a projekt: az `FWU` CLI-parancs a
  fwupd mysc-portjában van, a projekt nem látja, mikor jön onnan sor.
- Elvetve: a forrás a `eFwupdSerialPortSend()` paramétere. A port felülete
  minden soros projektben (WAN-kártya, mbmc) változott volna; a lekérdező
  nem töri.
- Elvetve: a `fwupdSERIAL_CLI` jelentésének bővítése (olvasson is). A
  konzollal közös vonalon a fwupd nem olvashat a vonalról (elvenné a
  konzol bájtjait); a régi jelentés marad, az új mód új név.
- Elvetve: a J9-es út a `eFwupdSerialLine()`-on át (a sorok kívülről). A
  J9 a sima soros mód (mint a WAN-kártya a közvetítő mögött): a fwupd
  olvassa a kicsomagolt bájtokat, és ugyanaz a kipróbált út marad.
- A felhasználó jóváhagyta (2026-12-14); az mbmc-vel egyeztetve (posta
  20261214-155848-49a3).

**Következmények:** Az mbmc `Send` / `TxDone`-ja két utat kezel. Ha egyszerre
két gazda küld, a válaszok rossz úton mehetnek ki (a gazdák ismételnek,
rossz kép nem kerülhet be). Ha egy eszköznek kettőnél több útja lesz, az
`E_FWUPD_SERIAL_SRC_T` bővül, vagy a forrást a hívó adja meg.
