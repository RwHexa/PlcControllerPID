<p align="center">
  <img src="assets/logorw96.png" alt="Projekt Logo" width="120" />
</p>

<h1 align="center">Raumtemperaturregelung mit ESP32 &amp; OpenPLC 4.3.2</h1>

<p align="center">
  <img src="https://img.shields.io/badge/Hardware-ESP32%20WROOM-blue?logo=espressif" alt="Hardware ESP32 WROOM">
  <img src="https://img.shields.io/badge/PLC-OpenPLC%20Editor%204.3.2-green" alt="OpenPLC 4.3.2">
  <img src="https://img.shields.io/badge/Language-IEC%2061131--3%20(LD%20%2F%20C%2B%2B)-orange" alt="IEC 61131-3">
  <img src="https://img.shields.io/badge/Sensors-2x%20DS18B20%20(1--Wire)-lightgrey" alt="DS18B20">
</p>

<p align="center">
  Automatische Raumtemperaturregelung über die Drehzahl eines Lüfters (Frequenzumrichter 0–10 V) auf Basis eines <strong>ESP32 WROOM</strong> mit <strong>OpenPLC 4.3.2</strong> im Kontaktplan (KOP / LD) und einem benutzerdefinierten C/C++-Funktionsbaustein für zwei DS18B20-Temperatursensoren.
</p>

---

## Inhaltsverzeichnis
- [Projektübersicht](#projektübersicht)
- [Systemarchitektur &amp; Schaltplan](#systemarchitektur--schaltplan)
- [Hardware &amp; Pin-Belegung](#hardware--pin-belegung)
- [Software-Aufbau (OpenPLC 4.3.2)](#software-aufbau-openplc-432)
  - [1. C/C++-Baustein: `Read_2x_DS18B20`](#1-cc-baustein-read_2x_ds18b20)
  - [2. Hauptprogramm `MAIN` im Kontaktplan (KOP)](#2-hauptprogramm-main-im-kontaktplan-kop)
- [Inbetriebnahme &amp; Kalibrierung](#inbetriebnahme--kalibrierung)
- [Empfohlene Repository-Struktur](#empfohlene-repository-struktur)

---

## Projektübersicht

* **Istwert-Erfassung:** Zwei digitale Temperatursensoren vom Typ **DS18B20** erfassen die Raumtemperatur an zwei verschiedenen Standorten über einen gemeinsamen 1-Wire-Bus. Im SPS-Programm wird daraus der Mittelwert gebildet.
* **PI-Regelung (OpenPLC-4.3.2-spezifische PID-Implementierung):** Der integrierte Baustein `PID` vergleicht die gemittelte Raumtemperatur (`PV`) mit dem Sollwert (`SP = 22.0 °C`).
  * Da die OpenPLC-Bausteinquelle `pid.st` mit `ERROR := PV - SP` (Istwert minus Sollwert) rechnet, ist `ERROR` bei zu warmem Raum bereits positiv – daher wird ein **positives `KP = 5.0`** verwendet.
  * Da der interne `INTEGRAL`-Baustein die Zykluszeit in **Millisekunden** aufsummiert (`TIME_TO_MS(CYCLE)`), wird `TR` ebenfalls in Millisekunden angegeben (**`TR = 600000.0`** entspricht 600 s = 10 min für die träge Raumluft).
  * Im Handbetrieb (`AUTO = FALSE`) gibt der Baustein `KP * X0` aus – für 20 % Mindestdrehzahl wird daher **`X0 = 4.0`** (`20.0 / 5.0`) gesetzt.
* **Motorschutz &amp; 0–10 V Ansteuerung:** Das Reglerausgangssignal wird per `LIMIT` auf **20 % bis 100 %** begrenzt (Schutz des Lüftermotors vor Überhitzung bei zu geringer Drehzahl) und über den Ausgang `%QW0` (GPIO 25) als 16-Bit-PWM-Signal (`0–65535`) an ein **PWM-zu-0-10V-Konvertermodul** für den Frequenzumrichter (FU) ausgegeben.

---

## Systemarchitektur &amp; Schaltplan

```text
                           +---------------------------+
                           |     ESP32 WROOM DevKit    |
                           |                           |
    +----------------------| 3.3V                  GND |----------------------+
    |                      |                           |                      |
    |   +---+              |                           |                      |
    +---|4k7|----+---------| GPIO 4 (1-Wire Bus)       |                      |
    |   +---+    |         |                           |                      |
    |  Pull-Up   |         |                   GPIO 25 |----+                 |
    |            |         |                   (%QW0)  |    |                 |
    |            |         +---------------------------+    |                 |
    |            |                                          |                 |
    |            +--------------------+                     |                 |
    |            |                    |                     v                 |
    |     +------+------+      +------+------+     +-----------------+        |
    |     |  DS18B20 #1 |      |  DS18B20 #2 |     | PWM -> 0-10V    |        |
    |     | (Standort 1)|      | (Standort 2)|     | Konvertermodul  |        |
    |     +-------------+      +-------------+     +-----------------+        |
    |      |     |     |        |     |     |       |   |       |   |         |
    +------+     |     |  +-----+     |     |       |   |       |   |         |
   (VCC)  (DQ)  (GND)  | (VCC) (DQ)  (GND)  |     PWM  GND     VOUT GND       |
           |      |    |        |      |    |       |   |       |   |         |
           +------|----|--------+      |    |       |   |       |   |         |
                  |    |               |    |       |   |       |   |         |
   (3.3V) --------+----|---------------+    |       |   |       |   |         |
   (GND)  -------------+--------------------+-------+---+       |   |         |
                                                                |   |         |
               +------------------------------------------------+   |         |
               |  0 - 10 V Analogsignal (geglättete Gleichspannung) |         |
               |                                                    |         |
               v                                                    v         |
    +-------------------------------------------------------------------+     |
    | AI1 (0-10V Sollwert)                                    GND / ACM |     |
    |                                                                   |     |
    |                        FREQUENZUMRICHTER (FU)                     |     |
    |                                                                   |     |
    | DI1 (Start/FWD) <---- [Relais / Freigabeschalter] <---- +24V (FU) |     |
    +-------------------------------------------------------------------+     |
               |                      |                      |                |
               U                      V                      W                |
               |                      |                      |                |
               +----------------------+----------------------+                |
                                      |                                       |
                               ( Lüftermotor )                                |
                                                                              |
   Hinweis: Das PWM-zu-0-10V-Modul benötigt eine eigene 12V- oder 24V-DC-Versorgung!
```

---

## Hardware &amp; Pin-Belegung

### Komponentenliste
* **Mikrocontroller:** ESP32 WROOM DevKit
* **Temperatursensoren:** 2× DS18B20 (1-Wire, wasserdichte Ausführung oder TO-92)
* **Widerstand:** 1× 4,7 kΩ Pull-up (bei Kabellängen > 5 m: 2,2 kΩ)
* **Signalwandler:** PWM-zu-0-10V-Konvertermodul (mit **3,3-V-Logikpegel-Jumper** und **Optokoppler**)
* **Aktor:** Frequenzumrichter (0–10 V Analogeingang) + Lüftermotor

### Verdrahtungstabelle

| Baugruppe | Pin / Klemme | Verbunden mit | Hinweis / Spezifikation |
| :--- | :--- | :--- | :--- |
| **ESP32 WROOM** | `3.3V` | VCC von DS18B20 #1 &amp; #2 + Pull-Up | **Niemals** 5 V an die DS18B20 anlegen (max. 3,3 V am ESP32-GPIO)! |
| **ESP32 WROOM** | `GND` | GND von DS18B20 #1 &amp; #2 + PWM-Modul (In) | Gemeinsames Bezugspotenzial für Sensorik und Logik |
| **ESP32 WROOM** | `GPIO 4` | DQ (Daten) von DS18B20 #1 &amp; #2 | 4,7 kΩ Pull-up nach `3.3V`; Pin im OpenPLC-I/O-Mapping **frei lassen** |
| **ESP32 WROOM** | `GPIO 25` (`%QW0`) | `PWM` / `DIN+` am 0–10V-Wandler | **3,3 V PWM-Signal** (0–65535); Jumper am Wandler auf `3.3V` setzen |
| **PWM-0-10V-Modul** | `VCC` / `GND` (Power) | Externes 12 V oder 24 V DC Netzteil | Versorgung zur Erzeugung der 10 V (z. B. aus 24 V Hilfsspannung des FU) |
| **PWM-0-10V-Modul** | `VOUT` / `GND` (Out) | `AI1` / `ACM` am Frequenzumrichter | Echte 0–10 V DC; geschirmtes Kabel verwenden |
| **Frequenzumrichter** | `DI1` / `FWD` | `+24V` (FU) über Freigabe | Startfreigabe für den Umrichterbetrieb |

---

## Software-Aufbau (OpenPLC 4.3.2)

### Voraussetzungen
* **OpenPLC Editor 4.3.2** mit Target **`ESP32 WROOM`**
* Installierte Arduino-Bibliotheken (über Arduino IDE Library Manager):
  * `OneWire` (`>= 2.3.8`)
  * `DallasTemperature` (`>= 4.0.5`)
* **Task-Konfiguration:** `Resources -> Task0` auf zyklisch **`T#500ms`** eingestellt.

---

### 1. C/C++-Baustein: `Read_2x_DS18B20`
Liest beide Sensoren asynchron (`setWaitForConversion(false)`) aus, sodass der SPS-Zyklus nicht durch die 750 ms Wandlungszeit der 12-Bit-Temperaturmessung blockiert wird.

**Schnittstelle:**
* **Input:** `PIN` (`INT`) – GPIO-Pin am ESP32 (`4`)
* **Outputs:** `TEMP1` (`REAL`), `TEMP2` (`REAL`), `COUNT` (`INT`)

```cpp
#include <OneWire.h>
#include <DallasTemperature.h>

OneWire* oneWire = nullptr;
DallasTemperature* sensors = nullptr;
unsigned long lastRequest = 0;
bool initialized = false;

void setup() {
    TEMP1 = -127.0f;
    TEMP2 = -127.0f;
    COUNT = 0;
    initialized = false;
}

void loop() {
    if (!initialized && PIN > 0) {
        oneWire = new OneWire(PIN);
        sensors = new DallasTemperature(oneWire);
        sensors->begin();
        sensors->setResolution(12);
        sensors->setWaitForConversion(false);
        sensors->requestTemperatures();
        lastRequest = millis();
        initialized = true;
    }

    if (initialized && (millis() - lastRequest >= 1000)) {
        COUNT = sensors->getDeviceCount();
        TEMP1 = (COUNT >= 1) ? sensors->getTempCByIndex(0) : -127.0f;
        TEMP2 = (COUNT >= 2) ? sensors->getTempCByIndex(1) : -127.0f;
        sensors->requestTemperatures();
        lastRequest = millis();
    }
}
```

---

### 2. Hauptprogramm `MAIN` im Kontaktplan (KOP)

> **Hinweise zu OpenPLC 4.3.2 (KOP):**
> * Zwischen Bausteinen werden lokale Zwischenvariablen (`rTemp1`, `rTempMittel`, `rPID_OUT` usw.) verwendet.
> * Beim Baustein `LIMIT` muss in den Eigenschaften **Execution Control** aktiviert werden, damit `EN`/`ENO` sowie alle Eingänge (`MN`, `IN`, `MX`) verfügbar sind.
> * Beim Kompilieren muss als Ziel-Board **`ESP32 WROOM`** ausgewählt sein (nicht *OpenPLC Simulator*).

**Signalfluss (von links nach rechts über `EN` -> `ENO`):**
1. **`READ_2X_DS18B20`:** Liest `rTemp1`, `rTemp2` und `iSensorCount` von `PIN = 4`.
2. **`ADD` &amp; `DIV`:** Addiert `rTemp1 + rTemp2` zu `rTempSumme` und teilt durch `rTeiler` (`2.0`) $
ightarrow$ `rTempMittel`.
3. **`PID0`:** Regelt `PV := rTempMittel` auf `SP := 22.0` (`KP := 5.0`, `TR := 600000.0` [ms], `TD := 0.0`, `X0 := 4.0`, `CYCLE := T#500ms`) $
ightarrow$ `rPID_OUT`.
4. **`LIMIT`:** Begrenzt `rPID_OUT` zwischen `rMinDrehzahl` (`20.0`) und `rMaxDrehzahl` (`100.0`) $
ightarrow$ `rFU_Prozent`.
5. **`MUL` &amp; `TO_UINT`:** Multipliziert `rFU_Prozent` mit `rFaktor_PWM` (`655.35`) und wandelt das Ergebnis in `wFU_Sollwert` (`%QW0`) um.

---

## Inbetriebnahme &amp; Kalibrierung

1. **Upload auf den ESP32:**
   * ESP32 WROOM per USB-Datenkabel anschließen und unter *Device Configuration -> Communication Port* den COM-Port auswählen.
   * Im Upload-Dialog *Compile only mode* deaktivieren und flashen (bei `Connecting...` ggf. kurz die `BOOT`-Taste drücken).
2. **Kalibrierung des PWM-zu-0-10V-Wandlers (ohne Motorfreigabe):**
   * Jumper auf dem Wandlermodul auf **3,3 V** setzen.
   * Im Live-Debugger (Brillen-Symbol) Handbetrieb aktivieren (`InpSPS1 = FALSE`) und `X0 = 20.0` setzen (`XOUT = KP * X0 = 5.0 * 20.0 = 100.0 %`). Am Spindeltrimmer des Wandlers drehen, bis am Ausgang exakt **10,00 V DC** anliegen.
   * Danach Automatikbetrieb wieder aktivieren (`InpSPS1 = TRUE`) und `X0 = 4.0` einstellen (`5.0 * 4.0 = 20.0 %` Handwert; bei 20 % Minimum müssen nun **2,00 V DC** anliegen).
3. **Regler-Feintuning:**
   * **Drehzahl schwingt:** `KP_Wert` verkleinern (z. B. `3.0`, dann `X0 = 20.0 / 3.0 = 6.67` für 20 % Handbetrieb) oder `TR_Wert` vergrößern (z. B. `900000.0` = 900 s).
   * **Regler reagiert zu träge:** `KP_Wert` vergrößern (z. B. `8.0`, dann `X0 = 20.0 / 8.0 = 2.5`) oder `TR_Wert` verkleinern (z. B. `400000.0` = 400 s).

---

## Empfohlene Repository-Struktur

```text
├── assets/
│   ├── logo.png                  # Projekt-Logo (oben eingebunden)
│   └── screenshots/              # Screenshots aus OpenPLC (KOP & Pin Mapping)
├── docs/
│   ├── Raumtemperaturregelung_ESP32_OpenPLC-v4.pdf
│   └── Abhandlung_PID_Baustein_OpenPLC-v2.pdf
├── openplc_project/              # OpenPLC 4.3.2 Projektdateien
└── README.md                     # Diese Datei
```
