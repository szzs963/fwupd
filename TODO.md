# TODO

Szabályok: `/media/wrkvol/Projects/claude/common/feljegyzesek.md`.

## Hibák

- A mysc-es port a tárat egy lépésben törli, nem szektoronként (*fwupd_mysc.c* `eFwupdPortErase()`), ezért a csendre várás szektoronként (D-006, D-008, *docs/protokoll_serial.md*, *docs/protokoll_udp.md*) nem érvényesül. (2026-12-05)
  - az `eFlashErase()` (mysc *flash.c*) a szektor törlése után a BSY-t nézi, de a flash-ről futó CPU a törlés végéig áll, így a ciklus megszakítás nélkül megy tovább a következő szektorra
  - a LAN-kártyán 2 szektor egy lépésben, kb. 2,4 s (*docs/notes/2026-12-05-padproba-udp-lan-kartya.md*); padon eddig elfogadható volt
  - javítás: a port szektoronként hívja az `eFlashErase()`-t, a közbülső lépésekben BUSY-t ad
- Újraindulás után a szerver nem kapja meg az `st=run`-t, ha az indulási status elveszik: a mag a saját képre szóló `info`-ra csak `fwupdT_RUNSTAT_MS` (10 perc) után ismétli (*fwupd_v2.c*). (2026-12-05)
  - padon UDP-n (*docs/notes/2026-12-05-padproba-udp-lan-kartya.md*): az ARP kiszorította; a sw_lan portja javította (e265300), a mag gyengesége megmaradt
  - javaslat: az indulás utáni első saját `info`-ra mindig `st=run`; a felhasználó döntésére vár

## Tervezett


- [ ] BC660K `+QMTRECV` vételi korlátjának mérése (trzj), a felület véglegesítése előtt.
- [ ] Nem mysc-es portolási réteg (trzj).


## Ötletek, eldöntendő

- [ ] UDP-szállítás (D-008): a bejelentés hitelesítése, hogy egy hamis `info` ne indíthasson törlést (most: zárt LAN, a kép aláírt). (2026-12-04)

- [ ] Közvetítés (D-005): a lefelé irányuló üzenetek pontos formája (lekérdezés, bejelentés, darab, megszakítás). (2026-12-04)
- [ ] Közvetítés (D-005): a klasszikus CAN-darabolás (8 bájtos keretek, azonosítók). (2026-12-04)
- [ ] Soros keretezés (D-006): a pontos időtúllépések és ismétlésszámok (`docs/protokoll_serial.md`). (2026-12-04)
- [ ] Közvetítés (D-005): a saját Modbus függvénykódja a frissítéshez. (2026-12-04)
- [ ] Közvetítés (D-005): több azonos típusú közvetített modul (CAN, Modbus) azonosítójának szabálya (MasterGood: `szzs_sys_mqtt_protocol` TODO 4.; a WAN-kártyáé eldőlt: a gazda fix IP-je). (2026-12-04)
- [ ] Közvetítés (D-005): a modullista megadása a közvetítőnek (busz, cím, típus); most egy közvetítő egy eszközt kezel (*fwupd_relay.c*). (2026-12-04)
