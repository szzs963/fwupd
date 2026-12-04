# A WAN-kártya frissítése a gazdán át, padpróba (2026-12-04)

**Cél:** a soros szállítás (D-006) és a közvetítő (D-005) együtt, valós
hardveren: a WAN-kártya frissül-e a rtum_io-n át, és nem indítja-e újra a
wanhost a kártyát törlés vagy bootloader-másolás közben.

**Összeállítás:** a mérést a testlab végezte, a menetet a sw_wan munkamenete
vezette; részletes jegyzet: sw_wan `docs/notes/2026-12-04-fwupd-padproba.md`.
Pad, R9 bróker, fw_server `data/pad` (bd9816f, `ethwan` típus). Kártya:
sw_wan, fwupd-másolat 3dea395-ről (serial + mysc), mellette a sw_wan 5c8acae
TX-kész javítása. Gazda: rtum_io cc71791 (fwupd b717a9d `--relay`, wanhost
259ef69 `vWanHostHold`), kép `build_padR`. Közös MasterGood-kulcs. A
bejelentés rövid `v=`-vel (a 23 karakteres korlát miatt, lásd 04587cd).

**Menet és megfigyelések** (a sw_wan munkamenetének jelentése szerint):

- 16:00:20 `st=erase`, a közvetítő tart (wanhost `holds` 4 → 5).
- 16:00:23–16:01:23 letöltés: 165 972 B, 325 darab (512 B), 60 s; a kártyán
  `crcerr=0`, `fmterr=0`, `busy=0`.
- 16:01:26 `st=reboot`, tartás; 16:01:51 a kártya fut (`dev=(none)`),
  16:01:54 `dev=192.168.48.71`, a tartás feloldva, `holds=8`, a wanhost
  `connects` 2 → 3.
- A wanhost nem indította újra a kártyát (`cardresets=0`). A közvetítő:
  `lost` nem nőtt, `busy=0`, `badline=0`, `pubs` 1 → 19.
- A közvetítő `timeouts`: letöltés alatt +14, az újraindulás alatt +48
  (tartás alatt, várt), utána +1. A letöltés alatti 14 okát nem néztük;
  adat nem veszett el.
- Utána a kártyán: az új verzió fut, `Md5App = Md5AppStore`, `FW own=4305b9c1…`,
  OPTCR változatlan. fw_server: `FRISSITVE ? -> 4305b9c1…` (a `?`: az előző
  `st=run` a szerver indulása előtt ment ki).

**Eredmény:** a WAN-kártya frissítése a gazdán át működik (e423b711 →
4305b9c1); a tartás a törlés és az újraindulás alatt megvédte a kártyát a
wanhost újraindításától.

**Következmény:** CHANGELOG `Verification`; TODO: a letöltés alatti 14
időtúllépés oka. A 04587cd (verziókorlát 47) padon még nem futott.

**Kiegészítés 2026-12-04 (2. próba, 04587cd, hosszú `v=`):** a testlab
mérése szerint (16:23:08 → 16:24:18) a kártya `txbusy` 2 → 12, a gazda
`timeouts` 297 → 311 (az újraindulás alatti, tartásos +49 nélkül). A
letöltés alatt a kettő együtt nőtt (+7, +7), a törlés körül kb. +7
időtúllépés jött `txbusy` nélkül (türelmi szabály, várt); `lbusy=0`,
`lovf=0`. A 14 időtúllépés oka tehát a kártyán eldobott kérdés; javítás:
535753e. Ugyanekkor kiderült: a gazda a tárolt `info`-t lejárat nélkül adta
tovább (leállt szervernél a régi bejelentés letöltést indított, `got=0`
után `idle`); javítás: a tárolt `info` 150 s után lejár.

**Kiegészítés 2026-12-04 (3. próba, kártya 535753e / sw_wan c363ff5):** a
testlab mérése szerint a letöltés alatt a gazda `timeouts` +0 (378 → 378),
a kártya `txbusy` +11 (2 → 13): a kártya a válasza alatt beérkező kérdést
kivárta, nem dobta el. A törlés körül +4, az újraindulás tartása alatt +48
időtúllépés (várt). Gazda: rtum_io `build_padR` (a tárolt `info` lejárata,
9ebf2be, még nincs benne). Kártya: 3B (647b22eb).
