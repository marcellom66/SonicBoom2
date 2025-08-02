#include <Arduino.h>
#include "../core/config.h"
#include "../hardware/gpio_manager.h" 
#include "../hardware/mcp4161_manager.h"

// --- OGGETTI MANAGER ---
// Costruisce il manager fornendo i pin CS come richiesto dal costruttore
MCP4161Manager mcp(PIN_CS1, PIN_CS2);

// --- CONFIGURAZIONE ---
const int ADC_PIN = PIN_ADC_SUPERCAP; // Usa il pin definito in config.h
const int NUM_SAMPLES = 100;

const float calibration_points[] = {8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0, 15.0, 16.0, 17.0, 18.0, 19.0, 20.0};
const int num_points = sizeof(calibration_points) / sizeof(calibration_points[0]);

int adc_readings[num_points];
float multimeter_readings[num_points];
int current_point_index = 0;

String readSerialString() {
    // Pulisce il buffer seriale dai caratteri residui
    while(Serial.available()) {
        Serial.read();
    }
    
    String content = "";
    char character;
    bool hasContent = false;
    
    while(true) {
        if(Serial.available()) {
            character = Serial.read();
            if(character == '\n' || character == '\r') {
                if(hasContent) {
                    // Pulisce eventuali altri caratteri di fine riga
                    while(Serial.available() && (Serial.peek() == '\n' || Serial.peek() == '\r')) {
                        Serial.read();
                    }
                    return content;
                }
                // Se non c'è contenuto, continua ad aspettare
                continue;
            }
            if(character != ' ' || hasContent) { // Ignora spazi iniziali
                content.concat(character);
                hasContent = true;
            }
        }
    }
}

void perform_linear_regression(float& slope, float& intercept) {
    float sum_x = 0, sum_y = 0, sum_xy = 0, sum_x2 = 0;
    int n = current_point_index;

    for (int i = 0; i < n; i++) {
        sum_x += adc_readings[i];
        sum_y += multimeter_readings[i];
        sum_xy += adc_readings[i] * multimeter_readings[i];
        sum_x2 += adc_readings[i] * adc_readings[i];
    }

    if ((n * sum_x2 - sum_x * sum_x) == 0) {
        slope = 0;
        intercept = 0;
        Serial.println("ERRORE: Divisione per zero durante la regressione.");
        return;
    }

    slope = (n * sum_xy - sum_x * sum_y) / (n * sum_x2 - sum_x * sum_x);
    intercept = (sum_y - slope * sum_x) / n;
}

void setup() {
    Serial.begin(115200);
    while (!Serial) { delay(10); }

    Serial.println("\n\n--- Strumento di Calibrazione Attiva ADC (v2.0) ---");
    Serial.println("Inizializzazione dei sistemi...");

    // Inizializza i pin GPIO tramite la funzione corretta
    initializeGPIO();
    Serial.println("GPIO inizializzati.");

    // Disattiva tutte le sorgenti di alimentazione per la misura
    setPowerSource(0); // 0 = NESSUNA SORGENTE
    Serial.println("Sorgenti di alimentazione (batteria/solare) disattivate.");

    // Inizializza il potenziometro digitale (MCP4161)
    // La funzione begin() si occupa anche dell'abilitazione del DCDC se il pin e' fornito
    mcp.begin(8.0f, PIN_ON_DC);
    Serial.println("MCP4161 (Potenziometro Digitale) inizializzato e DCDC abilitato.");
    
    Serial.println("--------------------------------------------------");
    Serial.println("Setup completato. Inizio procedura di calibrazione.");
    Serial.println("--------------------------------------------------\n");
    delay(1000);
}

void loop() {
    if (current_point_index < num_points) {
        float target_voltage = calibration_points[current_point_index];
        
        Serial.print("Step ");
        Serial.print(current_point_index + 1);
        Serial.print("/");
        Serial.print(num_points);
        Serial.print(": Impostazione DCDC a circa ");
        Serial.print(target_voltage, 1);
        Serial.println("V...");

        // Imposta la tensione tramite il potenziometro
        mcp.setOutputVoltageByFormula(target_voltage);
        
        Serial.println("Attendi 2 secondi per la stabilizzazione...");
        delay(2000);

        long adc_sum = 0;
        for (int i = 0; i < NUM_SAMPLES; i++) {
            adc_sum += analogRead(ADC_PIN);
            delay(2);
        }
        int adc_avg = adc_sum / NUM_SAMPLES;
        adc_readings[current_point_index] = adc_avg;

        Serial.print("Lettura ADC grezza media: ");
        Serial.println(adc_avg);

        Serial.print("Inserisci il valore esatto letto sul multimetro (es. 12.15) e premi INVIO: ");
        String multi_str = readSerialString();
        float multi_val = multi_str.toFloat();
        multimeter_readings[current_point_index] = multi_val;

        Serial.print("Valore registrato: ");
        Serial.print(multi_val, 4);
        Serial.println("V\n--------------------------------------------------\n");

        current_point_index++;
        
    } else {
        Serial.println("\n--- Calibrazione completata! ---");
        
        // Disattiva il DCDC per sicurezza
        disableDCDC();
        Serial.println("Convertitore DC-DC disattivato per sicurezza.");

        Serial.println("\nDati raccolti:");
        Serial.println("ADC Raw -> Multimeter (V)");
        for (int i = 0; i < num_points; ++i) {
            Serial.print(adc_readings[i]);
            Serial.print(" -> ");
            Serial.println(multimeter_readings[i], 4);
        }

        float slope, intercept;
        perform_linear_regression(slope, intercept);

        Serial.println("\n--- Risultati della Calibrazione ---");
        Serial.println("La formula di calibrazione e': V_reale = (Lettura_ADC * Pendenza) + Intercetta");
        Serial.println("\nSostituisci i seguenti valori nel tuo codice:");
        Serial.print("const float ADC_SLOPE = ");
        Serial.print(slope, 8);
        Serial.println("f;");
        Serial.print("const float ADC_INTERCEPT = ");
        Serial.print(intercept, 8);
        Serial.println("f;");

        Serial.println("\nIl programma di calibrazione e' terminato. Riavvia l'ESP per usare il firmware principale.");
        
        while(true) {
            delay(1000);
        }
    }
} 