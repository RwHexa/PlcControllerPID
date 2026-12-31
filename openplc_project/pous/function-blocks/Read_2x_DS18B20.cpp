FUNCTION_BLOCK Read_2x_DS18B20
  VAR_INPUT
    PIN : INT;
  END_VAR
  VAR_OUTPUT
    TEMP1 : REAL;
    TEMP2 : REAL;
    COUNT : INT;
  END_VAR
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
    // Einmalige Initialisierung beim ersten Zyklus mit dem übergebenen PIN
    if (!initialized && PIN > 0) {
        oneWire = new OneWire(PIN);
        sensors = new DallasTemperature(oneWire);
        sensors->begin();
        sensors->setResolution(12); // 0.0625 °C Auflösung
        sensors->setWaitForConversion(false); // Wichtig: SPS-Zyklus nicht blockieren!
        sensors->requestTemperatures();
        lastRequest = millis();
        initialized = true;
    }

    // Alle 1000 ms Werte abholen und neue Messung starten
    if (initialized && (millis() - lastRequest >= 1000)) {
        COUNT = sensors->getDeviceCount();
        
        if (COUNT >= 1) {
            TEMP1 = sensors->getTempCByIndex(0);
        } else {
            TEMP1 = -127.0f;
        }

        if (COUNT >= 2) {
            TEMP2 = sensors->getTempCByIndex(1);
        } else {
            TEMP2 = -127.0f;
        }

        sensors->requestTemperatures();
        lastRequest = millis();
    }
}

END_FUNCTION_BLOCK