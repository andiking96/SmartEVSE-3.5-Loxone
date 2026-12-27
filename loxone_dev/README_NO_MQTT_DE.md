# SmartEVSE 3.11.4 – Loxone-Profile ohne MQTT

Neuer Quellcode-Stand gegenüber dem Loxone-Paket mit MQTT. Die bisherigen Modbus-TCP-Register und die Einschränkungen des experimentellen Ladestrom-Limiters bleiben unverändert.

- `loxone-readonly` und `loxone-limiter-test` setzen MQTT=0 sowie MQTT_ESP=0. MQTT-Client, SmartEVSE-Cloud-MQTT, MQTT-basierte Home-Assistant-Discovery, MQTT-Konfiguration und MQTT-App-Server-Menü werden in diesen Profilen ausgeschlossen.
- Webpack-Schritt verwendet nur `web_profiles/index_no_mqtt.html`. Alle anderen gepackten Assets bleiben inhaltlich identisch. Das alternative Webinterface enthält weder MQTT-Einstellungen noch MQTT-JavaScript.
- Ethernet-Netzwerkereignisse (einschließlich WIFImodeChanged) bleiben erhalten. OCPP, sonstiges TLS/HTTP, RS485, RFID, Phasenumschaltung und DC-Fehlererkennung bleiben im Quellcode erhalten.
- Standardprofil `release` behält die MQTT-Option samt Original-Webinterface als Rückfallmöglichkeit. MQTT-Quelltext und Bibliotheksquellen werden daher nicht aus dem Archiv gelöscht. Das Logging eines Cloud-Geheimnisses wurde in allen Profilen entfernt. Alte gespeicherte MQTT-Einstellungen werden nicht gelöscht.
- Es wird kein ESP32-Binary mitgeliefert. Erst eine vollständige ESP32-Kompilierung belegt den tatsächlich erzeugten Flashbedarf und ausgeschlossene Bibliothekssymbole. Kein gemessener Laufzeit-RAM. Nicht auf eine betriebene Elektroauto-Ladestation flashen.

## Speicherbefund
Original-Release-Binary firmware.bin: 1.516.240 Bytes.
OTA-App-Slot: 1.769.472 Bytes.
Rechnerisch frei: 253.232 Bytes (247,3 KiB; 14,31 %).
Originalindex gepackt: 14.712 Bytes; Loxone-Index gepackt: 11.295 Bytes.
Gemessene Asset-Einsparung: 3.417 Bytes (3,34 KiB).
Der Nettoeffekt der entfernten MQTT-Anwendungsfunktionen und zusätzlichen Modbus-Funktionen ist erst nach dem Zielsystem-Build bekannt.

## Prüfungen
Siehe TEST_RESULTS_NOMQTT.txt. Der ursprüngliche Testbericht und check_guards.py beziehen sich auf den vorhergehenden MQTT-Stand; der neue check_nomqtt.py prüft die MQTT-Compilerzweige und die tatsächlich gepackten Webdateien. Hosttests ersetzen weder einen vollständigen ESP32-Build noch die Prüfung an realer Hardware.
