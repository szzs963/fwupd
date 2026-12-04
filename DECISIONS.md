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
