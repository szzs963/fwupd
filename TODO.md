# TODO

Szabályok: `/media/wrkvol/Projects/claude/common/feljegyzesek.md`.

## Hibák

## Tervezett

- [ ] BC660K `+QMTRECV` vételi korlátjának mérése (trzj), a felület véglegesítése előtt.
- [ ] Nem mysc-es portolási réteg (trzj).

## Ötletek, eldöntendő

- [ ] UDP-szállítás (D-004): hogyan jut el a bejelentés az eszközhöz — valószínűleg az eszköz kérdez rá időnként, mert NAT mögött csak ő kezdeményezhet. (2026-12-04)
- [ ] UDP-szállítás (D-004): binárisan mehet-e a darab (Base64 nélkül), és mekkora lehet az MTU miatt. (2026-12-04)
- [ ] UDP-szállítás (D-004): kell-e a bejelentés hitelesítése, hogy hamis csomag ne indíthasson vagy szakíthasson meg letöltést (a képet az Ed25519 már védi). (2026-12-04)
- [ ] UDP-szállítás (D-004): melyik hálózati réteg valósítja meg a portot az első UDP-s eszközön. (2026-12-04)
