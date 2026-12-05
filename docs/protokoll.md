# Darabprotokoll, 2. változat

A firmware-frissítés protokollja: az üzenetek (`info`, `req`, `data`,
`status`), a kép ellenőrzése és az időzítések. Ezek minden szállításon
azonosak (D-004); a keretezés szállításonként külön leírásban van:

| Szállítás | Keretezés | Leírás | Első alkalmazás |
|---|---|---|---|
| MQTT | topicok | `protokoll_mqtt.md` | rtum_io |
| soros vonal, közvetítővel (D-005) | FWU-sorok (D-006) | `protokoll_serial.md` | a WAN-kártya a rtum_io-n át |
| UDP | FWU-datagramok (D-008) | `protokoll_udp.md` | a LAN-kártya |

A leírás csak ebben a négy fájlban van (rtum_io D-010, D-009); a fw_server és a
projektek ezekre hivatkoznak. A korábbi hivatkozások szakaszai 2026-12-05 óta:
„Topicok”, „Hozzáférés”, „A szerver menete” → `protokoll_mqtt.md`; „Soros
keretezés” → `protokoll_serial.md`; „UDP-keretezés” → `protokoll_udp.md`.

**Állapot:** használatban; MQTT-n és soros vonalon (közvetítővel) padon
igazolva (`docs/notes/2026-12-04-*`), UDP-n a padpróba előtt. Az 1. változat
(bináris `data`, teljes bittérkép a `req`-ben,
`../satrax/MasterGoodProject/szzs_sw_rtum_io/docs/fw_mqtt.md`) megszűnt: sem
az eszköz, sem a szerver nem tartja meg, mert nincs terepi eszköz.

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
| `run` | induláskor; az indulás utáni első bejelentésre, ha az a futó kép; utána, ha a bejelentés szerint nincs teendő, legfeljebb 10 percenként | `v=` a futó verzió, `md5=` a futó kép |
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

## Nyitott

- **Átállás az 1. változatról:** a `p=2`-es szerver a `p=1`-es firmware-t nem
  tudja frissíteni. Ma csak pad-eszközök futtatnak `p=1`-et (debuggerrel
  frissíthetők). Ha terepre `p=1`-es eszköz kerülne, a szervernek egy ideig
  mindkét változatot ki kell szolgálnia.
