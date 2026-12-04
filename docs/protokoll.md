# Darabprotokoll, 2. változat

Az üzenetek (`info`, `req`, `data`, `status`) jelentése minden szállításon
azonos (D-004); a keretezés szállításonként más: MQTT-n a topicok (lent,
„Topicok”), soros vonalon az „FWU” sorok („Soros keretezés”, D-006), UDP-n az
„FWU” datagramok („UDP-keretezés”, D-008).

**Állapot:** tervezet (2026-12-03), egyeztetés alatt a fw_server munkamenettel
(`szzs-sw-fw-server-1b`). A protokoll leírása csak itt található (rtum_io D-010); a
szerver és a projektek erre hivatkoznak. Az 1. változat (bináris `data`, teljes
bittérkép a `req`-ben, `../satrax/MasterGoodProject/szzs_sw_rtum_io/docs/fw_mqtt.md`)
megszűnik: sem az eszköz, sem a szerver nem tartja meg, mert nincs terepi eszköz.

Ami az 1. változathoz képest változik:
- a `data` szöveges, a darab Base64-ben (a BC660K a `+QMTRECV`-ben idézőjelek
  között, szövegként adja át a tartalmat);
- a darabméret 32–1024 (2 hatványa), eszköztípusonként a szerveren;
- a `req` egy ablakra szól, nem a teljes képre;
- minden üzenet első mezője a protokoll változata (`p=2`);
- a türelmi idők és az ablakméret a projekt beállítása.

Ami nem változik: a topicok, az eszköz állapotgépe, az MD5 + Ed25519
ellenőrzés, a tiltólista, az állapotjelentés.

## Általános szabályok

- Minden üzenet szöveg: `kulcs=érték` párok, egy szóközzel elválasztva, sorvége
  nélkül. A mezők sorrendje kötött (az itt leírt sorrend), így a feldolgozás
  egyszerű; ismeretlen mező hibás üzenetet jelent.
- Hexa: mindig kisbetűs. Szám: tízes számrendszerben, előjel és vezető nulla
  nélkül.
- Base64: RFC 4648, szabványos ábécé (`A–Z a–z 0–9 + /`), `=` kitöltéssel. Az
  üzenetben nincs `"`, `,`, CR és LF, így a modemek AT-felületén is átmegy.
- `p=2`: a protokoll változata, minden üzenet első mezője. Más értékű üzenetet a
  fogadó eldob (a szerver naplózza).

## Topicok

| Topic | Ki küldi | QoS | Mit |
|---|---|---|---|
| `fw/<típus>/info` | szerver | 0 | bejelentés, 60 s-onként, retain nélkül |
| `fw/<típus>/req` | eszköz | 1 | kérés: mi hiányzik egy ablakban |
| `fw/<típus>/data` | szerver | 0 | egy darab |
| `fw/<típus>/<eszközazonosító>/status` | eszköz | 0 | hol tart |

`<típus>`: rövid eszköztípus-név (pl. `rtumio`, `rtumsw`, `rtucsl`).

Az eszköz az `info`-ra mindig, a `data`-ra csak letöltés közben iratkozik fel.

## Azonosítók

Három azonosító van; mindhármat az eszköz alkalmazása adja, a képzésük
rendszerenként más (D-002). Egyik sem tételezhető fel egyenlőnek a másikkal.

| Azonosító | Mi | Hol | Példa (MasterGood) |
|---|---|---|---|
| kliensazonosító | az MQTT-kapcsolat neve a brókeren | csak a kapcsolódásban; ebben a protokollban nem szerepel | `MG-FgA8AANRNTIxODMy` |
| eszközazonosító | az eszköz helye a rendszerben; cserénél nem változik | a status topic, a `req` `id=` mezője | `10.0.0.5` (a fix IP) |
| hardverazonosító | a fizikai panel; cserénél változik | a `status` `hw=` mezője (D-003) | `MG-FgA8AANRNTIxODMy` |

- Az eszköz- és a hardverazonosító 1–64 karakter az `[A-Za-z0-9_.-]`
  halmazból. Amíg az eszköz valamelyiket nem ismeri, nem küld sem `status`-t,
  sem `req`-et.
- Hardvercsere: ugyanaz az eszközazonosító új `hw=`-vel jelentkezik.

## Hozzáférés

A bróker elérése (belépés, ACL, TLS) és az azonosítók képzése a rendszer
szabálya, nem ennek a protokollnak a része. A MasterGoodé:
`../satrax/MasterGoodProject/szzs_sys_mqtt_protocol/docs/mqtt.md` (belépés: 1.,
kliens- és hardverazonosító: 2., eszközazonosító: 3.). A képek hitelességét a
bróker beállításától függetlenül az Ed25519-aláírás adja (rtum_io D-009; „A kép azonosítója és ellenőrzése”).

## A kép azonosítója és ellenőrzése

- **`md5`:** a kép azonosítója, 16 bájt, 32 hexa. Eszköztípusonként rögzített,
  hogyan számolódik; a szerver típusonként tudja.
  - mysc-es eszköz (bootloader + programinformációs tábla): a tábla MD5-je
    szabványos alakban (a kép 0-tól a programhosszig, a tábla MD5 mezőjének
    16 bájtja helyén nullákkal). Részletek: `docs/mysc.md`.
  - más eszköz: a kép fájljának MD5-je, ha a portolási réteg nem mond mást.
- **`sig`:** Ed25519 (RFC 8032, pure) a teljes képre, ahogy a flash-be kerül
  (rtum_io D-009). Kötelező; nélküle `st=bad why=sig`, a kép tiltólistára kerül.

## info

```
p=2 v=0.1.0 md5=<32 hexa> len=76440 chunk=256 sig=<128 hexa>
```

- `v`: verzió, csak tájékoztató; a döntés az `md5`-ön múlik (visszalépni is lehet).
  Legfeljebb 47 karakter (az eszköz `fwupdVER_MAX`-a, alap 47; 0.2.0-ig 23);
  a hosszabbat az eszköz nem értelmezhető `info`-nak veszi, és nem válaszol
  rá (`FW`: `infoerr=<n>/v`). A szerver ennél hosszabb verziójú képet ne
  vegyen fel.
- `len`: a kép hossza bájtban; 1 és az eszköz tárterülete között.
- `chunk`: a darab adatmérete: 32, 64, 128, 256, 512 vagy 1024. Képenként
  rögzített: egy kép kiszolgálása közben a szerver nem változtatja. Az eszköz a
  saját legnagyobb elfogadható értékénél (`fwupdCHUNK_MAX`, a projekt beállítása)
  nagyobbat `st=bad why=chunk`-kal utasít el.
- A darabok száma: `n = ceil(len / chunk)`; az `i`. darab az `i * chunk`
  offsettől kezdődik, az utolsó rövidebb lehet.

Hossz: kb. 220 B (47 karakteres verzióval kb. 265 B; `fwupdINFO_MAX` 300).

## req

```
p=2 id=<eszközazonosító> md5=<32 hexa> chunk=256 from=<darabindex> miss=<hexa>
```

- `id`: az eszközazonosító (lásd „Azonosítók”).
- `chunk`: amivel az eszköz számol (az `info`-ból). Ha eltér a szerver aktuális
  értékétől, a szerver eldobja a kérést.
- `from`: az ablak első darabjának indexe (nem offset).
- `miss`: az ablak bittérképe, darabonként egy bit (1 = hiányzik); a `from`.
  darab az első bájt legalsó bitje. Hossza 1–`fwupdWIN_BYTES` bájt (a projekt
  beállítása, legfeljebb 64 B = 512 darab = 128 hexa). Az utolsó darab utáni
  bitek 0-k, a szerver nem nézi őket.
- Az eszköz az ablakot az első hiányzó darabnál kezdi, és akkora bittérképet
  küld, amekkorát a beállítása enged (a kép végén rövidebbet).

A szerver az ablak 1-es bitjeit hozzáadja a küldendő halmazhoz. Ha a `from`
vagy a bittérkép a képen kívülre mutat, a kérés hibás (naplózza, eldobja).

Hossz: kb. 100 B + a bittérkép (64 B-os ablakkal kb. 230 B).

**Az ablak menete az eszközön:**
1. A letöltés kezdetén (a `data`-feliratkozás után) azonnal `req`.
2. Új `req`, ha az előző ablak minden darabja megérkezett, vagy ha
   `fwupdT_REQ_MS` óta nem érkezett új darab és még hiányzik valami
   (előrehaladás nélküli idő, nem az előző `req` óta mérve: egy nagy ablak
   kiküldése tovább tarthat, és az ismételt `req` a már úton lévő darabokat
   is újraküldetné).
3. Egyszerre egy ablak van kint. Az ablak mérete egyben folyamatszabályozás:
   a szerver egyszerre legfeljebb ennyi darabot küld egy eszköz kérésére, ami a
   kis vételi tárú modemeknél (BC660K) számít.

## data

```
p=2 img=<8 hexa> i=<darabindex> crc=<8 hexa> d=<Base64>
```

- `img`: a kép MD5-jének első 4 bájtja (az `md5=` hexájának első 8 jegye). Csak
  gyors szűrés; a teljes MD5 a CRC-be számít bele (lent), így egy azonos
  `img`-ű, de más kép darabja is hibás CRC-t ad.
- `i`: a darab indexe (mint a `req` `from=`-ja), `0 <= i < n`; különben a
  darab hibás. Az offset `i * chunk`.
- `d`: az adat Base64-ben. A dekódolt hossz `chunk`, az utolsó darabnál
  `len - i * chunk`. Más hossz hibás darab.
- `crc`: CRC-32/MPEG-2 (lent) erre a bájtsorra: a teljes, 16 bájtos MD5 (az
  `info` `md5=` hexájának bájtjai sorrendben; az eszköz ismeri, nem utazik),
  az offset (`i * chunk`) 4 bájton little endian, a dekódolt adat hossza
  2 bájton little endian, majd a dekódolt adat. (Ugyanaz a bájtsor, mint az
  1. változat bináris fejléce a CRC-mező nélkül, így a CRC kódja marad.) A hexa
  a CRC értéke szokásos (big endian) alakban, pl. `0376e6e7`.

Hibás darabot (`img`, index, hossz, Base64, CRC) az eszköz eldob, nem írja a
flash-be; a következő `req` újrakéri.

Hossz: 1024 B-os darabbal kb. 1410 B (az adat 1368 B), 256 B-os darabbal kb.
390 B, 32 B-os darabbal kb. 75 B.

**CRC-32/MPEG-2:** polinom `0x04C11DB7`, nem tükrözött, kezdőérték
`0xFFFFFFFF`, kimeneti XOR nincs. Próbaérték: `"123456789"` → `0x0376E6E7`. Nem
azonos a `zlib.crc32`-vel. A mysc-ben `ulMylibCalcCrc32(0x04C11DB7UL,
0xFFFFFFFFUL, ...)`.

## status

```
p=2 st=dl hw=<hardverazonosító> md5=<32 hexa> got=38400 len=76440 miss=75
```

A `hw=` minden `status`-ban ott van, közvetlenül az `st=` után (D-003). Az
állapotonként további mezők a táblázat szerint, ebben a sorrendben.

| `st=` | Mikor | További mezők |
|---|---|---|
| `run` | induláskor, és ha a bejelentés szerint nincs teendő (legfeljebb 10 percenként) | `v=` a futó verzió, `md5=` a futó kép |
| `erase` | új kép, a tár törlése | `md5=` |
| `dl` | letöltés közben, `fwupdT_DLSTAT_MS`-onként | `md5= got= len= miss=` (`miss`: a hiányzó darabok száma) |
| `verify` | minden darab megvan, ellenőrzés | `md5=` |
| `bad` | rossz kép vagy bejelentés | `md5= why=md5\|sig\|len\|chunk` |
| `reboot` | az ellenőrzés jó, újraindul | `md5=` |

A `status` az eszköz **pillanatnyi** állapotát mondja, nem naplót: az eszköz
egy várakozó `status`-t tart, az újabb felülírja. A rövid átmeneti állapotok
(`erase`, `verify`) ezért kimaradhatnak, főleg közvetítéskor (a gazda csak
rákérdezéskor kapja meg, és törlés alatt nem küld MQTT-t); a `reboot` a
WAN-kártyánál nem jut ki. Ezekre a szerver nem építhet: a frissítés sikerét
az új kép `st=run`-ja jelzi az új `md5`-tel, a kudarcot az `st=bad`.

## Időzítések és méretek

Az eszköz idői a projekt beállító fejlécében (rtum_io D-010); az alapértékek:

| Név | Alap | Mi |
|---|---|---|
| `fwupdT_REQ_MS` | 10 s | `req` ismétlése, ha ennyi ideig nem jött új darab |
| `fwupdT_DLSTAT_MS` | 5 s | `st=dl` |
| `fwupdT_NOPROGRESS_MS` | 60 s | ennyi ideig nincs új darab: megszakítás |
| `fwupdT_SUBWAIT_MS` | 5 s | a `data`-feliratkozás megerősítésére |
| `fwupdT_RUNSTAT_MS` | 10 perc | `st=run` legfeljebb ilyen sűrűn |
| `fwupdCHUNK_MAX` | 1024 | a legnagyobb elfogadott `chunk` (a vételi puffer mérete) |
| `fwupdWIN_BYTES` | 64 | a `req` bittérképének legnagyobb hossza |

A szerver eszköztípusonként: `chunk` és a darabok küldési üteme
(`config.toml` `[type.<típus>]`, alapérték a `[server]` táblából). Ez az átvitel
tulajdonsága, nem a képé, ezért nincs a kép kísérőfájljában. Globális: az
`info` üteme (60 s) és a leállás `req` nélkül (30 s).

## A szerver menete

Az 1. változatéval azonos (küldendő halmaz offset szerint körbe, közös `data`
több letöltőnek, a más MD5-re szóló `req` csak naplózva), azzal a különbséggel,
hogy egy `req` csak az ablakát teszi a halmazba.

## Soros keretezés (D-006)

Közvetített eszköznek (D-005): a gazda (közvetítő) a fw_server felé MQTT-n az
eszköz nevében szól, az eszköz felé soros vonalon, ezekkel a sorokkal. Első
alkalmazás: a MasterGood WAN-kártyája (kártya: USART6; gazda: UART5).

### A sor

```
FWU <fajta>[ <tartalom>]*<crc>\r\n
```

- ASCII; a `<tartalom>` a v2-üzenet szó szerint (`p=2 ...`), vagy az `id`-nél
  az eszközazonosító.
- `<crc>`: 8 kisbetűs hexa, CRC-32/MPEG-2 (lásd `data`) a sor első bájtjától
  (`F`) a `*` előtti utolsó bájtig.
- A fogadó eldobja a nem `FWU `-val kezdődő, a túl hosszú, a rossz CRC-jű és
  az ismeretlen fajtájú sort; válasz nincs rá (a gazdánál időtúllépés).
- A leghosszabb sor: a `data` a típus `chunk`-jával; 512 B-os darabbal kb.
  750 karakter, 1024 B-ossal kb. 1450. Az eszköz sorpuffere legalább ekkora
  (a típus `chunk`-ja ehhez igazodik).
- CLI-s porton az `FWU` egy CLI-parancs; a gazda a visszhangot és a promptot
  azon ismeri fel, hogy nem `FWU `-val kezdődik. CLI nélküli porton az eszköz
  csak `FWU`-sorokat küld.

### Fajták

| Irány | Fajta | Tartalom | Mi |
|---|---|---|---|
| gazda → eszköz | `id` | eszközazonosító | az eszköz azonosítója (D-002); a gazda képzi |
| gazda → eszköz | `info` | v2 `info` | bejelentés |
| gazda → eszköz | `data` | v2 `data` | egy darab |
| gazda → eszköz | `poll` | — | lekérdezés |
| eszköz → gazda | `req` | v2 `req` | kérés; a gazda a `fw/<típus>/req`-re teszi |
| eszköz → gazda | `status` | v2 `status` | a gazda a `fw/<típus>/<id>/status`-ra teszi |
| eszköz → gazda | `ok` | — | fogadva, nincs kimenő üzenet |
| eszköz → gazda | `busy` | — | nem fogadtam (törlés, vagy a darabpuffer foglalt): ismételd |
| eszköz → gazda | `noid` | — | nincs eszközazonosítóm: küldj `id`-t |

### Menet

- **A gazda vezérel:** egyszerre egy kérés; minden kérésre pontosan egy
  válasz. A válasz az eszköz következő kimenő üzenete (`req`, `status`), ha
  van; különben `ok`. Így a `data` válasza is hozhat `req`-et vagy `status`-t.
- **`busy`:** a kérés nem lett feldolgozva; a gazda ugyanazt ismétli
  `T_BUSY` után.
- **Törlés:** az `info` válasza `status st=erase`. Az eszköz csak akkor kezd
  törölni, amikor ez a sor teljesen kiment; utána szektoronként: a következő
  kérésre `busy`, a sor kimenete után egy szektor törlése. Szektortörlés
  közben az eszköz (F4: a flash-ről futó kód, a megszakítások is) áll, a
  beérkező bájtok elvesznek; a félbevágott sort a CRC, a maradékát az `FWU `
  előtag hiánya szűri ki. A gazda a törlés alatt az eszköznek mást nem küld,
  és ha az eszköz más szolgáltatást is ad neki (WAN-kártya: AT a USART1-en),
  azt sem használja. Ha a gazda MQTT-je is az eszközön át megy (WAN-kártya),
  az `info` előtt kiküldi az eszköz várakozó `status`-át és `req`-jét, a
  törlés alatt MQTT-re sem küld; az `st=erase` így kimaradhat (a következő
  `status` felülírja). Ugyanígy tart `st=reboot` után a `noid`-ig (legfeljebb
  `T_REBOOT_MAX`): a gazda ne indítsa újra a kártyát a bootloader-másolás
  közben (a wanhost a választalan kártyát tápelvétellel indítja újra); az
  `st=reboot` így nem jut el a szerverig, az új kép `st=run`-ja igen.
- **Türelem:** `st=erase`, `st=verify` vagy `busy` után az elmaradó válasz nem
  hiba, és nem számít az `N_RETRY`-ba: a gazda `T_BUSY`-nként ismétel,
  legfeljebb `T_BUSY_MAX`-ig. `st=reboot` után a bootloader másol (WAN-kártya:
  146 KB, kb. 5–10 s); a gazda `T_POLL`-onként próbálkozik, amíg `noid` nem
  jön, legfeljebb `T_REBOOT_MAX`-ig, utána az eszköz elveszett.
- **Ellenőrzés:** a mag lépésenként számol (`fwupdmyscMD5_STEP`,
  `fwupdVERIFY_STEP`), közben az eszköz válaszol; egy lépés (pl. az Ed25519
  záró lépése) késleltetheti a választ, ezt fedi a `T_RESP` és a türelmi
  szabály.
- **`noid`:** induláskor és újraindulás után az eszköz minden kérésre ezt adja,
  amíg `id`-t nem kap; a gazda ebből ismeri fel az újraindulást. Az `id`-re
  az eszköz az állapotával (`status`) válaszol.
- **`info`:** a gazda az utoljára kapott `info`-t tárolja; minden újat
  továbbít, a tároltat pedig azonnal az `id` után (indulás, újraindulás), ha
  nem régebbi `T_INFO_MAX`-nál. A szerver 60 s-onként, retain nélkül jelent
  be, tehát egy MQTT-s eszköz sem kap régebbit; a leállt szerver utolsó
  bejelentése így nem indít letöltést.
- **`data`:** a gazda a `data`-topicra csak akkor iratkozik fel, ha az
  eszköz letölt (`st=erase`/`st=dl` után, `req` érkezett), és csak az eszköz
  `img`-jével egyező darabot továbbítja.
- **`poll`:** ha a gazdának nincs mit küldenie, `T_POLL`-onként.
- **A WAN-kártya:** típus `ethwan`, darabméret 512 B; eszközazonosító a gazda
  fix IP-je utótag nélkül (a típus választja el a gazdáétól), `hw=` a kártya
  saját UID-ja (MasterGood: `szzs_sys_mqtt_protocol` `docs/mqtt.md` 3.2.).
- **Időtúllépés:** válasz `T_RESP` alatt; különben ismétlés, legfeljebb
  `N_RETRY`-szor (a „Türelem” esetein kívül), utána az eszköz elveszett: a gazda `T_POLL`-onként `poll`-lal
  próbálkozik, és a következő válasznál (`noid`) újrakezdi.
- **Az eszköz újraindulása** (`st=reboot` után): a WAN-kártyánál a gazda MQTT-
  kapcsolata is megszakad; a gazda a soros vonalon `noid`-ig próbálkozik (lásd
  „Türelem”), és a kártya `st=run`-ját az MQTT helyreállása után küldi
  tovább.

### Idők és alapértékek

| Név | Alap | Mi |
|---|---|---|
| sebesség | 115 200 baud, 8N1 | a WAN-kártyánál; a projekt beállítása |
| `T_RESP` | 500 ms | a válasz határideje (egy 750 karakteres sor 115 200 baudon kb. 65 ms, plusz egy ellenőrzési lépés) |
| `N_RETRY` | 3 | ismétlés időtúllépésnél |
| `T_BUSY` | 200 ms | `busy` után ennyi múlva ismétel |
| `T_INFO_MAX` | 150 s | a tárolt `info` eddig adható tovább (egy elveszett bejelentést kibír) |
| `T_REBOOT_MAX` | 60 s | `st=reboot` után eddig vár a `noid`-ra (bootloader-másolás) |
| `T_BUSY_MAX` | 10 s | eddig tűri a választalanságot `st=erase`, `st=verify`, `busy` után (WAN-kártya: 2 szektor × 1–2 s), utána az eszköz elveszett |
| `T_POLL` | 1 s | `poll`, ha nincs más küldenivaló |

Az idők a gazda beállításai; az eszköznek nincs saját soros időzítése. (A
pontos értékek padpróba után véglegesek, `TODO.md`.)

## UDP-keretezés (D-008)

Közvetlen UDP-s eszköznek (első alkalmazás: a MasterGood LAN-kártyája). Az
eszköz kérdez, a szerver a feladó címére (IP, port) válaszol; így NAT mögött
is működik, és a szervernek nem kell ismernie az eszközök címét.

**Állapot:** elfogadva (D-008, 2026-12-04); a sw_lan és a fw_server munkamenettel egyeztetve. A fw_server
oldala még nincs meg.

### A datagram

```
FWU <fajta> <típus>/<eszközazonosító>[ <tartalom>]
```

- Egy datagram egy üzenet, ASCII, sorvég nélkül; a `<tartalom>` a v2-üzenet
  szó szerint (`p=2 ...`).
- Mindkét irányban ott van a `<típus>/<eszközazonosító>`; a szerver a
  kérdésből veszi át. Az eszköz eldobja, ha nem az övé (más típus vagy
  azonosító), és ha nem értelmezhető; válasz nincs rá.
- A `req`-ben a keret eszközazonosítója és az `id=` mező azonos; ha eltér, a
  szerver eldobja a kérést (naplózza).
- Saját CRC nincs: az UDP-ellenőrzőösszeg és a `data` CRC-je véd.
- **Legfeljebb 1472 B** (egy nem tördelt Ethernet-keret); tördelt datagramra
  nem építünk. A leghosszabb a `data`: 1024 B-os darabbal kb. 1423 B + a
  `<típus>/<eszközazonosító>` hossza (`ethlan` és 15 karakteres IP: kb.
  1438 B). UDP-s típus `chunk`-ja legfeljebb 1024; ha egy válasz így is
  hosszabb lenne, a szerver nem küldi el (naplózza).

### Fajták

| Irány | Fajta | Tartalom | Mi |
|---|---|---|---|
| eszköz → szerver | `poll` | — | „van-e kép a típusomnak?” |
| eszköz → szerver | `req` | v2 `req` | kérés |
| eszköz → szerver | `status` | v2 `status` | hol tart |
| szerver → eszköz | `info` | v2 `info` | a `poll` válasza, ha a típusnak van képe |
| szerver → eszköz | `data` | v2 `data` | egy darab, a `req` feladójának |

Példa: `FWU poll ethlan/10.0.0.5`, `FWU info ethlan/10.0.0.5 p=2 v=1.8.0 md5=...`.

### Menet

- **`poll`:** indulás után, a kapcsolat visszatérésekor, és letöltésen kívül
  `fwupdT_POLL_MS`-onként. Letöltés közben nincs `poll`.
- **`info`:** a szerver csak a `poll`-ra válaszol vele, a feladó címére. A
  `p=2` jelentése, az elbírálás és a `status` ugyanaz, mint MQTT-n.
- **`req` és `data`:** mint MQTT-n (ablak, ismétlés `fwupdT_REQ_MS` után); a
  szerver a darabokat a legutóbbi `req` feladójának küldi, eszközönként
  külön küldendő halmazzal és ütemmel. Közös `data` több letöltőnek nincs.
- **Nem aktuális képre szóló `req`:** a szerver az aktuális képpel `info`-t
  küld rá (ha a típusnak nincs képe, nem válaszol). Letöltés közben nincs
  `poll`, így az eszköz ebből tudja meg, hogy a kép közben megváltozott (MQTT-n
  ezt a 60 s-onkénti `info` adja).
- **Kettőzés:** egy datagram többször is megérkezhet (PRP: mindkét porton).
  Az eszköz a második `data`-t eldobja, a második `info` ugyanarra a képre
  nem indít semmit; a szerver a kettőzött `poll`-ra és `req`-re válaszolhat
  kétszer.
- **Veszteség:** az elveszett `info`-t a következő `poll` pótolja, az
  elveszett darabot a következő `req`; a `status` elveszhet (pillanatnyi
  állapot, lásd „status”).
- **Törlés:** az eszköz szektoronként töröl, minden lépés előtt a saját
  hálózati rétegének „csendes?” jelzésére vár (MasterGood LAN-kártya: a gazda
  URC-t kap, a GOOSE-heartbeathez igazítva). Közben a beérkező datagramok
  elveszhetnek; a szerver ebből semmit sem lát, a darabokat a következő `req`
  kéri.

### Idők és alapértékek

| Név | Alap | Mi |
|---|---|---|
| `fwupdT_POLL_MS` | 60 s | `poll` letöltésen kívül |
| a szerver címe | — | a projekt beállítása (LAN-kártya: a gazda adja meg); alapértelmezett port nincs |
| `chunk` | 1024 | a LAN-kártyáé (`ethlan`); a datagram hossza miatt legfeljebb 1024 |

A többi idő (`fwupdT_REQ_MS` stb.) a fenti „Időzítések és méretek” szerint.

## Nyitott

- **A BC660K vételi korlátja** (`+QMTRECV`): a dokumentáció csak a küldést adja
  meg (1460 B szöveges módban; ez csak a kicsi `req`-et és `status`-t érinti). Mérendő, mielőtt a felület végleges; ettől függ a
  BC660K-s típusok `chunk`-ja és `fwupdCHUNK_MAX`-ja.
- **Átállás az 1. változatról:** a `p=2`-es szerver a `p=1`-es firmware-t nem
  tudja frissíteni. Ma csak pad-eszközök futtatnak `p=1`-et (debuggerrel
  frissíthetők). Ha terepre `p=1`-es eszköz kerülne, a szervernek egy ideig
  mindkét változatot ki kell szolgálnia.
