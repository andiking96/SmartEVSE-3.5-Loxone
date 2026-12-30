# SmartEVSE → Loxone Wallbox-Baustein (v3.11.4)
Stand: Prüfstands-Kandidat. ESP32-Build separat prüfen. Keine elektrische/Hardwarefreigabe.

## Konfiguration
1. SmartEVSE im Normalmodus/Standalone, festes Typ-2-Kabel, EV-Zähler SDM630 Modbus MID V3, korrekte Zähleradresse, RFID=Lox/OCPP, DC-Fehlerstromschutz und Schutzparameter durch qualifizierte Person bestätigen.
2. Fahrzeug abstecken. Im LAN-Webinterface Hardwareprofil „1/3 Phasen umschaltbar“ und Sollwert „Watt“ auswählen, speichern, neu starten. Register 38 = 1, 39 = 1, 40 = 1 prüfen. Das Profil muss der Hardware entsprechen. Es wird keine Schutzfunktion ersetzt.
3. Im Miniserver ein Modbus-TCP-Gerät zur IP der Wallbox anlegen, Port 502, Unit 1. Adressen unten sind nullbasiert. 16-Bit-Werte wie angegeben. 32-Bit-Werte High-Wort zuerst. Keine Cloud oder MQTT.
4. Wallbox-Baustein anlegen. Maximalleistung 11 kW, Mindestleistung 1,38 kW bei 6 A und umschaltbarer oder einphasiger Hardware; feste 3 Phasen 4,14 kW. Feste 1 Phase maximal 3,68 kW nominal. Die tatsächliche Stromgrenze kann niedriger sein; 230 V Nennspannung, keine präzise Watt-Regelung. Andere maximale/minimale konfigurierbare Werte bei abweichender Hardware anpassen.
5. Baustein-Ausgänge und Eingänge nach LOXONE_WALLBOX_MAPPING.csv verbinden. Firmware-Telemetrie darf nicht zur eigenständigen Schutzabschaltung oder als Schützfeedback verwendet werden.

## LCD
Die Anzeige im Loxone-Build ist auf READY FOR CHARGING, CHARGING und ERROR reduziert. Normale Ladepausen zählen zu READY FOR CHARGING; detaillierte Freigabe-, Leistungs- und Fehlerwerte stehen im Webinterface und in den Modbus-Registern. LCD-Menü deaktiviert; lokaler OFF-Befehl per langem linken Tastendruck bei entsperrten Tasten erhalten. Vorhandene geprüfte Hardwarekonfiguration bleibt notwendig; NVS nicht löschen. 

## Native Baustein-Zuordnung
- Tp (kW) → mal 1000, begrenzt auf 0…11000, abgerundet auf ganze Watt → Holding 112.
- Ca → Holding 103 (0/1), ggf. durch eigene Stopp-/Fehler-/Berechtigungslogik zusätzlich eingeschränkt.
- Vc ← 41 (stabiler Fahrzeuganschluss).
- Cp ← 13 (INT16 W / 1000). Mr ← 16/17 (INT32 Wh / 1000, High zuerst; absoluter Import-Zählerstand, nicht Ladesitzungsenergie).
- Cac ← 3 (Zustand C, nicht physische Schützrückmeldung). Zählerleistung separat anzeigen. Prüfen, dass Daten frisch/plausibel sind; 21 ist der rohe Upstream-Zähler-Timeout, nicht selbst ein Messnachweis. Bei ungültigen/fehlenden Sensorwerten Ladefreigabe sperren.
- Ec ← eigene RFID-Freigabe in Loxone, wenn im Loxone-Modus; Uid nur zuordnen, wenn Karte mit einem realen Loxone-Benutzer abgebildet wurde. Kein direkter native RFID-/NFC-Import; Uid ist nicht der rohe RFID-Bytewert.
- Ls / Energiemanagement / Benutzereingaben bleiben in Loxone; die Wallbox folgt Tp/Ca. SoC, VIN und fahrzeugseitige benötigte Energie sind ohne PLC/ISO 15118 nicht verfügbar.
- Baustein- und Projektparameter abhängig von Loxone-Config-Version. Diese Anleitung ist keine automatisch importierbare Loxone-XML-Datei und wurde nicht in Loxone Config auf echter Hardware erprobt.

## Zyklische Steuerung
Modbus FC03/04 lesen, FC06/16 schreiben (Holding-Register).
Für Wattprofil jede Steuerperiode (z.B. 2 s) in Reihenfolge schreiben: 112 (W), 101 (RFID-Event High), 102 (Low), 103 (Freigabe), 104 (neuer UINT16-Zähler). 104 ist der Commit. Erst nach bestätigten vorangehenden Writes senden, nicht fünf asynchrone Aktoren ohne Reihenfolgesicherung. Alternativ zuerst 112 und danach zusammen FC16 ab 101 mit vier Wörtern. Falls Loxone Config die Übertragung nicht zuverlässig in dieser Reihenfolge abbildet, muss die Reihenfolge im Kommunikationsadapter realisiert und am Prüfstand verifiziert werden; nicht einfach Funktion voraussetzen. Bei Neustart, Verbindungsverlust, neuem RFID-Ereignis vollständigen Satz erneut schreiben und Sequenzwert gegenüber zuletzt gelesenem 104 ändern. Die wiederholte Übertragung desselben 104 verlängert die Lease nicht.
10 s ohne gültigen neuen Commit → Stopp über ursprüngliche Lade-Zustandsmaschine. 112=0 oder 103=0 fordert unmittelbar Begrenzung/Stopp an; keine gemessene physische Reaktionszeit. 105/106/113/114 zurücklesen und Fehler/Timeout anzeigen. 104 ist keine Schützrückmeldung.

### RFID/OCPP
Lesen 30/31 (32-bit Ereignis, als zwei UINT16), 32 (Länge), 33–36 (UID Bytes), 37 (gültig). Nur wenn aktuelles Event und UID geprüft sind, freigeben; die beiden Event-Wörter über 101/102 zurückgeben. Neue Karte/Abziehen invalidieren alte Freigabe. Bei OCPP aktiv (28) autorisiert weiterhin die Wallbox/OCPP, 101/102=0, Ca bleibt eine zusätzliche Leistungsfreigabe; kein Umgehen lokaler OCPP-Regeln.

## Hardwareprofile
| Register 38/39 | Hardware | Sollwert |
|---:|---|---|
|0|1/3 umschaltbar|A + Phasen|
|1|1/3 umschaltbar|W automatisch|
|2|1 fest, C2 aus|A + 1 Phase|
|3|1 fest, C2 aus|W|
|4|3 fest, C2 nicht verbaut|A + 3 Phasen|
|5|3 fest, C2 nicht verbaut|W|
|6|3 fest, C2 dauerhaft an|A + 3 Phasen|
|7|3 fest, C2 dauerhaft an|W|
Manuelle Profile nutzen 100 (0,1 A) und 110 (1/3), nicht 112. Siehe Haupt-README.
Bei 6 A beträgt der nominale Mindestbedarf 1380 W bzw. 4140 W. Automatik startet je nach Budget mit 1 oder 3 Phasen; nach der initialen Wahl: hoch ab 4600 W für 30 s; runter bei 1380–4139 W für 10 s. Bei Unterschreiten der momentanen Mindestleistung wird sofort Pause angefordert. Tatsächlicher Wechsel nur über die ursprüngliche SmartEVSE-Pause/Zustandsmaschine. 7 = ausgewählte Phasen, 29 = geplante Phasen; kein Kontaktfeedback. Mindeststrom oberhalb 6 A verschiebt Schwellen. Höchststrom ist 16 A je Phase, ggf. weniger durch Schutz/Parametrierung.

## Sicherheits- und Abnahmegrenzen
Netzwerkzugriff: direktes LAN-Subnetz ohne Modbus-Passwort, nur vertrauenswürdiges getrenntes Netzwerk, kein Portforwarding. Ein schreibender Host gleichzeitig, gültige Lease 10 s, sonst Modbus-Ausnahme 6. 
Kein automatisches Flashen oder Produktionsfreigabe. Unsignierter Kandidat nur für abgesicherten Prüfstand. Vor Realbetrieb insbesondere originalen RCM, CP, Ladefreigabe, Schütze, Phasenwechsel, Zählerverlust, Stop-/Watchdog- und RFID/OCPP-Verhalten, Ethernet-Verlust, Boot und Update-/Rollbackfähigkeit physisch prüfen. 

Offizielle Dokumentation:
- https://www.loxone.com/dede/kb/wallbox/
- https://www.loxone.com/dede/kb/kommunikation-mit-modbus-tcp/
