# A mysc-es kép azonosítója

A mysc-es eszközök (bootloader + programinformációs tábla) képazonosítója
(`md5=`) a **tábla MD5-je szabványos alakban**. Ezt számolja a bootloader, és
ezt ellenőrzi a `src/port/mysc/fwupd_mysc.c` (`eFwupdPortCheckId`).

- **A kép:** a `build/bin/<projekt>_app.bin` (a `binprepare` utáni app-rész).
- **A programinformációs tábla** (32 B, little endian, mysc `bootloader.c`
  `str_prginfotable_t`). A bootloader a kép első 0x200 bájtjában keresi a
  `55 55 55 55` mintát (a rtum_io-ban a 0x188-as címen van).

  | Bájt (a mintától) | Mező |
  |---|---|
  | 0–3 | `0x55555555` |
  | 4–7 | mezőhossz: az app flash-területének mérete, nem a képé |
  | 8–11 | programhossz: a kép hossza (= a fájl hossza) |
  | 12–27 | MD5, **fordított bájtsorrendben** |
  | 28–31 | `0xaaaaaaaa` |

- **Az azonosító:** MD5 a kép 0-tól a programhosszig, a tábla MD5 mezőjének 16
  bájtja helyén nullákkal, szokásos MD5-tel (pl. Python `hashlib.md5`). A
  táblában ennek a 16 bájtnak a fordítottja áll. Nem a fájl `md5sum`-ja.
  Példa (a 2026-12-02-i rtum_io build): a táblában `b0d0ec16…508e81`, az
  azonosító `818e50eb6b9a5fb24e96f5f216ecd0b0`.
- **A futó program azonosítója:** a bootloader számolta, `xgNoInitRam.ulaMd5App`.
- **A tár** (AppStore, mysc `flash.h`): a bootloader minden induláskor
  kiszámolja az app és az AppStore MD5-jét. Ha az AppStore-é jó **és** eltér
  az appétól, átmásolja. A félbemaradt letöltésnek rossz az MD5-je, ezért az
  nem kerülhet futásra. Rossz aláírású képnél ezért kell törölni a tárat.
- **Indulás után** (`eFwupdPortStoreStale`): ha az AppStore érvényes és a futó
  programmal egyezik (egy frissítés után), a mag törli; különben egy későbbi
  SWD-s beírás után a bootloader ezt a régi képet másolná vissza.
  A `fwupdSTALE_INVALIDATE`-tel (D-011) a mag ehelyett az
  `eFwupdPortInvalidateStore()`-t hívja: ez csak a tár első szektorát
  (SAMS70: egy 8 KB-os egységet) törli. A bootloader a programinformációs
  táblát csak az első `PATT_SEARCH_LENGTH` (0x200) bájtban keresi; ha nincs
  meg, nem másol, és az AppStore MD5-je sem egyezik többé a futó programéval.
  Egy későbbi letöltés előtt a mag úgyis a teljes tárat törli. A tábla
  helyét a projekt linkerszkriptje adja: az első 0x200 bájtban kell lennie
  (a bootloadernek is ott kell).
- **Törlés:** szektoronként, egy lépés egy szektor (`eFwupdPortErase()`): a
  CPU a törlés alatt áll (a kód a flash-ből fut), ezért az `eFlashErase()`
  egy hívással a teljes tárat megszakítás nélkül törölné. 128 KB-os
  szektoronként kb. 1–2 s; a mag minden szektor előtt legfeljebb
  `fwupdT_IDLEWAIT_MS`-ig vár a kapcsolat csendjére. A tár eleje és vége
  szektorhatár (STM32F4: 4 × 16 KB, 64 KB, utána 128 KB-osak), különben a
  törlés hibával áll le.
- **SAMS70** (mysc_sam_s70, D-010): ha a mysc `flash.h`-ja megadja a
  `flashERASE_UNIT`-ot, a port ezt veszi: egy lépés egy 8 KB-os törlési
  egység (EEFC EPA, 16 lap), a CPU közben a RAM-ból vár, a megszakítások
  tiltva. A tár eleje és vége 8 KB-os határ. A tár visszaolvasása előtt a
  Cortex-M7 D-cache-ét a tár címtartományán érvényteleníti (ha be van
  kapcsolva). A „csendre várás a törlés előtt” itt különösen fontos: a
  törlés alatt a megszakítások is állnak.

Előzmények, padmérések: rtum_io `docs/fw_mqtt.md` (1. változat) és
`docs/notes/2026-12-03-fw-mqtt-*`.
