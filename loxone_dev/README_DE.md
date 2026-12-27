> Neuer Stand: MQTT ist in den Loxone-Profilen ausgeschlossen. Siehe [README_NO_MQTT_DE.md](README_NO_MQTT_DE.md). Die nachfolgende Beschreibung dokumentiert den vorherigen Stand; Modbus-Register bleiben unverändert.

# SmartEVSE 3.11.4 + Loxone Modbus TCP (Entwicklungsstand)

**Nur Quellcode für Build und Prüfstand. Nicht in einer produktiven Wallbox flashen.** Kein ESP32-Build, keine Messung der Laufzeit oder RAM-Reserve, keine geprüfte elektrische Ladesteuerung. Keine neue Firmware-BIN beigefügt. Die originalen hochgeladenen Archive wurden nicht verändert.

## Basis und Flash

Release v3.11.4 von dingo35/SmartEVSE-3.5, Commit 25dcdd4f28a81396167b5a69e99ce4ec5e30f9c0 (aus dem bereitgestellten Archiv). Das ebenfalls bereitgestellte offizielle Dist-ZIP enthält firmware.bin mit exakt 1.516.240 Bytes; eine App-/OTA-Partition hat 0x1B0000 = 1.769.472 Bytes. Das ergibt 253.232 Bytes = 247,3 KiB Reserve (14,31 % der Partition) vor dem Zusatz. Bei der signierten originalen Datei sind es 252.720 Bytes; die jeweilige Format-/Signaturbehandlung beim OTA ist noch zu prüfen. Das ist keine Messung des eigenen Builds und keine Aussage über verfügbaren Heap.

## Architektur und Änderungen

Die v3.11.4 bleibt Basis, einschließlich Original-Webinterface, CH390D/EtherLCD-Ethernet-Treiber, RS485, RFID, OCPP/MQTT und der bisherigen Updatefunktionen. Der Treiber wird weder ersetzt noch nachgebaut. In den neuen Profilen veröffentlicht er lediglich die Ethernet-IP und eine Generation (Link-/IP-Wechsel), sodass der zusätzliche Mongoose TCP-Listener in der bestehenden network_loop() auf die LAN-Adresse binden kann. Kein neuer Netzwerkstack; maximal zwei Modbus-TCP-Verbindungen, 1040 Byte Anwendungspuffergrenze je Verbindung (Mongoose/lwIP können darüber hinaus dynamische Puffer verwenden). Die bestehende WLAN-Funktionalität der Originalfirmware bleibt vorhanden. Für reinen LAN-Betrieb WLAN in den vorhandenen Einstellungen deaktivieren; der Modbus-Dienst selbst bindet nur an die CH390D-IP und nicht an eine WLAN-IP. Kein neuer Web-Dienst und keine Modifikation der Webassets.

Der Standard-Build `release` ist weiterhin der unveränderte Standard (Feature-Guards). Neue PIO-Profile:
- `loxone-readonly`: FC03/FC04, ausschließlich Diagnose. Keine Änderungen der bisherigen Ladefreigabe oder Schutzlogik. FC06/16 werden abgelehnt. Kein Loxone-Timeout in dieser Variante; sie überwacht nur.
- `loxone-limiter-test`: zusätzlich experimentelle FC06/FC16 Strombegrenzung und Lade-Pause über eine flüchtige Lease. **Nicht für den Betrieb freigegeben.** Erst nach ESP32-Kompilierung und geeigneten Tests weiterentwickeln. Start ohne frischen Loxone-Befehl gesperrt. Kein Override der ursprünglichen RFID-/lokalen Autorisierung; keine Modbus-Phasenumschaltung; kein direkter Schütz-/GPIO-Zugriff durch den Modbus-Handler. Modbus ändert weder persistenten AccessStatus noch C2-Einstellung.

Die ursprüngliche Normalbetriebs-/RS485-/RFID-/Schutzlogik ist in der Read-only-Variante unangetastet. In der Limiter-Variante werden ausschließlich zusätzliche Restriktionen in der vorhandenen Ladesteuerung eingefügt: finaler Veto vor STATE_C, Nebenbedingung in den A/B-Übergängen, begrenzte Stromvorgabe nach bestehendem Override und in SetCurrent, Aufruf des bestehenden C1/B1-Pausepfades bei Verlust der Freigabe. Kein Setzen von AccessStatus oder EnableC2 durch die Netzwerk-Routine. Ein veralteter/fehlender EV-Zähler oder WLAN-Fallback erteilen keine Freigabe.

Gültig als Entwurf für den bekannten Aufbau: festes Kabel, 11 kW (16 A max pro Phase), Standalone/Normal, Eastron EV-Zähler über RS485, DC-RCM konfiguriert/aktiv; OCPP deaktiviert, keine CP-Duty-Override-Regelung. Die tatsächliche elektrische Installation/RCM-Funktion, lokalen Parameter, zeitliche Reaktionen des Zustandsautomaten und unabhängigen Schutzorgane müssen weiterhin geprüft werden. Keine bestätigte Sicherheitswirkung aus PC-Tests ableitbar. Bei einem vorhandenen Zwischenverteiler den upstream-Hinweis zur getrennten CircuitMeter-Konfiguration beachten: EV-Zähler misst bei diesem Nutzer nur Wallbox; Hausanschluss- und Lastmanagement sind separat zu prüfen.

## Loxone (Entwurf, nicht Inbetriebnahme-Anleitung)

IP der Wallbox im LAN (DHCP-Reservierung möglich), TCP 502, Unit-ID 1, 0-basierte Adressen, FC03/FC04. Für einzelne Werte z.B. 1s Abfragezyklus als Startwert für Tests. Temperaturen/Ströme/Leistung siehe REGISTER_TELEMETRY.csv; Werte aus der Originalfirmware, nicht neu abgefragte RS485-Register. 32-Bit-Werte High Word zuerst. Nicht über reservierte Register lesen; sie werden abgelehnt. Zählerwerte können vor der ersten gültigen Messung oder bei Kommunikationsausfall alt sein; roher Zähler-Timeout ist kein Nachweis gültiger Messwerte. Die Ladeleistung ist ein INT16 in W (Originalfeld); keine künstliche Filterung. RCM-Register 27 zeigt nur Konfiguration, nicht Funktion.

Nur Limiter-Testprofil: REGISTER_LIMITER_TEST.csv. Die geplanten Auth-/Phasenregister 101/102 sind absichtlich reserviert. Bei FC06 zuerst 100 (z.B. 100 für 10 A), 103 (1 zusätzliche Freigabe), danach 104 (neue Sequenz). Bei FC16 ab Adresse 100 fünf Worte, Werte [Strom,0,0,Freigabe,Sequenz]; 101/102 müssen 0 sein. 0 an 100 oder 103 sperrt sofort im Lease-Modell; Erhöhen erfordert neuen Commit. Eine bereits verwendete Sequenz erneuert den Watchdog nicht; während aktiver Lease nur vorwärts (mit Wrap). 104 muss zyklisch einen neuen Wert erhalten, z.B. alle 2 s als Prüfwert; 10 s sind ein vorläufiges Timeout. Nach Ablauf/Linkwechsel werden 100 und 103 ebenfalls neu benötigt, kein Wiederanlaufen aus alten Staging-Daten. Neue Netzwerkverbindung allein rearmt nicht. Firmware prüft Lease-Ablauf in vorhandener 10-ms-Ladesteuerung unabhängig vom Netz-Loop und soll den originalen C1/B1-Stopppfad nutzen; das ist keine Zusicherung einer physischen Abschaltzeit. Die bestehende C1-Abfolge benötigt selbst Zeit. Upstream-Zeitgesteuertes Laden, alternative Schreibzugriffe (REST/MQTT/OCPP) und echte Loxone-Verbindungsabläufe müssen gemeinsam überprüft werden. Status 105-107 ist nur Lease-Zustand, nicht bestätigte physische Freigabe.

Modbus TCP enthält keine Authentifizierung; für das geplante Einsatzkonzept Netzwerksegmentierung, ausschließlich vertrauenswürdiger Loxone-Schreibclient, kein Portforwarding. Das Original-Webinterface bleibt unverändert, man darf darüber während eines Limiter-Tests keine konkurrierenden Einstellungen/Overrides ändern. Zugriffskontrolle für eine produktive Modbus-Schnittstelle ist noch zu planen.

## Build und Tests

Im Originalprojektordner SmartEVSE-3 werden später bei vorhandener PlatformIO-Umgebung zunächst nur die Builds (nicht Upload) ausgeführt:

    pio run -e release
    pio run -e loxone-readonly
    pio run -e loxone-limiter-test

Der Vergleich von Flash-Größe, free heap / largest free block und Task-Stackreserve muss mit der Zielhardware und gleichzeitiger HTTP-/RS485-/Modbus-Last stattfinden. Die originalen Build-Skripte, Abhängigkeiten und OTA-Bedingungen bleiben erhalten; eigene Firmware/Auto-Update-Kompatibilität/Signierung ist noch nicht geprüft.

PC-Prüfung: `TEST_RESULTS.txt` (ASAN/UBSAN Protokoll und Lease, 100000 Frames je Suite; Adapter-Syntax mit der originalen Mongoose-Headerdatei und ESP32-Stubs; statischer Präprozessorvergleich; extrahierte lokale Gate-Funktion mit simulierten Eingängen). Testskripte im tests-Ordner. check_guards.py erwartet die separat entpackte, originale v3.11.4 als Argument. Keine Hardware-Ausführung; insbesondere keine geprüfte CP-/Schützsequenz, Hardwareüberwachung, Netzteilausfall, RCM, LAN-Recovery oder parallele Tasks. Daher noch keine .bin zum Flashen.

Nächste Schritte: zuerst Read-only-Build und RAM/Flash messen, dann Limiter auf geeignetem, abgesichertem Prüfstand validieren (Timeout, Reconnect, gültige und ungültige Requests, RFID manuell OFF/PAUSE, RCM, Temperatur, Zählerverlust, Phasenverhalten). Erst danach die getrennte Loxone-Autorisierung und Phasenanforderung sauber integrieren. Tatsächlicher Einsatz nur nach qualifizierter Prüfung.
