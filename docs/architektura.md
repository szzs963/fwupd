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
src/transport/mqtt/       fwupd_mqtt.c      szállítás MQTT-n: topicok, data-feliratkozás, küldés (docs/protokoll.md)
   │                      fwupd_mqtt_port.h amit a szállítás az MQTT-kapcsolattól kér (a projekt adja)
   │
src/transport/serial/     fwupd_serial.c    szállítás soros vonalon: FWU-sorok, az eszköz passzív (D-006)
   │                      fwupd_serial_port.h amit a szállítás a soros vonaltól kér (a projekt adja)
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
| `fwupdDEVICE_ID()` | eszközazonosító: az eszköz helye a rendszerben | a status topic (`fw/<típus>/<id>/status`), a `req` `id=` mezője | a fix IP (`AT+SXIP?`) |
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
     a két azonosító, a tár helye és mérete, darabméret, ablak, idők, a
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

Az `FW` kimenet negyedik sora után egy ötödik: `lines= lcrcerr= lfmterr=
lovf= lbusy= noid= txbusy=` (fogadott sor, rossz CRC, rossz keret vagy fajta,
túl hosszú sor, `busy` és `noid` válasz, eldobott kérdés, mert az előző válasz
még ment).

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
- `rx`: beérkezett darab; `ok`: elfogadott; `fmterr`: rossz mezők, Base64,
  hossz vagy index; `crcerr`; `other`: más kép darabja; `dup`: már megvolt;
  `busy`: az előző darab írása még tartott (a darab elveszett, újrakéri).
- `why`: az utolsó megszakítás vagy rossz kép oka: `own` (a futó programot
  jelentették be), `newimg`, `sub` (a feliratkozás nem erősödött meg),
  `noprog` (`fwupdT_NOPROGRESS_MS` darab nélkül), `cmd`, `verify` (a
  visszaolvasás eltért), `erase`, `md5`, `sig`, `len`, `chunk`.
- `trunc`: csonka (ki nem küldött) `req` vagy `status`; 0-nál több méretezési hiba.

## Próba

`bash test/run.sh`: a mag és a szállítás gazdagépen, hamis porttal, hamis
MQTT-vel és szervermodellel (több ablak, veszteség, hibás darab, megszakadás és
folytatás, aláírás nélküli és rossz aláírású kép, rossz bejelentés, késve
megjelenő azonosítók).
