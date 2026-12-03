> Áthelyezve a rtum_io-ból (develop 01469df, `docs/mqtt.md`). A „D-0xx” hivatkozások a rtum_io `DECISIONS.md`-jére mutatnak. A projektfüggő részek (AT-port, kliensazonosító, táp) azóta a `wanmqtt_config.h`-ban vannak; az MQTT-felület: `src/mqtt/mqtt_if.h`.

# MQTT a WAN-kártyán át (`src/wanmqtt.c`)

Az RTUM_IO az MQTT-brókerhez a J5-be ültetett ETH_KSZ8863 WAN-kártyán (sw_wan)
át kapcsolódik, AT-parancsokkal. A teljes MQTT-t (TCP, kapcsolódás, keepalive,
nyugták) a kártya végzi; a rtum_io a kártyát vezérli és a kapcsolatot tartja.
A kártya parancsai: `../szzs_sw_eth_ksz8863_wan/docs/sw_wan-felhasznaloi-kezikonyv.md`
(4–11. fejezet). Csak a 1883-as port, titkosítás nélkül (a kártya TLS-t nem tud).

A modul a **kapcsolatot** adja; a topicokat és az üzenetek tartalmát az
alkalmazás adja (még nincs megbeszélve, `TODO.md`).

## Port

| Szerep | rtum | kártya |
|---|---|---|
| AT-port | USART6: PC6 TX → J5.2, PC7 RX ← J5.1 | J1.2 / J1.1 |
| táp | PC8 `WAN_PSUONn` (0 = be) | J5.4 |
| reset | PB15 `WAN_RSTN` (D7 → J5.3) | |

115200 8N1; a parancsot `<CR><LF>` zárja; egyszerre egy parancs van úton.

## A bróker adatai (D-005)

`src/include/mqtt_secret.h` (git-ignorált; minta: `mqtt_secret.h.example`):
`mqttsecretHOST`, `mqttsecretPORT`, `mqttsecretUSER`, `mqttsecretPASS`. Ha a fájl
hiányzik, a firmware lefordul, de nem kapcsolódik (`MQTT`: `state=nohost`). A
fejlesztés alatt a Satrax brókere; a terepi bróker még nincs megadva, hozzá új
`mqtt_secret.h` és új build kell.

Más brókerhez (pl. a tesztpad helyi brókere) egy másik fejléc is megadható:
`cmake -B build_pad -DMQTT_SECRET_FILE=mqtt_secret_pad.h`. Minden
`src/include/mqtt_secret*.h` és `build_*/` git-ignorált; a build könyvtára a
forrás alatt legyen (a linker-szkript útja `../scripts/`). A bináris a jelszót is
tartalmazza.

Kliensazonosító: `rtumio-` + az MCU UID-je (24 hexa jegy, mint a `VER`-ben) = 31
karakter, a kártya határa (D-006).

## A menet

| Állapot | Mit csinál | Tovább |
|---|---|---|
| `start` | a kártya bekapcsolása után 1 s, a bemenet ürítése | `alive` |
| `alive` | `AT` 250 ms-onként | `OK` → `setup`; 10 s alatt nincs → a kártya újraindítása |
| `setup` | `AT+SXNET=1`, `AT+SXMQCLOSE=0` (egy korábbi futás kapcsolatát bontja; a hibája nem számít), `AT+SXNET?`; a `114` után 0,5 s múlva újra | `waitnet` |
| `waitnet` | `+SXNET: 1` vagy `3`-ra vár | `open` |
| `open` | `AT+SXMQOPEN=0,"<host>",<port>`, `OK`, majd `+SXMQOPEN: 0,<res>` (≤ 35 s) | 0 → `conn`; más → `backoff` |
| `conn` | `AT+SXMQCONN=0,"<id>","<user>","<pass>",60`, `+SXMQCONN: 0,<res>` | 0 → `sub`; más → `backoff` |
| `sub` | `AT+SXMQSUB` a regisztrált, még el nem fogadott feliratkozásokra | `run` (az elutasított feliratkozás nem bontja a kapcsolatot) |
| `run` | küldés (`AT+SXMQPUB`, `>`, adat), fogadás (`+SXMQRECV`); a közben regisztrált feliratkozás → `sub`, a megszüntetett → `uns` | `+SXMQSTAT: 0,<ok>` vagy útvonal-átállás (`+SXPATH: <port>,<ok>`) → `backoff` |
| `uns` | `AT+SXMQUNS=0,<msgid>,"<szűrő>"`, `+SXMQUNS: 0,<msgid>,<res>` a megszüntetett feliratkozásokra | `run` |
| `backoff` | várakozás: 2 s-tól duplázva 60 s-ig; sikeres kapcsolódás után újra 2 s | `alive` |
| `cardoff` | a kártya újraindítása: RSTN 0, táp ki 2 s, majd be | `start` |

A kártya magától nem kapcsolódik újra és nem iratkozik fel újra (kézikönyv 8.):
minden kapcsolatvesztés után a teljes menet fut, a feliratkozásokkal együtt. A
`RDY` (a kártya újraindult) a menetet elölről indítja.

**Rossz azonosító, jelszó vagy jogosultság** (`+SXMQCONN` 2, 4, 5): a következő
próba 60 s múlva, hogy a bróker ne kapjon sűrű hibás belépést.

**A kártya újraindítása (D-007):**
- ha az `AT`-re 10 s alatt nincs válasz;
- ha 15 percig nincs kapcsolat (bármi okból), pedig a kártya él.
- Ha a kártya egymás után 3 újraindítás után sem válaszol, a rtum_io újraindul
  (IWDG). Hálózati vagy bróker-hiba miatt a rtum_io nem indul újra.

## Az alkalmazás felülete (`wanmqtt.h`)

- `vWanMqttAddSubscribe(&sub)`: feliratkozás regisztrálása (`pcFilter`, `ucQos`,
  `vReceive(topic, adat, hossz)`); legfeljebb 4 (a kártya határa). Minden
  kapcsolódáskor újra feliratkozik; ha a kapcsolat már él, azonnal (`sub`).
  A `sub.eConfirmed` mutatja, hogy a bróker elfogadta-e.
- `vWanMqttRemoveSubscribe(&sub)`: a feliratkozás megszüntetése. A visszahívás
  azonnal megszűnik; ha a kártyán él, `AT+SXMQUNS` megy ki (`uns`). A szűrő
  szövege lemásolódik, így a `sub` rögtön újra használható, akár más szűrővel.

  A leiratkozás részletei (a sw_wan munkamenet válasza a kód alapján, 2026-12-02):
  - az eredmény 0 = kész; 1 (elutasítva) vagy 2 (30 s alatt nincs válasz): a
    feliratkozás a kártyán marad; `+CME ERROR` 133: a feliratkozás vagy egy
    korábbi leiratkozás még folyamatban; 134: nincs ilyen a kártyán (kész); 130:
    nincs kapcsolat (a modul kapcsolatvesztésnek veszi, lásd lent); 107: a kártya tele. A modul az 1, 2, 133, 107 esetén 2 s múlva újra
    próbálja, legfeljebb 3-szor; utána a következő kapcsolódás törli;
  - a kártya helye csak a `+SXMQUNS: …,0`-val szabadul fel, ezért a modul a
    leiratkozást a függő feliratkozások előtt végzi, és amíg egy szűrő
    leiratkozásra vár, arra nem iratkozik fel újra;
  - a `+SXMQUNS` után még jöhet néhány üzenet a szűrőre (a kártya a válaszokat
    előre veszi); ezek már nem jutnak el a megszüntetett feliratkozáshoz.
- `eWanMqttPublish(topic, adat, hossz, qos, retain, kész)`: egyszerre egy küldés;
  a topic és az adat átmásolódik. Hamis, ha nincs kapcsolat vagy egy küldés még
  folyik. A `kész(eredmény)`: 0 = QoS 1-nél a bróker nyugtázta; 2 = nem jött
  nyugta; 1000 = a kapcsolat megszakadt; 1001 = időtúllépés; 1100 + n = `+CME ERROR: n`.
- `eWanMqttIsConnected()`; `eWanMqttIsIdle()`: kapcsolódva, és nincs úton
  parancs vagy küldés (pl. egy flash-törlés előtt); `pcWanMqttGetClientId()`.

**`+CME ERROR: 130` (nincs kapcsolat)** küldésre, fel- vagy leiratkozásra:
kapcsolatvesztés (`lost`, `fails`), a menet elölről. A kártya a
kapcsolatvesztést `+SXMQSTAT`-tal jelzi, de az elveszhet (pl. flash-törlés
alatt), és a modul különben „élő” kapcsolatot hinne.

A beérkező üzenet minden illeszkedő feliratkozás visszahívását megkapja
(`+` és `#` a szabvány szerint).

**Hibás keret:** a `+SXMQRECV` után pontosan `<hossz>` bájt adat, majd `<CR><LF>` jön. Az
üzenet csak akkor jut az alkalmazáshoz, ha a záró `<CR><LF>` is a helyén van, és
az adat 1 s-on belül beért. Ha a soros vonalon bájt veszett el (pl. flash-törlés
alatt, amikor a CPU áll), a keret eldobódik (`rxbad`), és a feldolgozás a
következő sortól folytatódik. Az `MQTT` parancs az `rxbad` mellett okonként is
kiírja: `rxbadto` (az adat nem ért be 1 s alatt), `rxbadtrail` (a záró
`<CR><LF>` nem a helyén volt). Így elveszett bájt miatt nem jut hamis adat az
alkalmazáshoz; a hiányzó üzenetet az alkalmazásnak kell pótolnia (pl. újrakérés).

## Konzol

| Parancs | |
|---|---|
| `MQTT` | állapot: menet, hálózat, `up=` a kapcsolat kora; `fails` minden sikertelen menet (a kapcsolatvesztés is), `lost` ebből az élő kapcsolat elvesztése; bróker (a jelszó helyett a hossza), számlálók; a `lasterr` az utolsó `+CME ERROR` (a `setup` szándékosan eltűrt `AT+SXMQCLOSE` 130-ja is) |
| `MQTT RESTART` | a menet elölről (a kártya újraindítása nélkül) |
| `MQTT CARD` | a kártya újraindítása (táp ki-be) |
| `MQTT PUB <topic> <szöveg>` | próbaküldés, QoS 1 |
| `MQTT SUB <szűrő>` | próba-feliratkozás, QoS 1 (az előzőről leiratkozik); az utolsó üzenet eleje az `MQTT`-ben |
| `MQTT UNSUB` | a próba-feliratkozás megszüntetése |
| `BOARD WAN 0\|1` | a kártya tápja ki / be |

## Amit a ccmod-ból (RTU6) átvettünk, és amit nem (D-008)

Átvéve (`../../RTU6Project/szzs_sw_ccmod/src/mqtt_stx.c`, `modem.h`): a kapcsolat és
az alkalmazás szétválasztása (az alkalmazás feliratkozást és küldést regisztrál,
a kapcsolatot egy külön réteg tartja), feliratkozásonkénti visszahívás,
újrakapcsolódás, állapotkiírás a konzolon.

Nem átvéve:
- a jelszavak a forrásban és gitben, minden eszközön ugyanaz → git-ignorált fejléc (D-005);
- a bróker kiválasztása a saját IP-cím alapján (`eIsItEon`) → egy bróker, a fejlécből;
- egyetlen helyreállítás: rendszer-reset 15 perc nyugta nélkül → előbb a kártya
  újraindítása, rendszer-reset csak néma kártyánál (D-007);
- base64-es UID a kliensazonosítóban → hexa, a `VER`-rel egyezően (D-006);
- a küldés FIFO-ba író visszahívása: a sw_wan a hosszt előre kéri, a 2 KB-os
  másolat egyszerűbb, a RAM bőven elég.

## Korlátok

- Nincs last will (a sw_wan nem tudja, kézikönyv 17.): az „online” állapotot a
  topicok megbeszélésekor kell megoldani.
- A jelszó a bináris része (a fejlécből fordul), és a soros vonalon (kártya felé)
  és a hálózaton (1883, TLS nélkül) olvasható.
