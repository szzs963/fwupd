# TODO

Szabályok: `/media/wrkvol/Projects/claude/common/feljegyzesek.md`.

## Hibák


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
- [ ] Diagnosztika: a `why=md5` a port azonosító-ellenőrzésének minden hibaágára ugyanaz (tábla nincs meg, hossz, tábla-MD5, számolt MD5; *fwupd_mysc.c* `eFwupdPortCheckId`), és a darab utáni visszaolvasás csak a darab saját bájtjait nézi; külön why-kódok segítenék a hibakeresést (az mbmc-s D-cache-es flash-hibánál töréspont kellett hozzá). (2026-12-13)
- [ ] Közvetítés (D-005): a modullista megadása a közvetítőnek (busz, cím, típus); most egy közvetítő egy eszközt kezel (*fwupd_relay.c*). (2026-12-04)
