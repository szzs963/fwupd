# Felépítés és beillesztés

## Rétegek

A fwupd csak firmware-frissítés (D-001). A kapcsolatot (pl. MQTT) és a
platformot a projekt adja, a fwupd a portjain át kéri.

```
projekt          fwupd_config.h, fw_pubkey.h; az MQTT-kliens (pl. szzs_sw_eth_ksz8863_wan_host)
   │             és a fwupd_mqtt_port.h megvalósítása rá
   │
src/port/mysc/            fwupd_mysc.c      a fwupd_port.h mysc-es megvalósítása + feladat + FW parancs
   │
src/transport/mqtt/       fwupd_mqtt.c      szállítás MQTT-n: topicok, data-feliratkozás, küldés (docs/protokoll_mqtt.md)
   │                      fwupd_mqtt_port.h amit a szállítás az MQTT-kapcsolattól kér (a projekt adja)
   │
src/transport/serial/     fwupd_serial.c    szállítás soros vonalon: FWU-sorok, az eszköz passzív (D-006)
   │                      fwupd_serial_port.h amit a szállítás a soros vonaltól kér (a projekt adja)
   │
src/relay/                fwupd_relay.c     közvetítő (gazda): egy soros eszköz nevében szól MQTT-n (D-005, D-006)
   │                      fwupd_relay_port.h amit a közvetítő a gazda soros vonalától kér (a projekt adja)
   │
src/core/                 fwupd_core.c      mag: bejelentés elbírálása, tár, darabok, ellenőrzés, tiltólista
                          fwupd_port.h      amit a mag a platformtól kér (flash, azonosító, Ed25519, idő, reset)
                          fwupd_transport.h a szállítás közös felülete: ezt hívja a platformport (D-004)
                          fwupd_v2.c        a v2-üzenetek eszközoldali menete, szállítástól függetlenül:
                                            info/data értelmezése, status/req, ablak, idők, számlálók
                          fwupd_util.c      szöveg, hexa, Base64, CRC-32/MPEG-2
                          fwupd_defs.h      alaptípusok (mysc nélkül is)
```

- **A mag** nem tud a szállításról. A szállítás adja át neki a bejelentést
  (`eFwupdCoreOffer`), a darabot (`pucFwupdCoreChunkBuf` + `eFwupdCoreChunkPut`),
  és a feladatából hívja a lépését (`eFwupdCoreStep`), amelynek eseményei
  szerint jelent (`st=`). Egy másik szállítás (pl. LoRaWAN FUOTA,
  `src/transport/lorawan/`) ugyanezt a magot használja.
- **A szállítás** (`src/transport/<t>/`): egy buildben egy. A közös felületet
  valósítja meg (`fwupd_transport.h`: `eFwupdTransportInit`,
  `vFwupdTransportTask`, `vFwupdTransportAbort`, `vFwupdTransportStatusText`);
  a platformport csak ezt hívja (D-004). A saját portján át dolgozik. Az MQTT-é
  a `fwupd_mqtt_port.h`: feliratkozás, küldés, kapcsolódva?, csendes?, a
  legnagyobb fogadható üzenet. A `data`-feliratkozás a mag állapotát követi:
  letöltés közben van, máskor nincs.
- **Az MQTT-kapcsolat a projekté.** Az MQTT-kliens (WAN-kártya, Quectel-modem
  vagy szoftveres kliens TCP fölött) nem a fwupd része; a projekt egy vékony
  illesztéssel valósítja meg rá a `fwupd_mqtt_port.h`-t. A kliensazonosító is a
  kliens beállítása, a fwupd nem látja.
- **A portolási réteg** (`fwupd_port.h`): eszközönként egyszer. A mysc-es
  eszközöké a `src/port/mysc/`; nem mysc-es eszköz (pl. trzj) saját fájlt ír
  ugyanezekkel a függvényekkel. A hosszú műveletek (törlés, írás, azonosító)
  lépésenként futnak (`E_FWUPD_RES_BUSY`), mert az ütemezés kooperatív.

A kód C99 (és C++-ként is fordul), csak a `stdint.h`-t és az `iso646.h`-t
használja; mysc-es projektben (`fwupdMYSC`) a mysc fejléceit.

## Az azonosítók (D-002)

A projekt adja őket a `fwupd_config.h`-ban; mindkettő kötelező (nélkülük a
fordítás `#error`-ral áll meg), és `const char *`-ot ad:

| Makró | Mi | Hol jelenik meg | MasterGood |
|---|---|---|---|
| `fwupdDEVICE_ID()` | eszközazonosító: az eszköz helye a rendszerben | a status topic (`<gyökér>/<típus>/<id>/status`), a `req` `id=` mezője | a fix IP (`AT+SXIP?`) |
| `fwupdHW_ID()` | hardverazonosító: a fizikai panel, cserénél változik | a `status` `hw=` mezője | `MG-<UID base64url>` |

- Érvényes: 1–64 karakter (`fwupdDEVICE_ID_MAX`, `fwupdHW_ID_MAX`) az
  `[A-Za-z0-9_.-]` halmazból. Amíg valamelyik üres vagy hibás, sem `status`,
  sem `req` nem megy ki; a letöltés vár. Az értéket a fwupd minden küldés előtt
  újra kiolvassa, így futás közben is megjelenhet (pl. az IP a WAN-kártya
  indulása után).
- A fwupd nem tételezi fel, hogy bármelyik kettő egyenlő (a kliensazonosítóval
  sem). A képzésük a projekté; MasterGood:
  `../satrax/MasterGoodProject/szzs_sys_mqtt_protocol/docs/mqtt.md`.

## Beillesztés egy mysc-es projektbe (pl. rtum_io)

1. Másolat: `bash /media/wrkvol/Projects/fwupd/tools/fwupd_copy.sh --rev vX.Y.Z
   --transport mqtt --port mysc <projekt>/fwupd`. Az `info.txt` rögzíti a
   verziót és a fájlok sha256-ját; a következő másoláskor a szkript jelzi a kézi
   eltérést, és a korábbi másolat azóta megszűnt részeit is törli.
2. A projektben marad:
   - `fwupd_config.h` a `config/fwupd_config.h.example` alapján (`fwupdTYPE`,
     a topicok gyökere: `fwupdTOPIC_ROOT`, alapja `fw`; a két azonosító, a tár helye és mérete, darabméret, ablak, idők, a
     nyilvános kulcs fejléce);
   - `fw_pubkey.h`;
   - az `app_thread_id.h`-ban a `fwupdTHREAD_ID_BASE`;
   - a `fwupd_mqtt_port.h` megvalósítása a projekt MQTT-kliensére (a
     MasterGoodban a `szzs_sw_eth_ksz8863_wan_host`-ra).
3. Fordításba: `fwupd/core/*.c`, `fwupd/transport/mqtt/*.c`,
   `fwupd/port/mysc/*.c`; include-útvonal: ugyanezek a könyvtárak és a projekt
   beállító fejléceié.
4. Indítás: az MQTT-kliens indítása után `eFwupdMyscInitialize()`. Hamisat ad,
   ha a kliens nem fogad akkora üzenetet, amekkora darabot a beállítás enged.
5. Konzol: `FW` (állapot, azonosítók, számlálók), `FW ABORT`.

## Beillesztés soros szállítással (pl. a WAN-kártya, D-006)

Mint fent, de `--transport serial`, és a projektben:
- a `fwupd_serial_port.h` megvalósítása a projekt UART-jára (bájtok olvasása,
  egy sor küldése, „kiment-e az utolsó bájt”);
- a `fwupd_config.h`-ban az eszközazonosítót a gazda adja (FWU `id`):
  `const char *pcFwupdSerialDeviceId(void);` és
  `#define fwupdDEVICE_ID() pcFwupdSerialDeviceId()`; a `fwupdHW_ID()` a
  sajátja;
- a sorpuffer a `fwupdCHUNK_MAX`-ból számolódik (`fwupdSERIAL_LINE_MAX`,
  512 B-os darabnál kb. 770 B).

Konzollal közös vonalon (CLI-s port, `docs/protokoll_serial.md` „CLI-s port”):
a `fwupd_config.h`-ban `#define fwupdSERIAL_CLI`. Ekkor a fwupd nem olvas a
vonalról (a `ulFwupdSerialPortRead()` nem kell, a saját sorpuffere sincs); a
projekt `FWU` CLI-parancsa a teljes sort (`FWU ...*<crc>`, CR LF nélkül) az
`eFwupdSerialLine()`-nak adja, és ha az hamisat ad (az előző válasz még
megy), később ismétli. A válasz a `eFwupdSerialPortSend()`-en át megy ki. A
CLI sorpufferének a leghosszabb sort is el kell fogadnia
(`fwupdSERIAL_LINE_MAX`).

mysc-es porttal (`--port mysc`) az `FWU` parancsot a port adja
(`fwupd_mysc.c`, `fwupdSERIAL_CLI` mellett). A projektben:
- mysc ≥ 1.26.0 vagy mysc_sam_s70 (a CLI a parancsnak a nyers sort is
  átadja: `cli_cmd_vars_t` `pcLine`, `ulLineLen`);
- a `myscopts.h`-ban `cliCMD_ARRAY_SIZE` legalább `fwupdSERIAL_LINE_MAX + 2`
  (különben fordítási hiba; 512 B-os darabnál 800U, 256 B-osnál 480U), és a
  konzol RX FIFO-ja is elbírja a teljes sort;
- a `eFwupdSerialPortSend()` a CLI TX FIFO-jába írjon (ugyanazon a
  csatornán), különben a válasz megelőzheti a CLI `---`-ját; az
  `eFwupdSerialPortTxDone()` akkor igaz, ha a FIFO üres és az utolsó bájt is
  kiment.

Saját vonal **és** konzol egyszerre (D-012; pl. az mbmc: a J9-en a SAM-on
futó közvetítő, a konzolon a PC): a `fwupd_config.h`-ban
`#define fwupdSERIAL_CLI_CMD` (a `fwupdSERIAL_CLI` helyett; a kettő együtt
fordítási hiba). A fwupd olvas a vonalról (`ulFwupdSerialPortRead()`), és a
mysc-port `FWU` CLI-parancsa is ad sorokat (a CLI-s feltételek, fent, itt is
kellenek). Az `eFwupdSerialSrc()` megmondja, honnan jött az utolsó sor
(`E_FWUPD_SERIAL_SRC_LINE` vagy `E_FWUPD_SERIAL_SRC_CLI`); a projekt
`eFwupdSerialPortSend()`-je oda küld, a `eFwupdSerialPortTxDone()`-ja azt az
utat figyeli. A válasz mindig egy sor feldolgozása után megy ki, így az
utolsó kérés útján. Egyszerre egy gazda frissít.

Az `FW` kimenet negyedik sora után egy ötödik: `lines= lcrcerr= lfmterr=
lovf= lbusy= noid= txbusy=` (fogadott sor, rossz CRC, rossz keret vagy fajta,
túl hosszú sor, `busy` és `noid` válasz, és a kérdés, amely az előző válasz
kimenete alatt ért be: ezt a kimenet után kezeli).

## Beillesztés UDP-szállítással (pl. a LAN-kártya, D-008)

Mint fent, de `--transport udp`, és a projektben:
- a `fwupd_udp_port.h` megvalósítása: datagram küldése a szervernek
  (`eFwupdUdpPortSend`), „kész-e” (link, saját cím, szervercím), „csendes-e”
  (a törlés egy lépéséhez), a legnagyobb fogadható datagram; a projekt a
  saját vételekor hívja a `vFwupdUdpReceive()`-et (szinkronban, az adat a
  hívás után nem kell; csak a szerver felől jövőt);
- a `fwupd_config.h`-ban: `fwupdDEVICE_ID()`, `fwupdHW_ID()` (D-002), és ha a
  `data` a `fwupdCHUNK_MAX`-szal különben nem fér el a datagramban, egy kisebb
  `fwupdDEVICE_ID_MAX` (LAN-kártya: 15, 1472 B). Elhagyható: `fwupdT_POLL_MS`
  (alap 60 s); `fwupdUDP_STEP_DONE` 1: a mag a törlés minden csendre vart
  lépése után hívja a `vFwupdUdpPortEraseStepDone()`-t;
- az `eFwupdMyscInitialize()` hamis, ha az `ulFwupdUdpPortRxMax()` kisebb a
  leghosszabb `data`-nál vagy `info`-nál;
- egy sikeres frissítés utáni első induláskor a mag csendre várás nélkül
  törli az elavult tárat; amit ez zavarna (LAN-kártya: RDY, GOOSE), azt a
  projekt az `eFwupdCoreStartupDone()`-ig visszatarthatja (bármely
  szállításnál használható).

Az `FW` kimenet negyedik sora után egy ötödik: `udp=up|down rx= ufmterr=
notmine= ubusy= polls= txfail=` (elfogadott datagram, rossz keret vagy fajta,
más típusnak vagy azonosítónak szóló, foglalt darabpuffer miatt eldobott
`data`, elküldött `poll`, a port által el nem fogadott küldés).

## A közvetítő beillesztése a gazdába (pl. rtum_io a WAN-kártyához, D-005)

`bash tools/fwupd_copy.sh --transport mqtt --port mysc --relay <projekt>/fwupd`,
és a projektben:
- a `fwupd_config.h`-ban `#define fwupdRELAY_TYPE "ethwan"`; ez kapcsolja be
  a közvetítőt a mysc-es port feladatában, indításában és `FW` kimenetében.
  Elhagyható: `fwupdRELAY_DEVICE_ID()` (alap: `fwupdDEVICE_ID()`, a gazda fix
  IP-je), `fwupdRELAY_CHUNK_MAX` (alap: `fwupdCHUNK_MAX`; az `ethwan`-hoz 512),
  `fwupdRELAY_T_INFO_MAX_MS` (a tárolt `info` lejárata, alap 150 s),
  `fwupdRELAY_T_*` (`docs/protokoll_serial.md`, „Idők”);
- a `fwupd_relay_port.h` megvalósítása: a gazda UART-ja az eszköz felé
  (RTUM/RTUC: UART5), és a `vFwupdRelayPortHold()`: igaznál a projekt nem
  küld az eszköznek mást (WAN-kártya: AT a USART1-en), és nem is indítja
  újra, amíg az eszköz töröl vagy a bootloadere másol;
- a közvetítő a gazda MQTT-portján iratkozik fel (`<gyökér>/<típus>/info`, és
  letöltés közben `<gyökér>/<típus>/data`): a port legalább két további
  feliratkozást kell fogadjon.

Egy közvetítő egy eszközt kezel.

## Az FW parancs kimenete

```
state=dl/run type=rtumio p=2 own=<a futó program MD5-je>
dev=<eszközazonosító> hw=<hardverazonosító>
target=<cél MD5> v=<verzió> valid=1 got=16256/40000 chunks=508/1250 chunk=32 win=384-512
infos= infoerr= rx= ok= fmterr= crcerr= other= dup= busy=
reqs= wrerr= aborts= bad= why= trunc=
```

- `state`: a mag állapota (`init idle erase dl verify baderase reboot`); `/sub`:
  a `data`-feliratkozás kérve, `/run`: megerősítve, a kérések mennek.
- `dev`, `hw`: a két azonosító; `(none)`, ha üres vagy hibás (ekkor semmi
  nem megy ki).
- `win`: az utolsó kérés ablaka (darabindex, a vége nem tartozik bele).
- `infoerr`: nem értelmezhető `info`; ha nem 0, utána `/` és az utolsó hibás
  mező: `p v md5 len chunk sig end` (fölös mező) vagy `size` (túl hosszú).
- `rx`: beérkezett darab; `ok`: elfogadott; `fmterr`: rossz mezők, Base64,
  hossz vagy index; `crcerr`; `other`: más kép darabja; `dup`: már megvolt;
  `busy`: az előző darab írása még tartott (a darab elveszett, újrakéri).
- `why`: az utolsó megszakítás vagy rossz kép oka: `own` (a futó programot
  jelentették be), `newimg`, `sub` (a feliratkozás nem erősödött meg),
  `noprog` (`fwupdT_NOPROGRESS_MS` darab nélkül), `cmd`, `verify` (a
  visszaolvasás eltért), `erase`, `md5`, `sig`, `len`, `chunk`.
- `trunc`: csonka (ki nem küldött) `req` vagy `status`; 0-nál több méretezési hiba.

Közvetítővel (`fwupdRELAY_TYPE`) két további sor:

```
relay type=ethwan dev=192.168.48.71 card=ok st=dl sub
infos= datarx= datadrop= lines= replies= timeouts= busy= noid= badline= lost= pubs= trunc=
```

- `card`: `ok`, `noid` (újraindult, `id` megy), `lost` (nem válaszol;
  `T_POLL`-onként próbálja); `st`: az eszköz utolsó állapota; `hold`: az
  eszköz törölhet, a projekt ne forgalmazzon felé; `sub`: `data`-feliratkozás.
- `datadrop`: eldobott darab (más kép, vagy tele a továbbítási sor;
  az eszköz újrakéri); `badline`: rossz CRC-jű, keretű vagy kéretlen sor;
  `pubs`: MQTT-re küldött `status` és `req`.

## Próba

`bash test/run.sh`: a mag és a szállítás gazdagépen, hamis porttal, hamis
MQTT-vel és szervermodellel (több ablak, veszteség, hibás darab, megszakadás és
folytatás, aláírás nélküli és rossz aláírású kép, rossz bejelentés, késve
megjelenő azonosítók). A soros szállítás külön (`test/test_serial.c`: hamis
gazda, rontott sorok, törlés), és a közvetítővel együtt is
(`test/test_relay.c`: gazda és kártya egy programban, a kártya szektortörlése
alatt a vonal bájtjai elvesznek).
