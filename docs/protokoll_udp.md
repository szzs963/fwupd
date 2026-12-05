# UDP-keretezés (D-008)

Közvetlen UDP-s eszköznek (első alkalmazás: a MasterGood LAN-kártyája). Az
eszköz kérdez, a szerver a feladó címére (IP, port) válaszol; így NAT mögött
is működik, és a szervernek nem kell ismernie az eszközök címét.

Az üzenetek tartalma, a kép ellenőrzése és az idők: `protokoll.md`; itt csak a
keretezés és a menet UDP-s sajátosságai.

**Állapot:** elfogadva (D-008, 2026-12-04); a sw_lan és a fw_server
munkamenettel egyeztetve. A fw_server oldala kész (fw_server 9d1ae7d, helyben
próbálva); a LAN-kártyán a padpróba még hátravan.

## A datagram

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

## Fajták

| Irány | Fajta | Tartalom | Mi |
|---|---|---|---|
| eszköz → szerver | `poll` | — | „van-e kép a típusomnak?” |
| eszköz → szerver | `req` | v2 `req` | kérés |
| eszköz → szerver | `status` | v2 `status` | hol tart |
| szerver → eszköz | `info` | v2 `info` | a `poll` válasza, ha a típusnak van képe |
| szerver → eszköz | `data` | v2 `data` | egy darab, a `req` feladójának |

Példa: `FWU poll ethlan/10.0.0.5`, `FWU info ethlan/10.0.0.5 p=2 v=1.8.0 md5=...`.

## Menet

- **`poll`:** indulás után, a kapcsolat visszatérésekor, és letöltésen kívül
  `fwupdT_POLL_MS`-onként. Letöltés közben nincs `poll`.
- **`info`:** a szerver csak a `poll`-ra válaszol vele, a feladó címére. A
  `p=2` jelentése, az elbírálás és a `status` ugyanaz, mint MQTT-n (`protokoll.md`).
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
  állapot, lásd `protokoll.md` „status”).
- **Törlés:** az eszköz szektoronként töröl, minden lépés előtt a saját
  hálózati rétegének „csendes?” jelzésére vár (MasterGood LAN-kártya: a gazda
  URC-t kap, a GOOSE-heartbeathez igazítva). Közben a beérkező datagramok
  elveszhetnek; a szerver ebből semmit sem lát, a darabokat a következő `req`
  kéri.

## Idők és alapértékek

| Név | Alap | Mi |
|---|---|---|
| `fwupdT_POLL_MS` | 60 s | `poll` letöltésen kívül |
| a szerver címe | — | a projekt beállítása (LAN-kártya: a gazda adja meg); alapértelmezett port nincs |
| `chunk` | 1024 | a LAN-kártyáé (`ethlan`); a datagram hossza miatt legfeljebb 1024 |

A többi idő (`fwupdT_REQ_MS` stb.) a `protokoll.md` „Időzítések és méretek” szerint.
