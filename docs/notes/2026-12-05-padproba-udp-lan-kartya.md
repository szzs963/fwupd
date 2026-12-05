# Padpróba: UDP-szállítás a LAN-kártyán (2026-12-05)

**Cél:** a fwupd UDP-szállítása (D-008) valós eszközön: teljes frissítés a
fw_serverről, a siker jele az újraindulás utáni `st=run` az új md5-tel
(a sikerfeltételt a sw_lan-nak 2026-12-04-én adtam meg).

**Összeállítás:**
- Pad (testlab): ETH_KSZ8863_LAN kártya 00-3 (10.20.1.11, hw-v1.0 kézzel
  átalakítva) az RTUC-ban; a gazda (rtuc_slave `11c7ee2`) adja az
  `AT+SXFWSRV`-t. GOOSE-figyelés a 00-4-ről.
- Kártya: sw_lan a fwupd `b2b5244` (0.3.1-dev) másolatával, `--transport udp
  --port mysc`; mysc 1.22.2.dev.1. Beállítás: `ulFwupdUdpPortRxMax()` 1472,
  `fwupdDEVICE_ID_MAX` 15, `fwupdUDP_STEP_DONE` 1, `fwupdT_POLL_MS` 60 s.
- fw_server az R9-en, 10.20.1.250:47100, `ethlan`, chunk 1024.
- Részletek, képek, nyers napló: sw_lan
  `docs/notes/2026-12-05-fwupd-udp-padproba.md` (086627d), testlab
  `docs/notes/2026-12-05-lan-udp-frissites/`.

**Menet és megfigyelések:**
- 1. kör (A → B, chunk_interval 10 ms): törlés egy lépésben, kb. 2,4 s; a
  GOOSE-csend kb. 2,1 s. Letöltés 167 356 B, 115 s: `ubusy=318` a 482
  fogadott datagramból, a hiányokat a `req` 10 s-onként (`fwupdT_REQ_MS`)
  kérte újra (164 → 109 → … → 1). `ufmterr=0 txfail=0 wrerr=0 bad=0`.
  Ellenőrzés, újraindulás, a B fut (`own=9146a192…`), a saját `info`-ja nem
  indít letöltést. **Az `st=run` nem jutott el a szerverhez.**
- Ok: induláskor a fwupd az `st=run`-t küldi először, utána a `poll`-t; a
  kártya lwIP-je (`ARP_QUEUEING` 0) a feloldatlan szervercímre csak egy
  datagramot tart, a `poll` kiszorította a status-t, és az `udp_sendto()`
  mindkettőre `ERR_OK`-t adott. A saját `info`-ra a mag csak
  `fwupdT_RUNSTAT_MS` (10 perc) után ismétli az `st=run`-t.
- A sw_lan javítása (e265300): a feloldatlan címre küldött datagram után a
  port legfeljebb 2 s-ig „nem kész”.
- 2. és 3. kör (B → C, C → D, chunk_interval 40 ms): a 164 darab 6,5 s alatt,
  újrakérés nélkül (`ubusy=0 ufmterr=0 txfail=0`); 15:03:49 és 15:06:25
  `st=run` az új verzióval és md5-tel → FRISSITVE, a status a `poll` előtt.
  A reboot és az `st=run` között 26,6 s (a kártya indulása, sw_lan TODO).
  GOOSE-csend a 00-4-en: törléskor kb. 2,1 s, rebootkor kb. 24,6 s. Napló:
  testlab `docs/notes/2026-12-05-lan-udp-frissites/ujraproba-c-d/`.

**Eredmény:** az UDP-szállítás padon működik: letöltés, ellenőrzés, csere,
`st=run` az új képpel, a saját kép bejelentése nem indít letöltést. A
fwupd-ben két gyengeség derült ki:
- egy elveszett indulási `st=run` 10 percig nem ismétlődik (szállítástól
  független);
- a mysc-es port a tárat egy lépésben törli, nem szektoronként, így a
  szektoronkénti csendre várás (D-006, D-008) nem érvényesül.

**Következmény:** mindkettő a `TODO.md` „Hibák” alatt; a javítás a
felhasználó döntésére vár. A fw_server ethlan-üteme 40 ms lett, a
`poll` náluk életjel (az `st=run` a siker). CHANGELOG `Verification`.
