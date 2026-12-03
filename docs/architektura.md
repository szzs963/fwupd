# Felépítés és beillesztés

## Rétegek

```
alkalmazás (projekt)          fwupd_config.h, wanmqtt_config.h, mqtt_secret.h
   │
src/port/mysc/  fwupd_mysc.c  mysc-es illesztés: portolási réteg + feladat + FW parancs
   │
src/mqtt/       fwupd_mqtt.c  szállítás: MQTT-darabprotokoll, 2. változat (docs/protokoll.md)
   │            mqtt_if.h     MQTT-felület (amit a szállítás a klienstől kér)
   │
src/core/       fwupd_core.c  mag: bejelentés elbírálása, tár, darabok, ellenőrzés, tiltólista
                fwupd_port.h  portolási réteg (flash, azonosító, Ed25519, idő, reset)
                fwupd_util.c  szöveg, hexa, Base64, CRC-32/MPEG-2
                fwupd_defs.h  alaptípusok (mysc nélkül is)

src/modem/sw_wan/ wanmqtt.c   az MQTT-felület megvalósítása az ETH_KSZ8863 WAN-kártyára
```

- **A mag** nem tud az MQTT-ről. A szállítás adja át neki a bejelentést
  (`eFwupdCoreOffer`), a darabot (`pucFwupdCoreChunkBuf` + `eFwupdCoreChunkPut`),
  és a feladatából hívja a lépését (`eFwupdCoreStep`), amelynek eseményei
  szerint jelent (`st=`). Egy másik szállítás (pl. LoRaWAN FUOTA) ugyanezt a
  magot használja.
- **A szállítás** az MQTT-felületen át dolgozik, nem tud a modemről. A
  `data`-feliratkozás a mag állapotát követi: letöltés közben van, máskor nincs.
- **Az MQTT-felület** (`mqtt_if.h`): modemenként egy megvalósítás; a projekt
  pontosan egyet fordít be. A sw_wan-é a `wanmqtt.c` (a régi `eWanMqtt*`
  függvények is megmaradtak). Quectel (BG/BC) később.
- **A portolási réteg** (`fwupd_port.h`): eszközönként egyszer. A mysc-es
  eszközöké a `src/port/mysc/`; nem mysc-es eszköz (pl. trzj) saját fájlt ír
  ugyanezekkel a függvényekkel. A hosszú műveletek (törlés, írás, azonosító)
  lépésenként futnak (`E_FWUPD_RES_BUSY`), mert az ütemezés kooperatív.

A kód C99 (és C++-ként is fordul), csak a `stdint.h`-t és az `iso646.h`-t
használja; mysc-es projektben (`fwupdMYSC`) a mysc fejléceit.

## Beillesztés egy mysc-es projektbe (pl. rtum_io)

1. Másolat: `bash /media/wrkvol/Projects/fwupd/tools/fwupd_copy.sh --rev vX.Y.Z --port mysc
   --modem sw_wan <projekt>/fwupd`. Az `info.txt` rögzíti a verziót és a
   fájlok sha256-ját; a következő másoláskor a szkript jelzi a kézi eltérést.
2. A projektben marad (D-010):
   - `fwupd_config.h` a `config/fwupd_config.h.example` alapján (`fwupdTYPE`,
     a tár helye és mérete, darabméret, ablak, idők, a nyilvános kulcs fejléce);
   - `wanmqtt_config.h` a `config/wanmqtt_config.h.example` alapján (AT-port,
     kliensazonosító, a kártya tápja);
   - `mqtt_secret.h` (git-ignorált), `fw_pubkey.h`;
   - az `app_thread_id.h`-ban a `fwupdTHREAD_ID_BASE` (a régi
     `fwmqttTHREAD_ID_BASE` helyett).
3. Fordításba: `fwupd/core/*.c`, `fwupd/mqtt/*.c`, `fwupd/port/mysc/*.c`,
   `fwupd/modem/sw_wan/*.c`; include-útvonal: ugyanezek a könyvtárak és a
   projekt beállító fejléceié.
4. Indítás: a `eWanMqttPostInitialize()` után `eFwupdMyscInitialize()` (a
   régi `eFwMqttInitialize` / `eFwMqttPostInitialize` helyett). Hamisat ad, ha
   a modem nem fogad akkora üzenetet, amekkora darabot a beállítás enged.
5. Konzol: `FW` (állapot, számlálók), `FW ABORT`.

## Az FW parancs kimenete

```
state=dl/run type=rtumio p=2 own=<a futó program MD5-je>
target=<cél MD5> v=<verzió> valid=1 got=16256/40000 chunks=508/1250 chunk=32 win=384-512
infos= infoerr= rx= ok= fmterr= crcerr= other= dup= busy=
reqs= wrerr= aborts= bad= why= trunc=
```

- `state`: a mag állapota (`init idle erase dl verify baderase reboot`); `/sub`:
  a `data`-feliratkozás kérve, `/run`: megerősítve, a kérések mennek.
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
folytatás, aláírás nélküli és rossz aláírású kép, rossz bejelentés).
