# Soros keretezés (D-006)

Közvetített eszköznek (D-005): a gazda (közvetítő) a fw_server felé MQTT-n az
eszköz nevében szól, az eszköz felé soros vonalon, ezekkel a sorokkal. Első
alkalmazás: a MasterGood WAN-kártyája (kártya: USART6; gazda: UART5).

Az üzenetek tartalma, a kép ellenőrzése és az eszköz idői: `protokoll.md`.

## A sor

```
FWU <fajta>[ <tartalom>]*<crc>\r\n
```

- ASCII; a `<tartalom>` a v2-üzenet szó szerint (`p=2 ...`), vagy az `id`-nél
  az eszközazonosító.
- `<crc>`: 8 kisbetűs hexa, CRC-32/MPEG-2 (lásd `protokoll.md` „data”) a sor első bájtjától
  (`F`) a `*` előtti utolsó bájtig.
- A fogadó eldobja a nem `FWU `-val kezdődő, a túl hosszú, a rossz CRC-jű és
  az ismeretlen fajtájú sort; válasz nincs rá (a gazdánál időtúllépés).
- A leghosszabb sor: a `data` a típus `chunk`-jával; 512 B-os darabbal kb.
  750 karakter, 1024 B-ossal kb. 1450. Az eszköz sorpuffere legalább ekkora
  (a típus `chunk`-ja ehhez igazodik).
- CLI-s porton az `FWU` egy CLI-parancs; a gazda a visszhangot és a promptot
  azon ismeri fel, hogy nem `FWU `-val kezdődik. CLI nélküli porton az eszköz
  csak `FWU`-sorokat küld. A konzolos port részletei: „CLI-s port”.

## CLI-s port (a konzollal közös vonal)

Az eszköz konzolja (CLI) és a fwupd ugyanazon a vonalon (pl. a SAMS70-es
szzs_sw_mbmc UART0-ja, a gazda a PC). Az eszközön a `FWU` egy CLI-parancs,
amely a teljes sort a soros szállításnak adja (`fwupdSERIAL_CLI`,
`eFwupdSerialLine()`); a keret, a fajták és a menet ugyanaz.

- **A gazda** minden olyan sort eldob, amely nem `FWU `-val kezdődik, rossz a
  CRC-je, vagy nem az eszköz fajtája (`ok`, `busy`, `noid`, `req`, `status`):
  így kiesik a CLI parancs előtti és utáni kiírása (mysc: `---`, prompt), és
  egy esetleges visszhang is (a gazda saját `id`/`info`/`data`/`poll`-ja). A
  mysc CLI-je nem visszhangoz.
- **Az eszköz** a válaszát egyben írja a vonalra; a konzolra írt más szöveg
  (napló) nem kerülhet egy `FWU`-sor közepére. A félbevágott sort a CRC
  kiszűri, de a gazda ismétel: letöltés alatt a napló jobb, ha hallgat.
- **A sor hossza:** a CLI sorpufferének a leghosszabb `data`- és `info`-sort
  is el kell fogadnia (`fwupdSERIAL_LINE_MAX`). Kisebb pufferhez a típus
  `chunk`-ja kisebb (256 B: kb. 430 karakteres `data`-sor; az `info`-sor kb.
  300). A túl hosszú sort a CLI csonkítja; a CRC kiszűri.
- **Késés:** a mysc CLI-je 100 ms-onként fut, egy sor feldolgozása ennyivel
  később indulhat; ez belefér a `T_RESP`-be, de a letöltés lassabb. A gazda
  csak a válasz után küldi a következő sort (mint mindig).
- **Törlés alatt** a gazda nem küld semmit (a konzolra sem gépelünk): a
  bájtok elvesznek, a CLI-be félsor kerülhet.

### Saját vonal és konzol egyszerre (D-012)

Egy eszköz két úton is kaphat `FWU`-sorokat: a saját vonalán (pl. egy
közvetítőtől, az mbmc-nél a SAM-tól a J9-en, keretbe csomagolva) és a
konzolján, `FWU` CLI-paranccsal (`fwupdSERIAL_CLI_CMD`). A keret, a fajták és
a menet ugyanaz; **a válasz azon az úton megy, amelyen az utolsó kérés
jött.**

- **Egyszerre egy gazda.** A két út nem két párhuzamos frissítés: amíg az
  egyiken frissítés megy, a másikon nem küldünk `FWU`-sort. Ha mégis, a
  válaszok rossz úton mehetnek ki; a gazdák ezt időtúllépésnek látják és
  ismételnek. Rossz kép így sem kerülhet be (MD5, aláírás).
- A törlés alatti csend mindkét útra érvényes: a gazda nem küld, és a
  konzolra sem gépelünk.

## Fajták

| Irány | Fajta | Tartalom | Mi |
|---|---|---|---|
| gazda → eszköz | `id` | eszközazonosító | az eszköz azonosítója (D-002); a gazda képzi |
| gazda → eszköz | `info` | v2 `info` | bejelentés |
| gazda → eszköz | `data` | v2 `data` | egy darab |
| gazda → eszköz | `poll` | — | lekérdezés |
| eszköz → gazda | `req` | v2 `req` | kérés; a gazda a `<gyökér>/<típus>/req`-re teszi |
| eszköz → gazda | `status` | v2 `status` | a gazda a `<gyökér>/<típus>/<id>/status`-ra teszi |
| eszköz → gazda | `ok` | — | fogadva, nincs kimenő üzenet |
| eszköz → gazda | `busy` | — | nem fogadtam (törlés, vagy a darabpuffer foglalt): ismételd |
| eszköz → gazda | `noid` | — | nincs eszközazonosítóm: küldj `id`-t |

## Menet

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

## Idők és alapértékek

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
