# MQTT-keretezés

A darabprotokoll (`protokoll.md`) MQTT-n: az üzenetek a topicokban, szó szerint.
Első alkalmazás: a rtum_io (a bróker a WAN-kártyán át).

## Topicok

| Topic | Ki küldi | QoS | Mit |
|---|---|---|---|
| `fw/<típus>/info` | szerver | 0 | bejelentés, 60 s-onként, retain nélkül |
| `fw/<típus>/req` | eszköz | 1 | kérés: mi hiányzik egy ablakban |
| `fw/<típus>/data` | szerver | 0 | egy darab |
| `fw/<típus>/<eszközazonosító>/status` | eszköz | 0 | hol tart |

`<típus>`: rövid eszköztípus-név (pl. `rtumio`, `rtumsw`, `rtucsl`).

Az eszköz az `info`-ra mindig, a `data`-ra csak letöltés közben iratkozik fel.

## Hozzáférés

A bróker elérése (belépés, ACL, TLS) és az azonosítók képzése a rendszer
szabálya, nem ennek a protokollnak a része. A MasterGoodé:
`../satrax/MasterGoodProject/szzs_sys_mqtt_protocol/docs/mqtt.md` (belépés: 1.,
kliens- és hardverazonosító: 2., eszközazonosító: 3.). A képek hitelességét a
bróker beállításától függetlenül az Ed25519-aláírás adja (rtum_io D-009; `protokoll.md` „A kép azonosítója és ellenőrzése”).

## A szerver menete

Az 1. változatéval azonos (küldendő halmaz offset szerint körbe, közös `data`
több letöltőnek, a más MD5-re szóló `req` csak naplózva), azzal a különbséggel,
hogy egy `req` csak az ablakát teszi a halmazba.

## Nyitott

- **A BC660K vételi korlátja** (`+QMTRECV`): a dokumentáció csak a küldést adja
  meg (1460 B szöveges módban; ez csak a kicsi `req`-et és `status`-t érinti). Mérendő, mielőtt a felület végleges; ettől függ a
  BC660K-s típusok `chunk`-ja és `fwupdCHUNK_MAX`-ja.
