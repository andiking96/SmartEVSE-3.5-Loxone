# SmartEVSE v3.11.4 · Loxone Wallbox-Baustein, Leistungs- und Phasensteuerung

**Stand: LAN-Prüfstands-Kandidat. Kein für den realen Ladebetrieb freigegebenes Release.**

Die ursprüngliche Hardware- und Firmware-Basis bleibt dingo35/SmartEVSE-3.5, v3.11.4. Dieser zusätzliche Build ist auf die bekannte Installation zugeschnitten: festes Typ-2-Kabel, 11-kW-Wallbox, CH390D/EtherLCD, Eastron SDM630-Modbus-MID V3 als EV-Zähler an RS485, installierte DC-RCM-Erkennung, RFID, Phasenumschaltung, keine Sensorbox. Modbus TCP auf Ethernet-Port 502, Unit 1. Kein MQTT in den Loxone-Profilen. Upstream OCPP bleibt in der Wallbox. Das neue Profil heißt `loxone`. Manuelle Ampere-/Phasensteuerung bleibt kompatibel; zusätzlich gibt es einen Watt-Sollwertmodus für den Loxone-Wallbox-Baustein. Für die Anbindung siehe [Wallbox-Baustein](loxone_dev/WALLBOX_BAUSTEIN_DE.md). Ältere Testprofile besitzen weniger Funktionen; **Registerlisten nicht vermischen**.

## Automatischer Build (nur Prüfstands-Kandidat)

1. Das Archiv vollständig in einen normalen Ordner entpacken. Python 3 und Internetzugang für die Toolchain sind nötig.
2. Unter Windows `BUILD_WINDOWS.cmd` starten. Unter Linux/macOS `python3 build_loxone.py`.
3. Es wird keine feste Miniserver-IP benötigt. Die Wallbox verwendet die vom Ethernet-Netz bezogene Subnetzmaske.
4. Das Skript richtet eine eigene PlatformIO-Umgebung ein, lädt die Upstream-Toolchain/Abhängigkeiten und kompiliert das Profil. Das originale SDK-Patch-Skript arbeitet nur in dieser isolierten PlatformIO-Installation.
5. Nur nach erfolgreichem Build wird in `BUILD_OUTPUT/<Zeitstempel>/` eine `firmware.bin` und `BUILD_INFO.txt` mit gemessener Binärgröße, Slotreserve und SHA256 abgelegt. Das Buildskript prüft den Image-Header und das konservative OTA-Größenlimit und führt **keinen Upload** aus. Diese einfachen Dateiprüfungen ersetzen nicht die Zielhardware-Validierung.

GitHub Actions kompiliert auf dem Zweig `loxone-build` automatisch den LAN-Prüfstands-Kandidaten nach PC-Protokolltests. Das Artifact enthält die unsignierte Entwicklungsdatei firmware.bin und den Buildbericht. Es enthält keine private Miniserver- oder Wallbox-IP. Das Original-Release eignet sich als getrennte Rückfallversion; es ist nicht Bestandteil des neuen Kandidaten.

## Konzeption der Ladesteuerung

- Im manuellen Profil sendet Loxone wie bisher den **Ladestrom in 0,1 A** und die gewünschte Phasenzahl 1 oder 3 (Register 100/110).
- Im Leistungsprofil sendet Loxone **Watt (112)**. Bei umschaltbarer Hardware wählt die Wallbox automatisch 1/3 Phasen und berechnet den begrenzten Sollstrom anhand 230 V Nennspannung je Phase. Keine Garantie für reale Watt bei abweichender Netzspannung. Bei festen Phasen werden nur diese verwendet. Hochwechsel nach 30 s stabiler Leistung ab Mindestleistung dreiphasig + 460 W, Rückwechsel nach 10 s zwischen ein- und dreiphasiger Mindestleistung. Initiale Wahl bei frischer Lease ohne Umschaltverzögerung; Ladeunterbrechung bzw. Reduktion bei zu wenig Leistung sofort angefordert.
- Webinterface: Hardwareauswahl und Steuerungsmodus bei abgestecktem Fahrzeug speichern, danach Neustart. Bis zur Aktivierung eines geänderten Profils keine Ladefreigabe. Die Einstellung muss der tatsächlich installierten Schaltung entsprechen; keine automatische Hardware-Erkennung.
- Bei einer geänderten Phasenanforderung wird zunächst die Ladefreigabe der alten Lease gesperrt. Die neue Auswahl wird erst mit neuem Commit gültig.
- Nur die vorhandene STATE_C1/B1-Sequenz und ursprünglichen Zustände verwenden, keine direkte Modbus-Schützsteuerung. Phase wird im vorhandenen A/B1-Zustand gewählt; bei Abweichung im Ladezustand wird das Laden pausiert. Die tatsächliche Kontaktorsequenz ist nicht am Gerät geprüft.
- Maximal 16 A pro Phase; niedrigerer konfigurierter Maximalstrom und andere ursprüngliche Bedingungen gelten weiter. Zulässiger Stromwert: 0 (Ladepause) oder 60–160 in 0,1 A.
- RFID in Modus Lox/OCPP: ohne OCPP wird ausschließlich bei physisch gelesener Karte ein neuer 32-Bit-Ereigniswert und die UID für Clients im lokalen Ethernet-Subnetz bereitgestellt; Loxone prüft die UID und bestätigt den konkreten Ereigniswert. Ein neuer Kartenlesevorgang invalidiert die alte Freigabe. Lokal gespeicherte Autorisierungen sind im Loxone-Modus nicht ausschlaggebend. Beim Abziehen wird die Freigabe verworfen. Lokaler OFF/PAUSE bleibt wirksam; Loxone hebt den lokalen Stopp mit demselben Ereignis nicht automatisch auf.
- Mit OCPP aktiv bleibt die ursprüngliche Autorisierung direkt am Controller (RFID/OCPP). Loxone übergibt weiterhin das Ladestrom, gewünschte Phasenzahl und die zyklische Freigabe; es kann keine OCPP-Autorisierung ersetzen. Register 101/102 sind dann mit 0 zu befüllen.
- Loxone-Ausfall: Die 10-s-Lease ist flüchtig, bei Link-/IP-Wechsel oder Ablauf wird neu armiert. Der vorhandene Stopppfad wird angefordert. Das bedeutet NICHT, dass die physische Abschaltzeit bereits gemessen wurde.
- WLAN-Fallback/Betrieb und automatische upstream-Firmware-Updates im Komplettprofil deaktiviert; die vom Original benötigte kurze WiFi-Stack-Initialisierung beim Boot bleibt. OCPP/HTTP/TLS und der vorhandene LAN-Treiber bleiben erhalten.
- Webinterface: Loxone-Status, Ladestromanforderung, Freigabe und angeforderte Phasen; ursprüngliche Betriebs-/OCPP-/Wartungsansicht bleibt erhalten, MQTT und synthetische REST-RFID-Events fehlen im Komplettprofil.

## Physisches LCD (Statusanzeige)
Im Loxone-Build ist das LCD-Menü deaktiviert. Das Display zeigt nur drei englische Statusmeldungen, groß und zentriert:
- **READY FOR CHARGING** (zweizeilig): kein aktiver Ladezustand, inkl. normaler Ladepause, Wartezeit und fehlender Freigabe. Kein Nachweis einer aktiven Ladefreigabe.
- **CHARGING**: ursprünglicher Ladezustand C bzw. C1 während der Abschaltsequenz. Kein Schütznachweis und keine Messbestätigung der Ladeleistung.
- **ERROR**: ursprüngliche Fehlerbits (außer LESS_6A = Warten auf Leistung), nicht unterstützter oder unbekannter Zustand. Fehlerdetails weiterhin über Modbus und Webinterface.
Originale RCM- und andere Schutzfunktionen unverändert. Die lange linke Taste bleibt bei entsperrten Tasten ein lokaler OFF-Befehl; Tasten können keine Ladung mehr starten und kein Setup öffnen. LCD-Spiegel im Webinterface ohne virtuelle Menütasten. Die vorhandene Hintergrundbeleuchtung und Tasten-Sperre bleiben wirksam.
**Wichtig:** Bestehende geprüfte NVS-Hardwarekonfiguration erhalten, nicht durch Factory Reset löschen. Einstellungen, die das vorhandene Webinterface nicht unterstützt, müssen ggf. vor dem Wechsel in einem geeigneten Service-/Original-Firmwarestand durch eine qualifizierte Person eingerichtet und geprüft werden. Keine Hardware-Autoerkennung und keine Abnahme durch die Anzeige.

## Register und Loxone-Logik

Siehe `loxone_dev/REGISTER_LOXONE.csv` (0-basierte Adressen, Unit 1, keine offizielle importierbare Loxone-Vorlage). Der Miniserver ist Modbus-TCP-Client. Die offizielle Loxone-Dokumentation erklärt die gerätespezifische I/O-Konfiguration: https://www.loxone.com/dede/kb/kommunikation-mit-modbus-tcp/

- Lesen: FC03/FC04, z.B. Status 0/1, tatsächliche Zählerleistung 13, RFID-Ereignis 30–37. RFID-Information für Clients im direkt angeschlossenen Ethernet-Subnetz lesbar. Für das Ereignis beide UINT16-Wörter separat nutzen (High zuerst), damit kein Vorzeichen- oder Rundungsproblem bei 32-Bit-Datentypen entsteht.
- Schreiben: FC06 oder FC16. 100 = Strom (0,1 A); 101 und 102 = Ereignis High/Low; 103 = Freigabe 0/1; 104 = Lebenszeichen/Commit (UINT16); 110 = Phasenanforderung 1/3 (UINT16); 111 = bestätigte Phasenanforderung (R).
- **Manuell:** Bei FC06 erst 110,100,101,102,103 schreiben, anschließend 104 mit neuem Wert. Bei FC16 zuerst 110 separat, dann ab 100 alle fünf Worte gemeinsam. Nach Timeout/Boot/Linkwechsel oder neuem Kartenereignis müssen alle fünf Eingaben erneut vor dem Commit gesetzt werden. Die Phasenanforderung muss auch beim ersten Start explizit gesetzt sein. Im normalen Betrieb etwa alle 2 s erneuern. Der Wert von 104 muss dabei wechseln (z.B. aufwärtszählend, Überlauf nach 65535). Doppelter Wert verlängert die Lease nicht.
- **Leistungsmodus:** FC06/FC16 (ein Wort) an 112, dann 101,102,103 und zuletzt 104. Alternativ 112 und anschließend FC16 ab 101 mit vier Wörtern. Keine 100 oder 110 in diesem Modus schreiben. Auch nach Ablauf/Boot/Linkwechsel alle Sollwerte neu bereitstellen. 112=0 reduziert die Leistung sofort; aktive Wattvorgabe 113, aktiver Modus 114 (0 A, 1 W, 2 keine frische Lease). Die 10-s-Lease ist in beiden Modi Pflicht.
- Ohne OCPP: erst bei neuem gültigem Karten-Ereignis 30/31, UID und Gültigkeit lesen, UID in Loxone prüfen. Nur bestätigten, aktuellen Ereigniswert nach 101/102 kopieren und 103=1 setzen. Alte Ereigniswerte niemals automatisch auf neue UID übernehmen.
- Mit OCPP: 101=0 und 102=0; 103=1 als zusätzliche Leistungsfreigabe, solange externe Laststeuerung erlaubt. OCPP selbst autorisiert.
- 100=0 oder 103=0 reduziert die Lease sofort auf 0. Eine geänderte Phasenanforderung 110 sperrt die alte Ladefreigabe bis zum neuen Commit. Werte 105–109 sowie 111 sind Lease-Status, kein Nachweis geschlossener/geöffneter Kontakte. Register 7 zeigt die lokale Phasenauswahl, ebenfalls keine Schützrückmeldung.
- Jeder IPv4-Client im direkt angeschlossenen Ethernet-Subnetz kann lesen und grundsätzlich auch schreiben. Ein Host erhält bei der ersten erfolgreichen Schreiboperation eine 10-s-Steuerlease, die nur ein gültiger Commit verlängert. Andere Hosts erhalten währenddessen Modbus-Ausnahme 6 (busy), damit deren Teilbefehle nicht gemischt werden. Nach Ablauf kann jeder lokale Host mit vollständig neu bereitgestellten Befehlen übernehmen; Register 104 lesen und einen anderen Sequenzwert senden. Kein Passwort und keine kryptografische Modbus-Authentifizierung: Jeder lokale Host kann auch RFID-Ereignisse lesen und bestätigen. Nur im vertrauenswürdigen, abgegrenzten LAN ohne Portforwarding betreiben. Ein Proxy/NAT, der Anfragen mit lokaler IP weiterleitet, wird vom Subnetzfilter nicht erkannt.

## Voraussetzungen vor jeder Inbetriebnahme

Die tatsächliche Gerätekonfiguration muss zum Konzept passen und unabhängig geprüft werden: Standalone (kein LoadBalancing), Normalmodus, Fixed Cable, Eastron EV-Meter mit korrekter Adresse und Richtung, RFID=Lox/OCPP (6), zur realen Hardware passendes Profil (C2=AUTO bei 1/3-Umschaltung), RCM aktiv, passende Strom- und Temperaturgrenzen. Keine CP-Duty-Overrides. Nicht ungeprüft Schutzkonfigurationen ändern. Keine automatischen Hardwareänderungen im Build.

Die komplette Kompilierung, Flash/RAM-Messung, Start-/Stopp-/Phasenwechsel-Sequenz, tatsächliche elektrisch sichere Kontaktorbetätigung, RCM- und andere Schutzfunktionen, Zählerverlust, RFID- und OCPP-Betrieb, Reboot, Netzwerkausfall, Heartbeat und Wiederanlauf müssen vor Einsatz an einer geeigneten, abgesicherten Testumgebung durch eine qualifizierte Person geprüft werden. Der Quellcode und die PC-Tests stellen keine Freigabe zum Laden im echten Betrieb dar.

## Nachweise / Speicher

`loxone_dev/TEST_RESULTS_WALLBOX.txt`: Protokoll-, Lease-, Regelungs- und Gate-Tests auf dem PC sowie Syntaxprüfung des Mongoose-Adapters mit ESP32-Stubs. Der PC-Testbericht ist getrennt vom ESP32-Buildbericht; keine Hardware-Laufzeitmessungen. Original-Release v3.11.4: 1.516.240 B in Slot 1.769.472 B (247,3 KiB Reserve). Die Messwerte für die LAN-Variante werden im GitHub-Actions-Buildlog sowie in BUILD_INFO.txt dokumentiert. Laufzeit-Heap und Hardwareverhalten bleiben ungemessen.

Die vorherigen README-Dateien und Testberichte dokumentieren ältere Testprofile. Diese Datei und REGISTER_LOXONE.csv sind für das neue Profil maßgeblich.
