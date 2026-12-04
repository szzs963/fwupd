# TODO

Szabályok: `/media/wrkvol/Projects/claude/common/feljegyzesek.md`.

## Hibák

## Tervezett

- [ ] BC660K `+QMTRECV` vételi korlátjának mérése (trzj), a felület véglegesítése előtt.
- [ ] Nem mysc-es portolási réteg (trzj).

- [ ] A közvetítő a WAN-kártya letöltése alatt 14 időtúllépést számolt (325 darab, adatvesztés nélkül; docs/notes/2026-12-04-padproba-wan-kartya.md). (2026-12-04)
  - ok (a 2. padpróba igazolta: a letöltés alatt a kártya `txbusy` +7, a gazda `timeouts` +7): a kártya eldobta a kérdést, amely a válasza „kiment” jelzése (TX FIFO üres + 2 ms) előtt ért be; javítva 535753e-ben (a kártya kivárja), padon még nem futott. A törlés körüli kb. 7 időtúllépés a türelmi szabály szerinti, várt.

## Ötletek, eldöntendő

- [ ] UDP-szállítás (D-004): hogyan jut el a bejelentés az eszközhöz — valószínűleg az eszköz kérdez rá időnként, mert NAT mögött csak ő kezdeményezhet. (2026-12-04)
- [ ] UDP-szállítás (D-004): binárisan mehet-e a darab (Base64 nélkül), és mekkora lehet az MTU miatt. (2026-12-04)
- [ ] UDP-szállítás (D-004): kell-e a bejelentés hitelesítése, hogy hamis csomag ne indíthasson vagy szakíthasson meg letöltést (a képet az Ed25519 már védi). (2026-12-04)
- [ ] UDP-szállítás (D-004): melyik hálózati réteg valósítja meg a portot az első UDP-s eszközön. (2026-12-04)
- [ ] Közvetítés (D-005): a lefelé irányuló üzenetek pontos formája (lekérdezés, bejelentés, darab, megszakítás). (2026-12-04)
- [ ] Közvetítés (D-005): a klasszikus CAN-darabolás (8 bájtos keretek, azonosítók). (2026-12-04)
- [ ] Soros keretezés (D-006): a pontos időtúllépések és ismétlésszámok (`docs/protokoll.md`). (2026-12-04)
- [ ] Közvetítés (D-005): a saját Modbus függvénykódja a frissítéshez. (2026-12-04)
- [ ] Közvetítés (D-005): több azonos típusú közvetített modul (CAN, Modbus) azonosítójának szabálya (MasterGood: `szzs_sys_mqtt_protocol` TODO 4.; a WAN-kártyáé eldőlt: a gazda fix IP-je). (2026-12-04)
- [ ] Közvetítés (D-005): a modullista megadása a közvetítőnek (busz, cím, típus); most egy közvetítő egy eszközt kezel (*fwupd_relay.c*). (2026-12-04)
