# TODO

Szabályok: `/media/wrkvol/Projects/claude/common/feljegyzesek.md`.

## Hibák

## Tervezett

- [ ] BC660K `+QMTRECV` vételi korlátjának mérése (trzj), a felület véglegesítése előtt.
- [ ] 0.1.0 kiadás (a rtum_io padpróbája kész, 839ca47)
- [ ] wanmqtt: az `rxbad` bontása okonként (`rxbadto`: `wanmqttT_BIN_MS`
      lejárt; `rxbadtrail`: rossz záró CR LF), a 0.1.0 után (a rtum_io javaslata;
      a padon a kártya visszakapcsolása után egyszer `rxbad=1`).
- [ ] Azonosítók az alkalmazástól (a fw-szerver kérése, 2026-12-03; a MasterGood
      szabályának gazdája a `satrax/MasterGoodProject/szzs_sys_mqtt_protocol`):
      mindhármat az alkalmazás adja át, a fwupd nem feltételezi, hogy bármelyik
      kettő egyenlő (MasterGood: client_id = hw_id; trzj: nem).
  - kliensazonosító (`client_id`): az MQTT-kapcsolat neve a brókeren;
  - eszközazonosító (`device_id`): a `fw/<típus>/<device_id>/status` topicban és
    a `req` `id=` mezőjében (MasterGood: fix IP; trzj: TRID);
  - hardverazonosító (`hw_id`): új `status` mező, `hw=<hw_id>` (legalább `boot`,
    `run`; a hely és a forma eldöntendő); MasterGood: `MG-<UID b64url>`.
  - Teendők: protokoll.md (a fentiek + „Hozzáférés” rész hivatkozással); a
    `wanmqttCLIENT_PREFIX` + `wanmqttUID` képzés kivezetése; DECISIONS.md
    bejegyzés. Az rxbad-bontás után, a következő kiadásban (törés: a verziót a
    kiadáskor döntjük el). Kész után szólni a `szzs-sw-fw-server-*`
    munkamenetnek (a szerver a `hw=` naplózását erre várja). (2026-12-03)
- [ ] Quectel-megvalósítás (`src/modem/quectel/`): BC660K (trzj), BG (RTU6 ccmod).
- [ ] Nem mysc-es portolási réteg (trzj).

## Ötletek, eldöntendő
