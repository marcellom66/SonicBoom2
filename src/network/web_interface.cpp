/**
 * web_interface.cpp
 * Implementazione dell'interfaccia web unificata
 */

#include "web_interface.h"
#include "../core/debug_config.h"       // Sistema debug condizionale
#include "storage_manager.h"
#include "../storage/storage_manager.h"
#include "wifi_manager.h"
#include "old_manager.h"
#include "ota_manager.h"
#include "../hardware/adc_manager.h"
#include "../hardware/temp_sensor.h"
#include "../hardware/gpio_manager.h"
#include "../storage/history_manager.h"
#include "../core/sensor_cache.h"
#include "../core/config.h"  // Per CONFIG_PASSWORD
#include "../supercap_charger_integration.h"  // Aggiunto per accesso al caricatore
#include "../utils/debug_utils.h"  // Per WEB_DEBUG_INFO
#include <WiFi.h>
#include <functional>
#include <ArduinoJson.h>

// Flag per debug condizionale (disabilitato per performance)
#define WEB_DEBUG_ENABLED 0

// Server web
WebServer webServer(80);
DNSServer dnsServer;

String lastMessage = "";  // Messaggio da mostrare nella pagina
bool lastMessageIsError = false;  // Tipo di messaggio

// Dichiarazioni di funzioni esterne definite in storage_manager.cpp
extern String getGroupName();
extern bool isDefaultGroup();

// Dichiarazione di una variabile esterna
extern TempSensor tempSensor;

// Dichiarazioni anticipate delle funzioni
String buildDashboardHTML();
String buildDebugInfoHTML();

// Dichiarazioni delle funzioni esterne da main.cpp per la calibrazione
extern bool isAutoCalibrationEnabled();
extern bool setAutoCalibration(bool enable);
extern float getTargetVoltage();
extern bool setTargetVoltage(float voltage);

// Variabile per tracciare lo stato di accensione del sistema
bool systemPowerState = false;

// Forward declarations per funzioni di power management che sono definite in gpio_manager.cpp
extern void setPowerSource(uint8_t source);
extern bool isDCDCEnabled();
extern bool isBatteryEnabled();
extern bool isSolarEnabled();

// Funzione per impostare lo stato di accensione
void setSystemPower(bool powerOn) {
    systemPowerState = powerOn;
    DEBUG_PRINT("Sistema ");
    DEBUG_PRINTLN(powerOn ? "ACCESO" : "SPENTO");
    // Qui puoi aggiungere la logica per attivare/disattivare effettivamente il sistema
}

// Funzione per ottenere lo stato di accensione
bool getSystemPowerState() {
    return systemPowerState;
}

// Funzione di mapping da stringa a codice sorgente
uint8_t sourceStringToCode(const String& source) {
    if (source == "batteria") return 1;
    if (source == "solare") return 2;
    if (source == "rete" || source == "dcdc") return 3;
    return 0; // Nessuna
}

// Stili CSS
const char* styles = R"rawliteral(
:root {
    /* Tema scuro predefinito */
    --primary-color: #60a5fa;
    --secondary-color: #3b82f6;
    --accent-color: #f59e0b;
    --success-color: #22c55e;
    --warning-color: #eab308;
    --error-color: #ef4444;
    --text-color: #f8fafc;
    --text-secondary: #cbd5e1;
    --bg-color: #0f172a;
    --card-bg: #1e293b;
    --card-border: rgba(255,255,255,0.1);
    --shadow: 0 4px 6px -1px rgba(0,0,0,0.3);
}

body {
    font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
    margin: 0;
    padding: 0;
    background-color: var(--bg-color);
    color: var(--text-color);
    line-height: 1.5;
    -webkit-text-size-adjust: 100%;
}

.container {
    width: 100%;
    max-width: 1200px;
    margin: 0 auto;
    padding: 10px;
    box-sizing: border-box;
}

.header {
    padding: 15px 0;
    background-color: var(--card-bg);
    border-radius: 12px;
    margin-bottom: 20px;
}

.header-content {
    display: flex;
    justify-content: space-between;
    align-items: center;
    flex-wrap: wrap;
    gap: 10px;
    padding: 0 15px;
}

.logo {
    display: flex;
    flex-direction: column;
    gap: 5px;
}

.logo h1 {
    font-size: clamp(1.5rem, 4vw, 2rem);
    margin: 0;
    color: var(--primary-color);
}

.tagline {
    font-size: clamp(0.8rem, 3vw, 1rem);
    color: var(--text-secondary);
}

.card {
    background-color: var(--card-bg);
    border-radius: 12px;
    padding: 15px;
    margin-bottom: 20px;
    box-shadow: var(--shadow);
    border: 1px solid var(--card-border);
}

.card-title {
    font-size: clamp(1.2rem, 3vw, 1.5rem);
    margin: 0 0 15px 0;
    color: var(--primary-color);
}

.readings-grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(250px, 1fr));
    gap: 1rem;
}

.reading-item {
    background-color: var(--card-bg);
    border: 1px solid var(--card-border);
    border-radius: 12px;
    padding: 1rem;
    display: flex;
    flex-direction: column;
    align-items: center;
    text-align: center;
    transition: transform 0.2s ease;
}

.reading-item:hover {
    transform: translateY(-2px);
    background-color: rgba(255,255,255,0.05);
}

.reading-icon {
    font-size: 1.5rem;
    color: var(--primary-color);
    margin-bottom: 0.5rem;
}

.reading-label {
    color: var(--text-secondary);
    font-size: 0.875rem;
    margin-bottom: 0.25rem;
}

.reading-value {
    font-size: 1.5rem;
    font-weight: bold;
    color: var(--text-color);
    margin-bottom: 1rem;
}

.value-changed {
    animation: pulse 0.3s ease-in-out;
    color: var(--accent-color);
}

@keyframes pulse {
    0% { transform: scale(1); }
    50% { transform: scale(1.1); }
    100% { transform: scale(1); }
}

.button-group {
    display: flex;
    flex-wrap: wrap;
    gap: 8px;
}

.btn {
    padding: 10px 15px;
    border-radius: 6px;
    border: 1px solid var(--card-border);
    background-color: var(--card-bg);
    color: var(--text-color);
    font-size: 0.9rem;
    cursor: pointer;
    transition: all 0.2s ease;
    flex: 1;
    min-width: 80px;
    display: flex;
    align-items: center;
    justify-content: center;
    gap: 5px;
}

.btn:hover {
    background-color: rgba(255,255,255,0.1);
}

.btn.active {
    background-color: var(--primary-color);
    color: white;
}

.btn-success {
    background-color: var(--success-color);
    color: white;
}

.btn-danger {
    background-color: var(--error-color);
    color: white;
}

.btn-warning {
    background-color: var(--warning-color);
    color: black;
}

.control-group {
    margin-bottom: 30px;
    position: relative;
    padding: 10px;
    background: rgba(255,255,255,0.05);
    border-radius: 12px;
}

.control-group label {
    display: block;
    margin-bottom: 20px;
    color: var(--text-color);
    font-size: 1rem;
    font-weight: 500;
}

.control-group .range-labels {
    display: flex;
    justify-content: space-between;
    margin-top: 10px;
    color: var(--text-secondary);
    font-size: 0.9rem;
    padding: 0 12px;
}

.control-group .range-value {
    position: absolute;
    top: 10px;
    right: 10px;
    background-color: var(--primary-color);
    color: var(--text-color);
    padding: 4px 12px;
    border-radius: 20px;
    font-size: 0.9rem;
    font-weight: 500;
    box-shadow: 0 2px 5px rgba(0,0,0,0.2);
}

.control-group::before {
    content: '';
    position: absolute;
    left: 12px;
    right: 12px;
    height: 2px;
    background: var(--card-border);
    bottom: -1px;
    border-radius: 2px;
}

.status-indicator {
    display: inline-flex;
    align-items: center;
    gap: 5px;
    padding: 5px 10px;
    border-radius: 20px;
    background-color: rgba(255,255,255,0.1);
    font-size: 0.9rem;
}

.status-ok {
    background-color: rgba(34,197,94,0.2);
    color: var(--success-color);
}

.footer {
    text-align: center;
    padding: 20px 0;
    color: var(--text-secondary);
    font-size: 0.9rem;
}

/* Responsive design */
@media (max-width: 768px) {
    .container {
        padding: 10px;
    }
    
    .readings-grid {
        grid-template-columns: repeat(auto-fit, minmax(200px, 1fr));
    }
    
    .btn {
        padding: 8px 12px;
        font-size: 0.8rem;
    }
}

@media (max-width: 480px) {
    .header-content {
        flex-direction: column;
        text-align: center;
    }
    
    .readings-grid {
        grid-template-columns: 1fr;
    }
    
    .button-group {
        flex-direction: column;
    }
    
    .btn {
        width: 100%;
    }
}

input[type="range"] {
    -webkit-appearance: none;
    width: 100%;
    height: 10px;
    border-radius: 20px;
    background: linear-gradient(to right, var(--primary-color) 0%, var(--primary-color) 50%, var(--card-bg) 50%, var(--card-bg) 100%);
    outline: none;
    margin: 15px 0;
    position: relative;
    cursor: pointer;
    box-shadow: inset 0 1px 3px rgba(0,0,0,0.4);
}

input[type="range"]::-webkit-slider-thumb {
    -webkit-appearance: none;
    width: 24px;
    height: 24px;
    background: var(--text-color);
    border: 2px solid var(--primary-color);
    border-radius: 50%;
    cursor: pointer;
    box-shadow: 0 0 10px rgba(0,0,0,0.3);
    transition: all 0.2s ease;
    position: relative;
    z-index: 2;
}

input[type="range"]::-webkit-slider-thumb:hover {
    transform: scale(1.1);
    background: var(--primary-color);
    border-color: var(--text-color);
}

input[type="range"]::-webkit-slider-thumb:active {
    transform: scale(0.95);
}

/* === STILI PER GRAFICI STORICI === */

.charts-section {
    margin-bottom: 20px;
}

.charts-container {
    background-color: var(--card-bg);
    border-radius: 12px;
    padding: 20px;
    border: 1px solid var(--card-border);
}

.chart-controls {
    display: flex;
    flex-wrap: wrap;
    gap: 15px;
    align-items: center;
    margin-bottom: 20px;
    padding: 15px;
    background: rgba(255,255,255,0.05);
    border-radius: 8px;
}

.chart-controls .control-group {
    display: flex;
    align-items: center;
    gap: 8px;
    margin: 0;
    padding: 0;
    background: none;
}

.chart-controls label {
    color: var(--text-color);
    font-size: 0.9rem;
    margin: 0;
    white-space: nowrap;
}

.chart-select {
    background-color: var(--card-bg);
    color: var(--text-color);
    border: 1px solid var(--card-border);
    border-radius: 6px;
    padding: 8px 12px;
    font-size: 0.9rem;
    min-width: 120px;
}

.chart-select:focus {
    outline: none;
    border-color: var(--primary-color);
    box-shadow: 0 0 0 2px rgba(96, 165, 250, 0.2);
}

.charts-grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(400px, 1fr));
    gap: 20px;
    margin-top: 20px;
}

.chart-item {
    background: rgba(255,255,255,0.03);
    border-radius: 8px;
    padding: 15px;
    border: 1px solid rgba(255,255,255,0.1);
}

.chart-item h3 {
    margin: 0 0 15px 0;
    color: var(--primary-color);
    font-size: 1.1rem;
    text-align: center;
}

.chart-canvas {
    width: 100% !important;
    height: 250px !important;
    background: rgba(255,255,255,0.02);
    border-radius: 6px;
}

/* === STILI PER GRAFICI INDIVIDUALI SOTTO OGNI SENSORE === */

.reading-item {
    background-color: var(--card-bg);
    border: 1px solid var(--card-border);
    border-radius: 12px;
    padding: 1rem;
    display: flex;
    flex-direction: column;
    align-items: center;
    text-align: center;
    transition: transform 0.2s ease;
}

.reading-item:hover {
    transform: translateY(-2px);
    background-color: rgba(255,255,255,0.05);
}

.reading-icon {
    font-size: 1.5rem;
    color: var(--primary-color);
    margin-bottom: 0.5rem;
}

.reading-label {
    color: var(--text-secondary);
    font-size: 0.875rem;
    margin-bottom: 0.25rem;
}

.reading-value {
    font-size: 1.5rem;
    font-weight: bold;
    color: var(--text-color);
    margin-bottom: 1rem;
}

.mini-chart {
    width: 100%;
    height: 120px;
    background: rgba(255,255,255,0.02);
    border-radius: 6px;
    border: 1px solid rgba(255,255,255,0.1);
}

/* Layout specifico per tensioni/corrente (4 colonne) */
.voltage-current-grid {
    display: grid;
    grid-template-columns: repeat(4, 1fr);
    gap: 1rem;
    margin-bottom: 2rem;
}

/* Layout specifico per temperature (3 colonne) */
.temperature-grid {
    display: grid;
    grid-template-columns: repeat(3, 1fr);
    gap: 1rem;
}

/* Layout specifico per capacità supercap (1 colonna centrata) */
.capacitance-grid {
    display: grid;
    grid-template-columns: 1fr;
    gap: 1rem;
    max-width: 300px;
    margin: 0 auto;
}

/* Responsive per grafici */
@media (max-width: 1200px) {
    .voltage-current-grid {
        grid-template-columns: repeat(2, 1fr);
    }
    
    .temperature-grid {
        grid-template-columns: repeat(2, 1fr);
    }
}

@media (max-width: 768px) {
    .voltage-current-grid,
    .temperature-grid {
        grid-template-columns: 1fr;
    }
    
    .chart-controls {
        flex-direction: column;
        align-items: stretch;
    }

    .chart-controls .control-group {
        justify-content: space-between;
    }
    
    .mini-chart {
        height: 100px;
    }
}

/* === FINE STILI GRAFICI === */

)rawliteral";

// Script JavaScript per l'aggiornamento automatico dei dati e animazioni
const char* script = R"rawliteral(
// === VARIABILI GLOBALI PER GRAFICI CLIENT-SIDE ===
let chartData = {
    battery: [],
    current: [],
    solar: [],
    supercap: [],
    temp1: [],
    temp2: [],
    temp3: []
};

// Funzione per disegnare un grafico semplice su canvas
function drawSimpleChart(canvasId, data, color, unit) {
    const canvas = document.getElementById(canvasId);
    if (!canvas) return;
    
    const ctx = canvas.getContext('2d');
    const width = canvas.width;
    const height = canvas.height;
    
    // Pulisci canvas
    ctx.clearRect(0, 0, width, height);
    
    if (data.length === 0) {
        // Mostra messaggio "Nessun dato" solo se non ci sono proprio dati
        ctx.fillStyle = '#cbd5e1';
        ctx.font = '12px Arial';
        ctx.textAlign = 'center';
        ctx.fillText('Nessun dato', width/2, height/2);
        return;
    }
    
    // Disegna griglia di sfondo sempre
    ctx.strokeStyle = 'rgba(255,255,255,0.1)';
    ctx.lineWidth = 1;
    for (let i = 1; i < 4; i++) {
        const y = (height / 4) * i;
        ctx.beginPath();
        ctx.moveTo(0, y);
        ctx.lineTo(width, y);
        ctx.stroke();
    }
    
    if (data.length === 1) {
        // Se c'è un solo punto, disegnalo al centro
        const value = data[0].y;
        const centerX = width / 2;
        const centerY = height / 2;
        
        // Disegna il punto
        ctx.fillStyle = color;
        ctx.beginPath();
        ctx.arc(centerX, centerY, 4, 0, 2 * Math.PI);
        ctx.fill();
        
        // Mostra il valore
        ctx.fillStyle = color;
        ctx.font = 'bold 10px Arial';
        ctx.textAlign = 'center';
        ctx.fillText(value.toFixed(1) + unit, centerX, centerY - 10);
        
        // Mostra messaggio "Raccolta dati..."
        ctx.fillStyle = 'rgba(255,255,255,0.6)';
        ctx.font = '10px Arial';
        ctx.fillText('Raccolta dati...', centerX, height - 10);
        return;
    }
    
    // Per 2 o più punti, disegna il grafico normale
    // Trova min e max per scalare con margini intelligenti
    const values = data.map(point => point.y);
    let minVal = Math.min(...values);
    let maxVal = Math.max(...values);
    
    // Calcola range e aggiungi margini
    let range = maxVal - minVal;
    
    // Se il range è troppo piccolo, espandilo
    if (range < 0.5) {
        const center = (minVal + maxVal) / 2;
        const expandedRange = Math.max(0.5, range * 2);
        minVal = center - expandedRange / 2;
        maxVal = center + expandedRange / 2;
        range = expandedRange;
    } else {
        // Aggiungi margini del 10% sopra e sotto
        const margin = range * 0.1;
        minVal -= margin;
        maxVal += margin;
        range = maxVal - minVal;
    }
    
    // Assicurati che il minimo non vada sotto zero per tensioni/correnti
    if (unit === 'V' || unit === 'A') {
        minVal = Math.max(0, minVal);
        range = maxVal - minVal;
    }
    
    // Disegna linea del grafico
    ctx.strokeStyle = color;
    ctx.lineWidth = 2;
    ctx.beginPath();
    
    for (let i = 0; i < data.length; i++) {
        const x = (width / (data.length - 1)) * i;
        const y = height - ((data[i].y - minVal) / range) * height;
        
        if (i === 0) {
            ctx.moveTo(x, y);
        } else {
            ctx.lineTo(x, y);
        }
    }
    ctx.stroke();
    
    // Riempi area sotto la linea
    ctx.fillStyle = color.replace('rgb', 'rgba').replace(')', ', 0.1)');
    ctx.lineTo(width, height);
    ctx.lineTo(0, height);
    ctx.closePath();
    ctx.fill();
    
    // === ETICHETTE ASSE Y ===
    ctx.fillStyle = 'rgba(255,255,255,0.8)';
    ctx.font = '10px Arial';
    
    // Valore massimo (in alto a sinistra)
    ctx.textAlign = 'left';
    ctx.fillText(maxVal.toFixed(1) + unit, 2, 12);
    
    // Valore minimo (in basso a sinistra)
    ctx.fillText(minVal.toFixed(1) + unit, 2, height - 2);
    
    // Valore medio (al centro a sinistra)
    const midVal = (minVal + maxVal) / 2;
    ctx.fillText(midVal.toFixed(1) + unit, 2, height / 2 + 4);
    
    // === ULTIMO VALORE E INFO ===
    if (data.length > 0) {
        const lastValue = data[data.length - 1].y;
        
        // Ultimo valore (in alto a destra)
        ctx.fillStyle = color;
        ctx.font = 'bold 11px Arial';
        ctx.textAlign = 'right';
        ctx.fillText(lastValue.toFixed(1) + unit, width - 2, 13);
        
        // Numero di punti (in basso a destra)
        ctx.fillStyle = 'rgba(255,255,255,0.6)';
        ctx.font = '8px Arial';
        ctx.fillText(`${data.length}pt`, width - 2, height - 2);
    }
}

// Inizializza i grafici semplificati
function initializeCharts() {
    console.log('[CHARTS] Inizializzazione grafici semplificati...');
    
    // Carica dati esistenti da localStorage se disponibili
    loadChartDataFromStorage();
    
    // Imposta dimensioni canvas
    const canvases = ['batteryChart', 'currentChart', 'solarChart', 'supercapChart', 'temp1Chart', 'temp2Chart', 'temp3Chart'];
    canvases.forEach(id => {
        const canvas = document.getElementById(id);
        if (canvas) {
            canvas.width = canvas.offsetWidth;
            canvas.height = canvas.offsetHeight;
        }
    });
    
    // Disegna grafici iniziali
    updateAllCharts();
    
    console.log('[CHARTS] Grafici semplificati inizializzati');
}

// Aggiorna tutti i grafici
function updateAllCharts() {
    drawSimpleChart('batteryChart', chartData.battery, '#22c55e', 'V');
    drawSimpleChart('currentChart', chartData.current, '#f59e0b', 'A');
    drawSimpleChart('solarChart', chartData.solar, '#eab308', 'V');
    drawSimpleChart('supercapChart', chartData.supercap, '#8b5cf6', 'V');
    drawSimpleChart('temp1Chart', chartData.temp1, '#ef4444', '°C');
    drawSimpleChart('temp2Chart', chartData.temp2, '#3b82f6', '°C');
    drawSimpleChart('temp3Chart', chartData.temp3, '#10b981', '°C');
}

// Funzione per aggiornare i valori dei sensori
async function updateSensorValues() {
    try {
        const response = await fetch('/api/sensors');
        if (!response.ok) {
            throw new Error('Errore nel recupero dei dati dei sensori');
        }
        const data = await response.json();

        console.log('Dati ricevuti:', data); // Debug
        console.log('ADC validi:', data.adc ? 'SI' : 'NO', data.adc);
        console.log('Temperature valide:', data.temperatures ? 'SI' : 'NO', data.temperatures);

        // Aggiorna i valori ADC - usa gli ID corretti
        if (data.adc && Array.isArray(data.adc)) {
            // Mappa gli indici ADC agli ID effettivi degli elementi HTML
            const adcElementIds = [
                'battery-voltage',   // Canale 0: Batteria
                'current',           // Canale 1: Corrente
                'solar-voltage',     // Canale 2: Pannello solare
                'supercap-voltage'   // Canale 3: Supercondensatori
                // Canale 4: Chiave rimosso
            ];
            
            for (let i = 0; i < Math.min(data.adc.length, 4); i++) {
                const elementId = adcElementIds[i];
                if (!elementId) continue;
                
                const valueElement = document.getElementById(elementId);
                if (valueElement && data.adc[i] !== undefined && !isNaN(data.adc[i])) {
                    const oldValue = parseFloat(valueElement.textContent) || 0;
                    const newValue = data.adc[i];
                    
                    // Aggiungi classe per animazione se il valore è cambiato
                    if (Math.abs(oldValue - newValue) > 0.1) {
                        valueElement.classList.add('value-changed');
                        setTimeout(() => {
                            valueElement.classList.remove('value-changed');
                        }, 300);
                    }
                    
                    // Formatta i valori con le unità di misura appropriate
                    if (i === 1) { // Canale corrente
                        valueElement.textContent = `${newValue.toFixed(1)} A`;
            } else {
                        valueElement.textContent = `${newValue.toFixed(1)} V`;
                    }
                }
            }
        }

        // Aggiorna temperature - CORREZIONE ID: temp1, temp2, temp3 (non temp0, temp1, temp2)
        if (data.temperatures && Array.isArray(data.temperatures)) {
            const tempElementIds = ['temp1', 'temp2', 'temp3']; // CORRETTI: ID reali nell'HTML
            
            for (let i = 0; i < Math.min(data.temperatures.length, 3); i++) {
                const valueElement = document.getElementById(tempElementIds[i]);
                if (valueElement) {
                    const temp = data.temperatures[i];
                    if (temp !== undefined && !isNaN(temp)) {
                        const oldValue = parseFloat(valueElement.textContent) || 0;
                        if (Math.abs(oldValue - temp) > 0.5) {
                            valueElement.classList.add('value-changed');
                            setTimeout(() => {
                                valueElement.classList.remove('value-changed');
                            }, 300);
                        }
                        valueElement.textContent = `${temp.toFixed(1)} °C`;
                    } else {
                        valueElement.textContent = '--';
                    }
                }
            }
        }

        // === AGGIORNA CAPACITÀ CALCOLATA ===
        if (data.capacitance !== undefined && data.capacitance !== null) {
            const capacitanceElement = document.getElementById('capacitance');
            if (capacitanceElement) {
                const oldValue = parseFloat(capacitanceElement.textContent) || 0;
                const newValue = data.capacitance;
                
                // Aggiungi animazione se valore cambiato significativamente
                if (Math.abs(oldValue - newValue) > 100) {
                    capacitanceElement.classList.add('value-changed');
                    setTimeout(() => {
                        capacitanceElement.classList.remove('value-changed');
                    }, 300);
                }
                
                // Formatta il valore (arrotonda a numero intero con separatore migliaia)
                const formattedCapacitance = newValue.toLocaleString('it-IT', {
                    maximumFractionDigits: 0,
                    minimumFractionDigits: 0
                });
                capacitanceElement.textContent = formattedCapacitance + ' F';
            }
        } else {
            // Nessun dato disponibile
            const capacitanceElement = document.getElementById('capacitance');
            if (capacitanceElement) {
                capacitanceElement.textContent = '-- F';
            }
        }

        // === AGGIUNTA: DATI CARICATORE SUPERCAP ===
        // Richiedi anche i dati del caricatore supercap
        try {
            const chargerResponse = await fetch('/api/charger/status');
            if (chargerResponse.ok) {
                const chargerData = await chargerResponse.json();
                console.log('Dati caricatore ricevuti:', chargerData);
                
                // Aggiorna stato caricatore se gli elementi esistono
                updateChargerStatus(chargerData);
            }
        } catch (chargerError) {
            console.warn('Dati caricatore non disponibili:', chargerError);
        }

        // Aggiorna timestamp
        const now = new Date();
        const timeString = now.toLocaleTimeString('it-IT');
        const timestampElement = document.getElementById('last-update-time') || document.getElementById('last-update');
        if (timestampElement) {
            timestampElement.textContent = timeString;
        }

        // === ALIMENTA GRAFICI CLIENT-SIDE ===
        // Prepara dati per i grafici storici
        const chartSensorData = {
            battery_voltage: data.adc && data.adc[0] !== undefined && !isNaN(data.adc[0]) ? data.adc[0] : undefined,
            current: data.adc && data.adc[1] !== undefined && !isNaN(data.adc[1]) ? data.adc[1] : undefined,
            solar_voltage: data.adc && data.adc[2] !== undefined && !isNaN(data.adc[2]) ? data.adc[2] : undefined,
            supercap_voltage: data.adc && data.adc[3] !== undefined && !isNaN(data.adc[3]) ? data.adc[3] : undefined,
            temperatures: data.temperatures || []
        };
        
        // Aggiungi dati ai grafici se la funzione esiste
        if (typeof addDataToCharts === 'function') {
            addDataToCharts(chartSensorData);
        }

    } catch (error) {
        console.error('Errore nell\'aggiornamento dei valori:', error);
        
        // Mostra un indicatore di errore nell'interfaccia
        const timestampElement = document.getElementById('last-update-time');
        if (timestampElement) {
            timestampElement.textContent = 'ERRORE API - ' + new Date().toLocaleTimeString('it-IT');
            timestampElement.style.color = '#ff4444';
        }
        
        // Reset colore dopo 3 secondi
        setTimeout(() => {
            if (timestampElement) {
                timestampElement.style.color = '';
            }
        }, 3000);
    }
}

// Funzione per impostare la sorgente attiva visualmente nei pulsanti
// === FUNZIONE GESTIONE STATO CARICATORE ===
function updateChargerStatus(chargerData) {
    // Cerca gli elementi del caricatore nella pagina
    const statusEl = document.getElementById('charger-status');
    const mainTextEl = document.getElementById('charger-main-text');
    const detailsEl = document.getElementById('charger-details');
    const progressEl = document.getElementById('charger-progress');
    const progressFillEl = document.getElementById('progress-fill');
    const progressVoltageEl = document.getElementById('progress-voltage');
    const progressTargetEl = document.getElementById('progress-target');
    
    // Se gli elementi non esistono, esce silenziosamente (per compatibilità)
    if (!statusEl || !mainTextEl || !detailsEl) {
        console.log('[CHARGER] Elementi UI caricatore non trovati - skip aggiornamento');
        return;
    }
    
    if (!chargerData.enabled) {
        statusEl.className = 'charger-status error';
        mainTextEl.textContent = '❌ Sistema di ricarica non disponibile';
        detailsEl.textContent = chargerData.error || 'Errore sconosciuto';
        if (progressEl) progressEl.style.display = 'none';
        return;
    }
    
    // Stato normale
    const state = chargerData.state || 'Sconosciuto';
    const voltage = chargerData.supercap_voltage || 0;
    const targetVoltage = chargerData.target_voltage || 14.5;
    const current = chargerData.charge_current || 0;
    
    // Calcola progresso
    const progress = Math.min((voltage / targetVoltage) * 100, 100);
    
    // Aggiorna classe CSS based su stato
    if (state.toLowerCase().includes('charg') || current > 0.1) {
        statusEl.className = 'charger-status charging';
        mainTextEl.textContent = '⚡ Carica in corso';
        detailsEl.textContent = `${state} - ${current.toFixed(1)}A`;
    } else if (state.toLowerCase().includes('maint')) {
        statusEl.className = 'charger-status standby';
        mainTextEl.textContent = '💤 Mantenimento';
        detailsEl.textContent = `${state} - Attesa naturale`;
    } else {
        statusEl.className = 'charger-status standby';
        mainTextEl.textContent = '🔄 ' + state;
        detailsEl.textContent = chargerData.details || 'Sistema pronto';
    }
    
    // Mostra barra progresso se esistono gli elementi
    if (progressEl && progressFillEl && progressVoltageEl && progressTargetEl) {
        progressEl.style.display = 'flex';
        progressVoltageEl.textContent = voltage.toFixed(1) + 'V';
        progressTargetEl.textContent = targetVoltage.toFixed(1) + 'V';
        progressFillEl.style.width = progress.toFixed(1) + '%';
    }
}

function setActiveSource(source) {
    // Funzione rimossa - non necessaria nel sistema automatico
    console.log(`[INFO] Sistema automatico - sorgente gestita automaticamente: ${source}`);
}

// Unified event listener for DOMContentLoaded
document.addEventListener('DOMContentLoaded', function() {
    console.log("[DEBUG] DOMContentLoaded attivato");
    
    // === PROTEZIONE CONTRO INTERFERENZE ESTERNE ===
    // Previene che script di terze parti modifichino la nostra pagina
    if (typeof window.sonicBoomProtected === 'undefined') {
        window.sonicBoomProtected = true;
        
        // Proteggi eventi globali critici
        const originalAddEventListener = Element.prototype.addEventListener;
        Element.prototype.addEventListener = function(type, listener, options) {
            // Permetti solo ai nostri script di aggiungere listener critici
            if ((type === 'click' || type === 'change') && 
                this.id && 
                (this.id.includes('sensor') || this.id.includes('chart'))) {
                console.log('[SONICBOOM] Protezione: Listener autorizzato per', this.id);
            }
            return originalAddEventListener.call(this, type, listener, options);
        };
    }
    
    // *** RIMOSSA CHIAMATA IMMEDIATA PER EVITARE SOVRACCARICO ***
    // updateSensorValues(); // Rimossa per evitare richieste immediate
    
    // === AGGIORNAMENTO OGNI SECONDO PER VALORI IN TEMPO REALE ===
    console.log("[DEBUG] Impostazione aggiornamento ogni 1 secondo");
    setInterval(updateSensorValues, 1000); // 1 secondo per aggiornamenti reali
    
    // Prima chiamata dopo 1 secondo per dare tempo alla pagina di caricarsi
    setTimeout(updateSensorValues, 1000);
    
    // === INIZIALIZZAZIONE GRAFICI CLIENT-SIDE ===
    // Inizializza grafici semplificati
    console.log('[CHARTS] Inizializzo grafici semplificati...');
    initializeCharts();
    setupChartControls();
    
    // === CONFIGURAZIONE SUPERCAP RIMOSSA ===
    // La configurazione dei valori massimi e minimi del supercap
    // è ora gestita tramite display e tasti fisici
    
    // Aggiungi stile per notifiche
    const style = document.createElement('style');
    style.textContent = `
        .notification {
            position: fixed;
            bottom: 20px;
            right: 20px;
            background-color: var(--success-color);
            color: white;
            padding: 10px 20px;
            border-radius: 5px;
            box-shadow: 0 2px 10px rgba(0,0,0,0.2);
            z-index: 1000;
            animation: fadeIn 0.3s, fadeOut 0.3s 2.7s;
        }
        @keyframes fadeIn {
            from { opacity: 0; transform: translateY(20px); }
            to { opacity: 1; transform: translateY(0); }
        }
        @keyframes fadeOut {
            from { opacity: 1; transform: translateY(0); }
            to { opacity: 0; transform: translateY(20px); }
        }
    `;
    document.head.appendChild(style);
});

// === FUNZIONI PER GRAFICI STORICI ===

// Variabili globali per i grafici
let chartUpdateInterval;

// Aggiunge nuovi dati ai grafici individuali (chiamata da updateSensorValues)
function addDataToCharts(sensorData) {
    const now = new Date();
    const timeWindow = parseInt(document.getElementById('time-window')?.value || 30) * 60 * 1000; // minuti in ms
    
    // Aggiungi nuovi punti dati
    if (sensorData.battery_voltage !== undefined) {
        chartData.battery.push({ x: now, y: sensorData.battery_voltage });
    }
    
    if (sensorData.current !== undefined) {
        chartData.current.push({ x: now, y: sensorData.current });
    }
    
    if (sensorData.solar_voltage !== undefined) {
        chartData.solar.push({ x: now, y: sensorData.solar_voltage });
    }
    
    if (sensorData.supercap_voltage !== undefined) {
        chartData.supercap.push({ x: now, y: sensorData.supercap_voltage });
    }
    
    if (sensorData.temperatures && Array.isArray(sensorData.temperatures)) {
        if (sensorData.temperatures[0] !== undefined && !isNaN(sensorData.temperatures[0])) {
            chartData.temp1.push({ x: now, y: sensorData.temperatures[0] });
        }
        if (sensorData.temperatures[1] !== undefined && !isNaN(sensorData.temperatures[1])) {
            chartData.temp2.push({ x: now, y: sensorData.temperatures[1] });
        }
        if (sensorData.temperatures[2] !== undefined && !isNaN(sensorData.temperatures[2])) {
            chartData.temp3.push({ x: now, y: sensorData.temperatures[2] });
        }
    }
    
    // Rimuovi dati vecchi (fuori dalla finestra temporale)
    const cutoffTime = now.getTime() - timeWindow;
    chartData.battery = chartData.battery.filter(point => point.x.getTime() > cutoffTime);
    chartData.current = chartData.current.filter(point => point.x.getTime() > cutoffTime);
    chartData.solar = chartData.solar.filter(point => point.x.getTime() > cutoffTime);
    chartData.supercap = chartData.supercap.filter(point => point.x.getTime() > cutoffTime);
    chartData.temp1 = chartData.temp1.filter(point => point.x.getTime() > cutoffTime);
    chartData.temp2 = chartData.temp2.filter(point => point.x.getTime() > cutoffTime);
    chartData.temp3 = chartData.temp3.filter(point => point.x.getTime() > cutoffTime);
    
    // Aggiorna tutti i grafici
    updateAllCharts();
    
    // Salva dati in localStorage ogni 10 punti per non sovraccaricare
    if (chartData.battery.length % 10 === 0) {
        saveChartDataToStorage();
    }
}

// Salva dati grafici in localStorage
function saveChartDataToStorage() {
    try {
        const dataToSave = {
            battery: chartData.battery.slice(-100), // Mantieni solo ultimi 100 punti
            current: chartData.current.slice(-100),
            solar: chartData.solar.slice(-100),
            supercap: chartData.supercap.slice(-100),
            temp1: chartData.temp1.slice(-100),
            temp2: chartData.temp2.slice(-100),
            temp3: chartData.temp3.slice(-100),
            timestamp: Date.now()
        };
        localStorage.setItem('sonicboom_chart_data', JSON.stringify(dataToSave));
    } catch (error) {
        console.warn('[CHARTS] Errore salvataggio localStorage:', error);
    }
}

// Carica dati grafici da localStorage
function loadChartDataFromStorage() {
    try {
        const saved = localStorage.getItem('sonicboom_chart_data');
        if (saved) {
            const data = JSON.parse(saved);
            // Verifica che i dati non siano troppo vecchi (max 2 ore)
            if (Date.now() - data.timestamp < 2 * 60 * 60 * 1000) {
                // Converte stringhe date in oggetti Date
                chartData.battery = data.battery ? data.battery.map(p => ({ x: new Date(p.x), y: p.y })) : [];
                chartData.current = data.current ? data.current.map(p => ({ x: new Date(p.x), y: p.y })) : [];
                chartData.solar = data.solar ? data.solar.map(p => ({ x: new Date(p.x), y: p.y })) : [];
                chartData.supercap = data.supercap ? data.supercap.map(p => ({ x: new Date(p.x), y: p.y })) : [];
                chartData.temp1 = data.temp1 ? data.temp1.map(p => ({ x: new Date(p.x), y: p.y })) : [];
                chartData.temp2 = data.temp2 ? data.temp2.map(p => ({ x: new Date(p.x), y: p.y })) : [];
                chartData.temp3 = data.temp3 ? data.temp3.map(p => ({ x: new Date(p.x), y: p.y })) : [];
                console.log('[CHARTS] Dati caricati da localStorage:', chartData.battery.length, 'punti');
            }
        }
    } catch (error) {
        console.warn('[CHARTS] Errore caricamento localStorage:', error);
    }
}

// Pulisce tutti i dati storici
function clearChartHistory() {
    chartData.battery = [];
    chartData.current = [];
    chartData.solar = [];
    chartData.supercap = [];
    chartData.temp1 = [];
    chartData.temp2 = [];
    chartData.temp3 = [];
    
    // Aggiorna grafici
    updateAllCharts();
    
    // Pulisci localStorage
    localStorage.removeItem('sonicboom_chart_data');
    console.log('[CHARTS] Cronologia grafici pulita');
}

// Esporta dati in formato CSV
function exportChartData() {
    let csv = 'Timestamp,Battery(V),Current(A),Solar(V),Supercap(V),Temp1(°C),Temp2(°C),Temp3(°C)\n';
    
    // Trova il timestamp più recente tra tutti i dataset
    const allTimes = new Set();
    chartData.battery.forEach(p => allTimes.add(p.x.getTime()));
    chartData.current.forEach(p => allTimes.add(p.x.getTime()));
    chartData.solar.forEach(p => allTimes.add(p.x.getTime()));
    chartData.supercap.forEach(p => allTimes.add(p.x.getTime()));
    chartData.temp1.forEach(p => allTimes.add(p.x.getTime()));
    chartData.temp2.forEach(p => allTimes.add(p.x.getTime()));
    chartData.temp3.forEach(p => allTimes.add(p.x.getTime()));
    
    const sortedTimes = Array.from(allTimes).sort();
    
    sortedTimes.forEach(time => {
        const timestamp = new Date(time).toISOString();
        const battery = chartData.battery.find(p => p.x.getTime() === time)?.y || '';
        const current = chartData.current.find(p => p.x.getTime() === time)?.y || '';
        const solar = chartData.solar.find(p => p.x.getTime() === time)?.y || '';
        const supercap = chartData.supercap.find(p => p.x.getTime() === time)?.y || '';
        const temp1 = chartData.temp1.find(p => p.x.getTime() === time)?.y || '';
        const temp2 = chartData.temp2.find(p => p.x.getTime() === time)?.y || '';
        const temp3 = chartData.temp3.find(p => p.x.getTime() === time)?.y || '';
        
        csv += `${timestamp},${battery},${current},${solar},${supercap},${temp1},${temp2},${temp3}\n`;
    });
    
    // Download del file
    const blob = new Blob([csv], { type: 'text/csv' });
    const url = window.URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = `sonicboom_data_${new Date().toISOString().slice(0,19).replace(/:/g,'-')}.csv`;
    a.click();
    window.URL.revokeObjectURL(url);
    
    console.log('[CHARTS] Dati esportati in CSV');
}

// Filtra i dati esistenti in base alla finestra temporale corrente
function applyTimeWindowFilter() {
    const timeWindow = parseInt(document.getElementById('time-window')?.value || 30) * 60 * 1000; // minuti in ms
    const now = new Date();
    const cutoffTime = now.getTime() - timeWindow;
    
    // Filtra tutti i dataset
    chartData.battery = chartData.battery.filter(point => point.x.getTime() > cutoffTime);
    chartData.current = chartData.current.filter(point => point.x.getTime() > cutoffTime);
    chartData.solar = chartData.solar.filter(point => point.x.getTime() > cutoffTime);
    chartData.supercap = chartData.supercap.filter(point => point.x.getTime() > cutoffTime);
    chartData.temp1 = chartData.temp1.filter(point => point.x.getTime() > cutoffTime);
    chartData.temp2 = chartData.temp2.filter(point => point.x.getTime() > cutoffTime);
    chartData.temp3 = chartData.temp3.filter(point => point.x.getTime() > cutoffTime);
    
    // Aggiorna immediatamente tutti i grafici
    updateAllCharts();
    
    console.log('[CHARTS] Filtro finestra temporale applicato:', timeWindow/60000, 'minuti');
}

// Setup controlli grafici
function setupChartControls() {
    // Controllo finestra temporale
    const timeWindow = document.getElementById('time-window');
    if (timeWindow) {
        timeWindow.addEventListener('change', function() {
            console.log('[CHARTS] Finestra temporale cambiata:", this.value, 'minuti');
            // Applica immediatamente il filtro ai dati esistenti
            applyTimeWindowFilter();
        });
    }
    
    // Pulsante pulisci cronologia
    const clearBtn = document.getElementById('clear-history');
    if (clearBtn) {
        clearBtn.addEventListener('click', function() {
            if (confirm('Sei sicuro di voler cancellare tutta la cronologia dei grafici?')) {
                clearChartHistory();
            }
        });
    }
    
    // Pulsante esporta dati
    const exportBtn = document.getElementById('export-data');
    if (exportBtn) {
        exportBtn.addEventListener('click', exportChartData);
    }
    
    console.log('[CHARTS] Controlli grafici configurati');
}

// === FUNZIONI CONFIGURAZIONE SUPERCAP RIMOSSI ===
// La configurazione dei valori massimi e minimi del supercap
// è ora gestita tramite display LCD e tasti fisici
// Questo riduce significativamente la dimensione della pagina web
// e permette la configurazione anche senza connessione al telefono.
// === FINE FUNZIONI CONFIGURAZIONE SUPERCAP ===

// === PROTEZIONE CONFLITTI CUSTOM ELEMENTS ===
// Previene errori di ridefinizione di elementi personalizzati
if (typeof window.customElementsProtected === 'undefined') {
    window.customElementsProtected = true;
    
    // Override console.error per filtrare errori noti non critici
    const originalError = console.error;
    console.error = function(...args) {
        const message = args.join(' ');
        // Filtra errori di custom elements non critici
        if (message.includes('mce-autosize-textarea') || 
            message.includes('already been defined') ||
            message.includes('overlay_bundle')) {
            console.warn('[SONICBOOM] Errore non critico filtrato:', message);
            return;
        }
        originalError.apply(console, args);
    };
}

// === INDICATORE DI CARICAMENTO JAVASCRIPT COMPLETO ===
console.log('[SONICBOOM] JavaScript caricato completamente - versione 1.0.0');
window.sonicBoomJSLoaded = true;

// Verifica che tutte le funzioni principali siano disponibili
if (typeof updateSensorValues === 'function' && 
    typeof initializeCharts === 'function') {
    console.log('[SONICBOOM] Tutte le funzioni JavaScript sono disponibili');
    document.addEventListener('DOMContentLoaded', function() {
        // Mostra un indicatore di successo nel footer
        const footer = document.querySelector('.footer p');
        if (footer) {
            footer.innerHTML += ' | <span style="color: var(--success-color);">✅ JS OK</span>';
        }
    });
} else {
    console.error('[SONICBOOM] ERRORE: Alcune funzioni JavaScript mancano!');
    document.addEventListener('DOMContentLoaded', function() {
        // Mostra un indicatore di errore
        const footer = document.querySelector('.footer p');
        if (footer) {
            footer.innerHTML += ' | <span style="color: var(--error-color);">❌ JS ERROR</span>';
        }
    });
}

)rawliteral";

// Template HTML unificato
const char* unifiedPageTemplate = R"rawliteral(
<!DOCTYPE html>
<html lang="it">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <meta http-equiv="Content-Security-Policy" content="default-src 'self' 'unsafe-inline'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline';">
    <title>SonicBoom Control System</title>
    <style>
    %STYLES%
    </style>
    <script>
    %SCRIPT%
    </script>
    <!-- Grafici semplificati senza librerie esterne -->
</head>
<body>
    <div class="container">
        <!-- Header -->
        <header class="header">
            <div class="header-content">
                <div class="logo">
                    <h1>⚡ SonicBoom</h1>
                    <div class="tagline">Sistema di Accumulo Energia</div>
                </div>
                <div class="connection">
                    <span class="status-indicator %WIFI_STATUS_CLASS%">
                        📶 %WIFI_STATUS%
                    </span>
                </div>
            </div>
        </header>

        <!-- Main Content -->
        <main class="main-content">
            <!-- Dashboard con letture sensori -->
            <div class="dashboard">
                %DASHBOARD%
            </div>

            <!-- === SEZIONE GRAFICI STORICI CLIENT-SIDE === -->
            <section class="charts-section">
                <div class="card charts-container">
                    <h2 class="card-title">📊 Grafici Storici (Client-Side)</h2>
                    
                    <!-- Controlli grafici -->
                    <div class="chart-controls">
                        <div class="control-group">
                            <label for="time-window">Finestra Temporale:</label>
                            <select id="time-window" class="chart-select">
                                <option value="5">5 minuti</option>
                                <option value="15">15 minuti</option>
                                <option value="30" selected>30 minuti</option>
                                <option value="60">1 ora</option>
                                <option value="120">2 ore</option>
                            </select>
                        </div>
                        
                        <div class="control-group">
                            <label>
                                <input type="checkbox" id="auto-scroll" checked> Auto-scorrimento
                            </label>
                        </div>
                        
                        <button id="clear-history" class="btn btn-secondary">🗑️ Pulisci</button>
                        <button id="export-data" class="btn btn-info">💾 Esporta</button>
                    </div>
                </div>
            </section>

            <!-- Controlli operativi -->
            <section class="controls-section">
                <!-- Informazioni di debug -->
                %DEBUG_INFO%
                
                <!-- Aggiornamento firmware OTA -->
                <div class="card ota-update">
                    <h2 class="card-title">📤 Aggiornamento Firmware</h2>
                    <button id="ota-button" class="%OTA_BUTTON_CLASS%">
                        🔄 %OTA_BUTTON_TEXT%
                    </button>
                </div>
            </section>
        </main>

        <!-- Footer -->
        <footer class="footer">
            <p>SonicBoom Control System v1.0.0 &copy; 2023-2025</p>
        </footer>
    </div>
</body>
</html>
)rawliteral";

/**
 * Invia HTML in chunk per evitare problemi di buffer (versione migliorata)
 */
void sendHTMLInChunks(const String& html) {
    // *** OTTIMIZZAZIONE BUFFER: chunk molto piccoli per ESP32-C6 ***
    const size_t CHUNK_SIZE = 512; // Ridotto a 512 bytes per ESP32-C6 con memoria limitata
    size_t totalLength = html.length();
    size_t sent = 0;
    
    DEBUG_VERBOSE_PRINTLN("🌐 Invio HTML CHUNK INTELLIGENTE: " + String(totalLength) + " bytes totali in chunk da " + String(CHUNK_SIZE) + " bytes");
    
    // Invia header HTTP con gestione errori
    webServer.setContentLength(totalLength);
    webServer.send(200, "text/html", "");
    
    // *** INVIO CHUNK CON PROTEZIONI ANTI-OVERFLOW ***
    while (sent < totalLength) {
        size_t chunkSize = min(CHUNK_SIZE, totalLength - sent);
        
        // Verifica che il chunk non sia vuoto
        if (chunkSize == 0) {
            DEBUG_CRITICAL_PRINTLN("❌ ERRORE: Chunk vuoto a posizione " + String(sent));
            break;
        }
        
        String chunk = html.substring(sent, sent + chunkSize);
        
        // Verifica che il chunk sia stato creato correttamente
        if (chunk.length() == 0 && chunkSize > 0) {
            DEBUG_CRITICAL_PRINTLN("❌ ERRORE: Substring fallita a posizione " + String(sent) + ", dimensione " + String(chunkSize));
            break;
        }
        
        // *** INVIO CON GESTIONE ERRORI ***
        webServer.sendContent(chunk);
        sent += chunkSize;
        
        // *** PAUSA OTTIMIZZATA per ESP32-C6 ***
        delay(1); // Ridotto a 1ms per performance migliori
        
        // *** YIELD per permettere ad altre task WiFi di elaborare ***
        yield(); // Permette al sistema WiFi di gestire altri task
        
        #if WEB_DEBUG_ENABLED
        // Debug ogni 5 chunk (ridotto per meno spam)
        if ((sent / CHUNK_SIZE) % 5 == 0) {
            DEBUG_VERBOSE_PRINTLN("📡 Inviati " + String(sent) + "/" + String(totalLength) + " bytes (" + String((sent * 100) / totalLength) + "%)");
        }
        #endif
    }
    
    #if WEB_DEBUG_ENABLED
    DEBUG_PRINT("✅ HTML inviato completamente: " + String(sent) + " bytes in " + String((totalLength / CHUNK_SIZE) + 1) + " chunk con protezione buffer");
    #endif
}

/**
 * Invia HTML con chunk medi ottimizzati per ESP32-C6
 * Bilanciamento tra memoria e efficienza di rete
 */
void sendHTMLStreamprogressive() {
    DEBUG_VERBOSE_PRINTLN("🌐 HTML SINGOLO INVIO per ESP32-C6 (no chunking, evita troncature)");
    
    // COSTRUZIONE COMPLETA HTML SENZA CHUNKING
    String fullHTML = "<!DOCTYPE html><html><head><meta charset='UTF-8'>"
        "<meta name='viewport' content='width=device-width,initial-scale=1.0'>"
        "<title>🔋 SonicBoom Monitor</title>"
        "<style>"
        "body{font:14px Arial;background:#1a1a1a;color:#fff;margin:0;padding:10px}"
        ".container{max-width:900px;margin:0 auto}"
        ".header{text-align:center;margin-bottom:15px}.header h1{color:#4CAF50;margin:0}"
        ".status{text-align:center;margin:10px 0;padding:8px;background:#333;border-radius:5px}"
        ".connected{background:#2d5a2d}.warning{background:#b8860b}.disconnected{background:#5a2d2d}"
        ".lcd-status{background:#1a3a1a;border:2px solid #4CAF50;border-radius:8px;padding:12px;margin:10px 0;text-align:center}"
        ".lcd-line{font:16px monospace;margin:2px 0;color:#4CAF50}"
        ".grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:10px;margin:15px 0}"
        ".card{background:#333;padding:12px;border-radius:5px;border:1px solid #555}"
        ".card h3{margin:0 0 8px 0;color:#4CAF50;font-size:14px}"
        ".reading{display:flex;justify-content:space-between;margin:3px 0;padding:4px;background:#444;border-radius:3px;font-size:13px}"
        ".value{font-weight:bold;color:#4CAF50}"
        ".config{background:#2a2a2a;border:1px solid #555;border-radius:5px;padding:12px;margin:10px 0}"
        ".config h3{color:#4CAF50;margin:0 0 10px 0}"
        ".config input{width:60px;padding:3px;background:#444;border:1px solid #555;color:#fff;border-radius:3px}"
        ".config input[type='date']{width:130px;background:#444;border:1px solid #555;color:#fff}"
        ".config input[type='date']:disabled{color:#fff;background:#333}"
        ".config button{padding:6px 12px;background:#4CAF50;color:#222;border:none;border-radius:3px;cursor:pointer;margin:2px}"
        ".config button:hover{background:#45a049}"
        ".footer{text-align:center;margin-top:15px;font-size:11px;color:#888}"
        "@media(max-width:600px){"
        "body{font-size:13px;padding:5px}"
        ".container{padding:0 2px}"
        ".grid{grid-template-columns:1fr;gap:8px}"
        ".card{padding:8px}"
        ".card h3{font-size:13px}"
        ".reading{font-size:12px;padding:3px}"
        ".config{padding:8px}"
        ".config input{width:50px;padding:2px}"
        ".config input[type='date']{width:120px;background:#444;border:1px solid #555;color:#fff}"
        ".config input[type='date']:disabled{color:#fff;background:#333}"
        ".config button{padding:4px 8px;font-size:12px}"
        ".lcd-line{font-size:14px}"
        "}"
        "@media(max-width:480px){"
        "body{font-size:12px;padding:3px}"
        ".container{padding:0 1px}"
        ".grid{gap:6px}"
        ".card{padding:6px}"
        ".card h3{font-size:12px}"
        ".reading{font-size:11px;flex-direction:column;text-align:center}"
        ".config{padding:6px}"
        ".config input{width:45px}"
        ".config input[type='date']{width:110px;background:#444;border:1px solid #555;color:#fff}"
        ".config input[type='date']:disabled{color:#fff;background:#333}"
        ".config button{width:100%;margin:1px 0;font-size:11px}"
        ".header h1{font-size:18px}"
        ".lcd-line{font-size:12px}"
        "}"
        "@media(max-width:375px){"
        "body{font-size:11px;padding:2px}"
        ".grid{grid-template-columns:1fr;gap:4px}"
        ".card{padding:4px;margin:2px 0}"
        ".card h3{font-size:11px}"
        ".reading{font-size:10px}"
        ".config button{font-size:10px;padding:3px}"
        ".header h1{font-size:16px}"
        ".lcd-status{padding:6px}"
        ".lcd-line{font-size:11px}"
        "}"
        "</style></head>"
        "<body><div class='container'>"
        "<div class='header'><h1>🔋 SonicBoom <span style='font-size:0.6em;color:#888'>v" FIRMWARE_VERSION "</span></h1></div>"
        "<div id='connection-status' class='status disconnected'>⏳ Connessione...</div>"
        "<div class='lcd-status'>"
        "<div class='lcd-line' id='lcd-line1'>SonicBoom v1.0</div>"
        "<div class='lcd-line' id='lcd-line2'>Caricamento...</div>"
        "</div>"
        "<div class='grid'>"
        "<div class='card'><h3>⚡ Tensioni</h3>"
        "<div class='reading'><span>Batteria:</span><span id='battery-voltage' class='value'>--</span></div>"
        "<div class='reading'><span>Solare:</span><span id='solar-voltage' class='value'>--</span></div>"
        "<div class='reading'><span>SC:</span><span id='supercap-voltage' class='value'>--</span></div>"
        "</div>"
        "<div class='card'><h3>🔄 Sistema</h3>"
        "<div class='reading'><span>Corrente:</span><span id='current' class='value'>--</span></div>"
        "<div class='reading'><span>Stato:</span><span id='system-state' class='value'>--</span></div>"
        "<div class='reading'><span>Capacità:</span><span id='capacitance' class='value'>--</span></div>"
        "</div>"
        "<div class='card'><h3>🌡️ Temperature</h3>"
        "<div class='reading'><span>DCDC Temp:</span><span id='temp1' class='value'>--</span></div>"
        "<div class='reading'><span>Diode Temp:</span><span id='temp2' class='value'>--</span></div>"
        "<div class='reading'><span>Resistor Temp:</span><span id='temp3' class='value'>--</span></div>"
        "</div>"
        "</div>"
        "<div class='config'><h3>⚙️ Configurazione Rapida</h3>"
        "<label>Password: <input type='password' id='config-password' placeholder='Inserire password'> </label><br><br>"
        "<label>Data acquisto: <input type='date' id='purchase-date' placeholder='dd/mm/yyyy' disabled> </label><br>"
        "<label>VMin: <input type='number' id='min-v' step='0.1' min='10' max='18' disabled> V</label> "
        "<label>VMax: <input type='number' id='max-v' step='0.1' min='12' max='20' disabled> V</label> "
        "<label>Max I: <input type='number' id='max-i' step='0.1' min='1' max='20' disabled> A</label> "
        "<button onclick='saveConfig()' id='save-btn' disabled>💾 Salva</button>"
        "<button onclick='loadConfig()'>🔄 Ricarica</button>"
        "<div id='config-status' style='margin-top:5px;font-size:12px;'>🔒 Inserire password per modificare</div>"
        "</div>"
        "<div class='footer'>"
        "<div>🔌 <span id='conn-text'>Disconnesso</span> | Ultimo aggiornamento: <span id='last-update'>mai</span></div>"
        "</div></div>";
    
    // Aggiungo JavaScript completo
    fullHTML += "<script>"
        "let lastUpdate=0;let errorCount=0;let lastSuccessTime=Date.now();let chargerErrorCount=0;let lastChargerSuccessTime=Date.now();"
        "function updateData(){const timestamp=Date.now();"
        "fetch('/api/sensors?t='+timestamp).then(r=>r.json()).then(data=>{"
        "console.log('API Sensors data:',data);if(data.adc && Array.isArray(data.adc)){"
        "document.getElementById('battery-voltage').textContent=(data.adc[0]!==null&&data.adc[0]!==undefined)?data.adc[0].toFixed(1)+'V':'--';"
        "document.getElementById('solar-voltage').textContent=(data.adc[2]!==null&&data.adc[2]!==undefined)?data.adc[2].toFixed(1)+'V':'--';"
        "document.getElementById('supercap-voltage').textContent=(data.adc[3]!==null&&data.adc[3]!==undefined)?(data.adc[3]*1.0).toFixed(1)+'V':'--';"
        "document.getElementById('current').textContent=(data.adc[1]!==null&&data.adc[1]!==undefined)?data.adc[1].toFixed(1)+'A':'--';"
        "}else{console.warn('ADC data missing or invalid:',data.adc);}"
        "if(data.temperatures && Array.isArray(data.temperatures)){"
        "document.getElementById('temp1').textContent=(data.temperatures[0]!==null&&data.temperatures[0]!==undefined)?data.temperatures[0].toFixed(1)+'°C':'--';"
        "document.getElementById('temp2').textContent=(data.temperatures[1]!==null&&data.temperatures[1]!==undefined)?data.temperatures[1].toFixed(1)+'°C':'--';"
        "document.getElementById('temp3').textContent=(data.temperatures[2]!==null&&data.temperatures[2]!==undefined)?data.temperatures[2].toFixed(1)+'°C':'--';"
        "}else{console.warn('Temperature data missing:',data.temperatures);}"
        "const capacitanceEl=document.getElementById('capacitance');"
        "if(capacitanceEl){"
        "if(data.capacitance!==undefined && data.capacitance!==null){"
        "capacitanceEl.textContent=data.capacitance+' F';"
        "console.log('✅ Capacità aggiornata:',data.capacitance+'F');"
        "}else{"
        "capacitanceEl.textContent='-- F';"
        "console.log('⚠️ Capacità non disponibile:',data.capacitance);}"
        "}else{console.warn('⚠️ Elemento capacitance non trovato in questa pagina');}"
        "errorCount=0;lastSuccessTime=timestamp;document.getElementById('connection-status').className='status connected';"
        "document.getElementById('connection-status').textContent='✅ Connesso';document.getElementById('conn-text').textContent='Connesso';"
        "const now=new Date();document.getElementById('last-update').textContent=now.toLocaleTimeString();"
        "}).catch(err=>{console.error('API Sensors error:',err);errorCount++;"
        "const timeSinceSuccess=(timestamp-lastSuccessTime)/1000;if(timeSinceSuccess>180){"
        "document.getElementById('connection-status').className='status disconnected';"
        "document.getElementById('connection-status').textContent='❌ Connessione persa da '+Math.floor(timeSinceSuccess)+'s';"
        "document.getElementById('conn-text').textContent='Disconnesso';}else if(timeSinceSuccess>120){"
        "document.getElementById('connection-status').className='status warning';"
        "document.getElementById('connection-status').textContent='🔄 ESP32 occupato ('+errorCount+'/15)';"
        "document.getElementById('conn-text').textContent='Tentativo '+errorCount;}else if(timeSinceSuccess>60){"
        "document.getElementById('connection-status').className='status warning';"
        "document.getElementById('connection-status').textContent='⚠️ Sistema rallentato';"
        "document.getElementById('conn-text').textContent='Rallentamento';}else{"
        "document.getElementById('connection-status').className='status connected';"
        "document.getElementById('connection-status').textContent='⏳ Caricamento...';"
        "document.getElementById('conn-text').textContent='Caricamento';}});"
        "fetch('/api/charger/status?t='+timestamp).then(r=>r.json()).then(data=>{"
        "console.log('API Charger data:',data);"
        "const states={'Standby':'In Attesa','Ricarica DC':'Carica DC/DC','Ricarica DC progressiva':'Carica DC/DC','Manutenzione':'Completato','Mantenimento':'Completato','Errore':'ERRORE!','Sistema Disabilitato':'Chiave OFF','Pre-carica':'Precarica','Protezione Attiva':'Protezione'};"
        "let displayState;if(data.system_control_enabled && !data.system_enabled){displayState='Chiave OFF';}"
        "else if(data.battery_voltage <= 0.1 && data.state === 'Ricarica DC'){displayState='Chiave OFF';}"
        "else{displayState=states[data.state]||data.state||'Sconosciuto';}"
        "chargerErrorCount=0;lastChargerSuccessTime=timestamp;document.getElementById('system-state').textContent=displayState;"
        "document.getElementById('lcd-line1').textContent='SonicBoom - '+displayState;"
        "let secondLine='OUT:'+(data.supercap_voltage?(data.supercap_voltage*1.0).toFixed(2)+'V':'N/A');"
        "document.getElementById('lcd-line2').textContent=secondLine;"
        "}).catch(err=>{console.error('API Charger error:',err);chargerErrorCount++;"
        "const timeSinceChargerSuccess=(timestamp-lastChargerSuccessTime)/1000;if(timeSinceChargerSuccess>180){"
        "document.getElementById('system-state').textContent='Errore';document.getElementById('lcd-line1').textContent='SonicBoom - Errore';"
        "document.getElementById('lcd-line2').textContent='Connessione persa da '+Math.floor(timeSinceChargerSuccess)+'s';}else{"
        "console.log('Charger API: tentativo '+chargerErrorCount+', attendere...');}});}"
        "function loadConfig(){fetch('/api/config').then(r=>r.json()).then(data=>{"
        "document.getElementById('min-v').value=parseFloat((data.min_voltage||12.0).toFixed(1));"
        "document.getElementById('max-v').value=parseFloat((data.max_voltage||14.5).toFixed(1));"
        "document.getElementById('max-i').value=parseFloat((data.max_current||15.0).toFixed(1));"
        "document.getElementById('purchase-date').value=data.purchase_date||'';"
        "document.getElementById('config-status').textContent='✅ Configurazione caricata';"
        "}).catch(()=>document.getElementById('config-status').textContent='❌ Errore caricamento');}"
        "function checkPassword(){const password=document.getElementById('config-password').value;"
        "const isValid=password==='sonic2024';document.getElementById('min-v').disabled=!isValid;"
        "document.getElementById('max-v').disabled=!isValid;document.getElementById('max-i').disabled=!isValid;"
        "document.getElementById('purchase-date').disabled=!isValid;document.getElementById('save-btn').disabled=!isValid;"
        "fetch('/api/config').then(r=>r.json()).then(data=>{"
        "document.getElementById('purchase-date').value=data.purchase_date||'';"
        "}).catch(()=>{});if(isValid){"
        "document.getElementById('config-status').textContent='✅ Password corretta - Modifica abilitata';}"
        "else{document.getElementById('config-status').textContent='🔒 Inserire password per modificare';}}"
        "function saveConfig(){const password=document.getElementById('config-password').value;"
        "if(password!=='sonic2024'){document.getElementById('config-status').textContent='❌ Password richiesta';return;}"
        "const formData=new FormData();formData.append('target_voltage',document.getElementById('max-v').value);"
        "formData.append('min_voltage',document.getElementById('min-v').value);"
        "formData.append('max_current',document.getElementById('max-i').value);formData.append('config_password',password);"
        "formData.append('purchase_date',document.getElementById('purchase-date').value);"
        "document.getElementById('config-status').textContent='⏳ Salvando...';"
        "fetch('/api/config',{method:'POST',body:formData}).then(r=>r.json()).then(data=>{"
        "if(data.success){document.getElementById('config-status').textContent='✅ Salvato con successo!';"
        "document.getElementById('config-status').style.color='#4CAF50';setTimeout(()=>{"
        "document.getElementById('config-status').textContent='🔧 Configurazione';"
        "document.getElementById('config-status').style.color='';},5000);}else throw new Error(data.error||'Errore sconosciuto');"
        "}).catch(e=>document.getElementById('config-status').textContent='❌ Errore: '+e.message);}"
        "document.getElementById('config-password').addEventListener('input',checkPassword);"
        "setInterval(updateData,15000);updateData();loadConfig();"
        "</script></body></html>";
    
    // INVIO DIRETTO SENZA CHUNKING
    DEBUG_VERBOSE_PRINTLN("📦 HTML completo: " + String(fullHTML.length()) + " bytes");
    webServer.send(200, "text/html", fullHTML);
    DEBUG_PRINT("✅ HTML inviato in una sola volta - Nessun rischio troncatura!");
}

/**
 * Invia HTML in modo più efficiente, parte per parte
 */
void sendHTMLOptimized() {
    // Calcola la dimensione totale approssimativa
    size_t stylesLength = strlen(styles);
    size_t scriptLength = strlen(script);
    size_t templateLength = strlen(unifiedPageTemplate);
    size_t dashboardLength = 2000; // Stima per dashboard
    size_t debugLength = 1000; // Stima per debug info
    
    size_t totalEstimated = templateLength + stylesLength + scriptLength + dashboardLength + debugLength;
    
    DEBUG_VERBOSE_PRINTLN("Invio HTML ottimizzato: ~" + String(totalEstimated) + " bytes stimati");
    DEBUG_VERBOSE_PRINTLN("Styles: " + String(stylesLength) + " bytes");
    DEBUG_VERBOSE_PRINTLN("Script: " + String(scriptLength) + " bytes");
    
    // Invia header HTTP
    webServer.setContentLength(totalEstimated);
    webServer.send(200, "text/html", "");
    
    // Invia il template in parti, sostituendo i segnaposti uno alla volta
    String template_str = unifiedPageTemplate;
    
    // Trova e sostituisci %STYLES%
    int stylesPos = template_str.indexOf("%STYLES%");
    if (stylesPos != -1) {
        // Invia la parte prima di %STYLES%
        webServer.sendContent(template_str.substring(0, stylesPos));
        
        // Invia gli stili
        webServer.sendContent(styles);
        
        // Aggiorna il template rimuovendo la parte già inviata
        template_str = template_str.substring(stylesPos + 8); // 8 = lunghezza di "%STYLES%"
    }
    
    // Trova e sostituisci %SCRIPT%
    int scriptPos = template_str.indexOf("%SCRIPT%");
    if (scriptPos != -1) {
        // Invia la parte prima di %SCRIPT%
        webServer.sendContent(template_str.substring(0, scriptPos));
        
        // Invia il JavaScript in chunk più piccoli per sicurezza
        const char* scriptPtr = script;
        size_t scriptLen = strlen(script);
        size_t scriptSent = 0;
        const size_t SCRIPT_CHUNK_SIZE = 1024;
        
        DEBUG_VERBOSE_PRINTLN("Invio JavaScript in chunk da " + String(SCRIPT_CHUNK_SIZE) + " bytes");
        
        while (scriptSent < scriptLen) {
            size_t chunkSize = min(SCRIPT_CHUNK_SIZE, scriptLen - scriptSent);
            String scriptChunk = String(scriptPtr + scriptSent).substring(0, chunkSize);
            webServer.sendContent(scriptChunk);
            scriptSent += chunkSize;
            yield(); // Solo yield invece di delay per performance
            
            #if WEB_DEBUG_ENABLED
            if (scriptSent % (SCRIPT_CHUNK_SIZE * 5) == 0) {
                DEBUG_VERBOSE_PRINTLN("JavaScript: " + String(scriptSent) + "/" + String(scriptLen) + " bytes");
            }
            #endif
        }
        
        #if WEB_DEBUG_ENABLED
        DEBUG_VERBOSE_PRINTLN("JavaScript inviato completamente: " + String(scriptSent) + " bytes");
        #endif
        
        // Aggiorna il template rimuovendo la parte già inviata
        template_str = template_str.substring(scriptPos + 8); // 8 = lunghezza di "%SCRIPT%"
    }
    
    // Sostituisci i rimanenti segnaposti
    String apStatus = "ATTIVO";
    String apStatusClass = "connected";
    bool otaState = isOTAEnabled();
    String otaButtonText = otaState ? "Disattiva OTA" : "Attiva OTA";
    String otaButtonClass = otaState ? "ota-button ota-active" : "ota-button";
    
    template_str.replace("%WIFI_STATUS%", apStatus);
    template_str.replace("%WIFI_STATUS_CLASS%", apStatusClass);
    template_str.replace("%OTA_BUTTON_TEXT%", otaButtonText);
    template_str.replace("%OTA_BUTTON_CLASS%", otaButtonClass);
    template_str.replace("%DASHBOARD%", buildDashboardHTML());
    template_str.replace("%DEBUG_INFO%", buildDebugInfoHTML());
    
    // Invia la parte rimanente
    webServer.sendContent(template_str);
    
    DEBUG_PRINT("HTML ottimizzato inviato completamente");
}

/**
 * Inizializza l'interfaccia web
 */
void setupWebInterface() {
    DEBUG_CRITICAL_PRINTLN("Inizializzazione interfaccia web");
    setupManagementServer();
}

/**
 * Costruisce l'HTML con le informazioni di debug
 */
String buildDebugInfoHTML() {
    String html = "";

    html = "<div class='debug-section'>"
           "<div class='debug-header'>"
           "<h3 style='margin: 0;'>Informazioni di Sistema</h3>"
           "<button class='debug-toggle' onclick='toggleDebug()'>Nascondi</button>"
           "</div>"
           "<div id='debug-content'>"
           "<table class='debug-table'>"
           "<tr><td>Stato dispositivo:</td><td>Access Point attivo</td></tr>"
           "<tr><td>IP Access Point:</td><td>" + AP_IP.toString() + "</td></tr>"
           "<tr><td>Nome Access Point:</td><td>" + String(AP_SSID) + "</td></tr>"
           "</table>"
           "</div>"
           "</div>"
           "<script>"
           "function toggleDebug() {"
           "  var content = document.getElementById('debug-content');"
           "  var button = document.querySelector('.debug-toggle');"
           "  if (content.style.display === 'none') {"
           "    content.style.display = 'block';"
           "    button.textContent = 'Nascondi';"
           "  } else {"
           "    content.style.display = 'none';"
           "    button.textContent = 'Mostra';"
           "  }"
           "}"
           "</script>";
    
    return html;
}

/**
 * Elabora il template unificato inserendo i valori correnti
 */
String processUnifiedTemplate() {
    String html = unifiedPageTemplate;
    
    // Stato OTA
    bool otaState = isOTAEnabled();
    String otaButtonText = otaState ? "Disattiva OTA" : "Attiva OTA";
    String otaButtonClass = otaState ? "ota-button ota-active" : "ota-button";
    html.replace("%OTA_BUTTON_TEXT%", otaButtonText);
    html.replace("%OTA_BUTTON_CLASS%", otaButtonClass);
    
    // Stato Access Point invece di Wifi
    String apStatus = "ATTIVO";
    String apStatusClass = "connected";
    
    // Stato Sistema
    String systemState = getSystemPowerState() ? "Operativo" : "Standby";
    String systemStateClass = getSystemPowerState() ? "status-ok" : "";
    
    // Classe per i pulsanti di accensione
    String powerOnClass = getSystemPowerState() ? "btn-primary active" : "btn-primary";
    String powerOffClass = !getSystemPowerState() ? "active" : "";
    
    // Sostituzione segnaposti
    html.replace("%WIFI_STATUS%", apStatus);
    html.replace("%WIFI_STATUS_CLASS%", apStatusClass);
    html.replace("%SYSTEM_STATE%", systemState);
    html.replace("%SYSTEM_STATE_CLASS%", systemStateClass);
    html.replace("%POWER_ON_CLASS%", powerOnClass);
    html.replace("%POWER_OFF_CLASS%", powerOffClass);
    html.replace("%STYLES%", styles);
    html.replace("%SCRIPT%", script);
    html.replace("%DASHBOARD%", buildDashboardHTML());
    html.replace("%DEBUG_INFO%", buildDebugInfoHTML());
    
    return html;
}

void setupManagementServer() {
    // === CAPTIVE PORTAL - REINDIRIZZAMENTI AUTOMATICI ===
    // Questi endpoint fanno aprire automaticamente la pagina quando ci si connette al WiFi
    
    // Android Captive Portal Detection
    webServer.on("/generate_204", HTTP_GET, []() {
        DEBUG_PRINT("Android Captive Portal rilevato - reindirizzamento");
        webServer.sendHeader("Location", "http://" + AP_IP.toString());
        webServer.send(302, "text/plain", "");
    });
    
    // iOS Captive Portal Detection  
    webServer.on("/hotspot-detect.html", HTTP_GET, []() {
        DEBUG_PRINT("iOS Captive Portal rilevato - reindirizzamento");
        webServer.sendHeader("Location", "http://" + AP_IP.toString());
        webServer.send(302, "text/plain", "");
    });
    
    // Windows Captive Portal Detection
    webServer.on("/connecttest.txt", HTTP_GET, []() {
        DEBUG_PRINT("Windows Captive Portal rilevato - reindirizzamento");
        webServer.sendHeader("Location", "http://" + AP_IP.toString());
        webServer.send(302, "text/plain", "");
    });
    
    // Catch-all per qualsiasi altro dominio (DNS Captive Portal)
    webServer.onNotFound([]() {
        String host = webServer.hostHeader();
        DEBUG_PRINT("Richiesta non trovata per host: " + host + " - reindirizzamento captive portal");
        
        // Se non è il nostro IP, reindirizza
        if (host != AP_IP.toString() && host != "sonicboom.local") {
            webServer.sendHeader("Location", "http://" + AP_IP.toString());
            webServer.send(302, "text/plain", "Reindirizzamento a SonicBoom");
            return;
        }
        
        // Altrimenti mostra pagina 404 personalizzata
        String notFoundHTML = R"(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <title>Pagina Non Trovata - SonicBoom</title>
    <style>
        body { font-family: Arial; background: #1a1a1a; color: white; padding: 20px; text-align: center; }
        .container { max-width: 600px; margin: 0 auto; }
        .error { background: #5a2d2d; padding: 20px; border-radius: 8px; margin: 20px 0; }
        .links { background: #333; padding: 20px; border-radius: 8px; margin: 20px 0; }
        a { color: #4CAF50; text-decoration: none; margin: 0 10px; }
        a:hover { text-decoration: underline; }
    </style>
</head>
<body>
    <div class="container">
        <h1>⚡ SonicBoom</h1>
        <div class="error">
            <h2>404 - Pagina Non Trovata</h2>
            <p>La pagina richiesta non esiste.</p>
        </div>
        <div class="links">
            <h3>Collegamenti Disponibili:</h3>
            <p>
                <a href="/">🏠 Pagina Principale</a>
                            // Link test rimosso per semplicità"
            </p>
        </div>
    </div>
</body>
</html>
        )";
        
        webServer.sendHeader("Content-Type", "text/html; charset=UTF-8");
        webServer.send(404, "text/html; charset=UTF-8", notFoundHTML);
    });

    // === PAGINA PRINCIPALE CON STREAMING PROGRESSIVO ===
    webServer.on("/", HTTP_GET, []() {
        DEBUG_VERBOSE_PRINTLN("🌐 REQUEST: Pagina principale con STREAMING PROGRESSIVO (ESP32-C6 ottimizzato)");
        
        // *** STREAMING SENZA ACCUMULO MEMORIA ***
        // Invece di costruire una stringa gigante, inviamo pezzo per pezzo
        sendHTMLStreamprogressive();
    });

    // === PAGINA CONFIGURAZIONE SEMPLICE ===
    webServer.on("/config", HTTP_GET, []() {
        String configHTML = "<!DOCTYPE html><html><head><meta charset='UTF-8'><title>SonicBoom Config</title>";
        configHTML += "<style>body{font:14px Arial;background:#222;color:#fff;padding:20px}</style></head><body>";
        configHTML += "<h1>SonicBoom Configurazione</h1>";
        configHTML += "<p><a href='/'>Torna al Monitor</a></p>";
        configHTML += "<p>Pagina configurazione in sviluppo...</p>";
        configHTML += "</body></html>";
        
        DEBUG_VERBOSE_PRINTLN("Invio pagina configurazione semplice (" + String(configHTML.length()) + " bytes) - MODALITÀ CHUNK");
        sendHTMLInChunks(configHTML);
    });

    // === ROUTE DUPLICATA RIMOSSA ===
    // La pagina principale è già definita sopra con LCD status completo

    // === PAGINA DI TEST SEMPLICE PER VERIFICARE IL CARICAMENTO ===
    webServer.on("/test", HTTP_GET, []() {
        String simpleHTML = "<!DOCTYPE html>"
                           "<html>"
                           "<head>"
                           "<meta charset='UTF-8'>"
                           "<title>Test SonicBoom API</title>"
                           "<style>"
                           "body{font-family:Arial;background:#1a1a1a;color:white;padding:20px}"
                           ".status{background:#333;padding:15px;border-radius:8px;margin:10px 0}"
                           ".ok{background:#2d5a2d}"
                           ".error{background:#5a2d2d}"
                           ".info{background:#3a3a5a}"
                           "pre{background:#222;padding:10px;border-radius:5px;overflow-x:auto}"
                           "button{background:#4CAF50;color:white;padding:10px 15px;border:none;border-radius:5px;margin:5px;cursor:pointer}"
                           "</style>"
                           "</head>"
                           "<body>"
                           "<h1>Test API SonicBoom</h1>"
                           "<div class='status ok'>HTML Base caricato correttamente</div>"
                           "<div class='status' id='js-status'>Verifica JavaScript...</div>"
                           "<div class='status' id='api1-status'>Test /api/test...</div>"
                           "<div class='status' id='api2-status'>Test /api/sensors...</div>"
                           "<div class='status' id='api3-status'>Test /api/charger/status...</div>"
                           "<h2>Controlli Manuali</h2>"
                           "<button onclick='testAPI1()'>Test /api/test</button>"
                           "<button onclick='testAPI2()'>Test /api/sensors</button>"
                           "<button onclick='testAPI3()'>Test /api/charger/status</button>"
                           "<button onclick='location.href=\"/\"'>Pagina Principale</button>"
                           "<h2>Risultati API</h2>"
                           "<div id='results'>Nessun test eseguito ancora...</div>"
                           "<script>"
                           "document.getElementById('js-status').innerHTML='JavaScript funziona';"
                           "document.getElementById('js-status').className='status ok';"
                           "function updateStatus(id,text,type){"
                           "const el=document.getElementById(id);"
                           "el.innerHTML=text;"
                           "el.className='status '+type;"
                           "}"
                           "function testAPI1(){"
                           "updateStatus('api1-status','Testando /api/test...','info');"
                           "fetch('/api/test').then(r=>r.json()).then(data=>{"
                           "updateStatus('api1-status','/api/test OK','ok');"
                           "document.getElementById('results').innerHTML='<h3>/api/test Response:</h3><pre>'+JSON.stringify(data,null,2)+'</pre>';"
                           "}).catch(error=>{"
                           "updateStatus('api1-status','/api/test Error: '+error,'error');"
                           "document.getElementById('results').innerHTML='<h3>/api/test Error:</h3><pre>'+error+'</pre>';"
                           "});}"
                           "function testAPI2(){"
                           "updateStatus('api2-status','Testando /api/sensors...','info');"
                           "fetch('/api/sensors').then(r=>r.json()).then(data=>{"
                           "updateStatus('api2-status','/api/sensors OK','ok');"
                           "document.getElementById('results').innerHTML='<h3>/api/sensors Response:</h3><pre>'+JSON.stringify(data,null,2)+'</pre>';"
                           "}).catch(error=>{"
                           "updateStatus('api2-status','/api/sensors Error: '+error,'error');"
                           "document.getElementById('results').innerHTML='<h3>/api/sensors Error:</h3><pre>'+error+'</pre>';"
                           "});}"
                           "function testAPI3(){"
                           "updateStatus('api3-status','Testando /api/charger/status...','info');"
                           "fetch('/api/charger/status').then(r=>r.json()).then(data=>{"
                           "updateStatus('api3-status','/api/charger/status OK','ok');"
                           "document.getElementById('results').innerHTML='<h3>/api/charger/status Response:</h3><pre>'+JSON.stringify(data,null,2)+'</pre>';"
                           "}).catch(error=>{"
                           "updateStatus('api3-status','/api/charger/status Error: '+error,'error');"
                           "document.getElementById('results').innerHTML='<h3>/api/charger/status Error:</h3><pre>'+error+'</pre>';"
                           "});}"
                           "setTimeout(function(){"
                           "testAPI1();"
                           "setTimeout(function(){testAPI2();},1000);"
                           "setTimeout(function(){testAPI3();},2000);"
                           "},500);"
                           "</script>"
                           "</body>"
                           "</html>";
        
        DEBUG_VERBOSE_PRINTLN("📡 Invio pagina test API (" + String(simpleHTML.length()) + " bytes)");
        webServer.send(200, "text/html; charset=UTF-8", simpleHTML);
    });

    // === ENDPOINT API SENSORI - DATI CARICATORE REALI ===
    webServer.on("/api/sensors", HTTP_GET, []() {
        // *** USA DATI DIRETTI DAL SISTEMA DI RICARICA ***
        // Questo garantisce valori reali identici al terminale seriale
        
        String json = "{";
        json += "\"adc\":[";
        
        // *** FIX CRITICO: USA STESSA SORGENTE DEL DISPLAY LCD ***
        // Il display LCD mostra valori corretti, quindi usiamo SensorCacheManager
        // invece del caricatore che azzera i valori quando chiave=OFF
        
        SensorCache realData = SensorCacheManager::getFreshData(2000);
        
        if (realData.adcValid) {
            // *** LOG TRACCIAMENTO: WEB INTERFACE RICEVE DA SENSOR CACHE ***
            WEB_DEBUG_INFO("🌐 WEB /api/sensors: Ricevuti valori da SensorCache:");
            WEB_DEBUG_INFO("   realData.batteryVoltage (raw): " + String(realData.batteryVoltage, 3) + "V");
            WEB_DEBUG_INFO("   realData.supercapVoltage (raw): " + String(realData.supercapVoltage, 3) + "V");
            WEB_DEBUG_INFO("   realData.current (raw): " + String(realData.current, 3) + "A");
            WEB_DEBUG_INFO("   realData.solarVoltage (raw): " + String(realData.solarVoltage, 3) + "V");
            
            // Formattiamo per la web (2 decimali come display)
            String web_battery = String(realData.batteryVoltage, 2);
            String web_supercap = String(realData.supercapVoltage, 2);
            String web_current = String(realData.current, 2);
            String web_solar = String(realData.solarVoltage, 2);
            
            WEB_DEBUG_INFO("🌐 WEB /api/sensors: Valori formattati per pagina web:");
            WEB_DEBUG_INFO("   Web 'C' (batteria): " + web_battery + "V");
            WEB_DEBUG_INFO("   Web 'SC' (supercap): " + web_supercap + "V");
            WEB_DEBUG_INFO("   Web corrente: " + web_current + "A");
            WEB_DEBUG_INFO("   Web solare: " + web_solar + "V");
            
            // DATI REALI DALLA CACHE (stessa sorgente del display LCD)
            DEBUG_VERBOSE_PRINTLN("🔧 API /sensors - DATI DA CACHE (come display LCD):");
            DEBUG_VERBOSE_PRINTLN("   Batt=" + web_battery + "V, SC=" + web_supercap + "V, I=" + web_current + "A");
            
            json += web_battery + ",";                              // [0] Battery DALLA CACHE
            json += web_current + ",";                              // [1] Current DALLA CACHE  
            json += web_solar + ",";                                // [2] Solar DALLA CACHE
            json += web_supercap + ",";                             // [3] Supercap DALLA CACHE
            json += "0.00";                                         // [4] Key voltage (non usato)
            
            // CONFRONTO CON CARICATORE PER DEBUG
            if (charging_system_enabled && supercap_charger != nullptr) {
                const ChargerStatus& chargerStatus = supercap_charger->getStatus();
                float battDiff = abs(realData.batteryVoltage - chargerStatus.battery_voltage);
                
                if (battDiff > 0.1f) {
                    DEBUG_VERBOSE_PRINTLN("   ⚠️ DISCREPANZA CONFERMATA:");
                    DEBUG_VERBOSE_PRINTLN("      Cache (LCD): " + String(realData.batteryVoltage, 2) + "V");
                    DEBUG_VERBOSE_PRINTLN("      Charger:     " + String(chargerStatus.battery_voltage, 2) + "V");
                    DEBUG_VERBOSE_PRINTLN("      → Web interface ora usa valori CACHE per sincronizzazione con LCD");
                }
            }
        } else {
            // Fallback alla cache se sistema ricarica non disponibile
            SensorCache displayData = SensorCacheManager::getFreshData(2000);
            if (displayData.adcValid) {
                json += String(displayData.batteryVoltage, 2) + ",";
                json += String(displayData.current, 2) + ",";
                json += String(displayData.solarVoltage, 2) + ",";
                json += String(displayData.supercapVoltage, 2) + ",";
                json += String(displayData.keyVoltage, 2);
        } else {
            json += "null,null,null,null,null";
        }
            DEBUG_PRINT("API /sensors - FALLBACK CACHE: Sistema ricarica non disponibile");
        }
        
        json += "],";
        json += "\"temperatures\":[";
        
        // Temperature sempre dalla cache (sono accurate)
        SensorCache tempData = SensorCacheManager::getFreshData(4000);
        if (tempData.tempValid && !tempData.temperatures.empty()) {
            for (size_t i = 0; i < tempData.temperatures.size() && i < 3; i++) {
                if (i > 0) json += ",";
                if (!isnan(tempData.temperatures[i])) {
                    json += String(tempData.temperatures[i], 1);
                } else {
                    json += "null";
                }
            }
            // Assicurati che ci siano sempre 3 valori
            if (tempData.temperatures.size() < 3) {
                if (tempData.temperatures.size() == 0) json += "null,null,null";
                else if (tempData.temperatures.size() == 1) json += ",null,null";
                else if (tempData.temperatures.size() == 2) json += ",null";
            }
        } else {
            json += "null,null,null";
        }
        
        json += "],";
        
        // === CAPACITÀ CALCOLATA SUPERCAP ===
        json += "\"capacitance\":";
        if (charging_system_enabled && supercap_charger != nullptr) {
            // Usa prima la capacità calcolata dinamicamente, poi fallback su stima
            const ChargerStatus& status = supercap_charger->getStatus();
            float dynamic_capacitance = status.last_estimated_capacity_F;

            if (dynamic_capacitance > 0) {
                json += String(dynamic_capacitance, 0); // Usa valore calcolato dinamicamente
            } else {
                float estimated_capacitance = supercap_charger->estimateSupercapCapacitance();
                if (estimated_capacitance > 0) {
                    json += String(estimated_capacitance, 0); // Fallback su stima esistente
                } else {
                    json += "null"; // Nessun dato disponibile
                }
            }
        } else {
            json += "null"; // Sistema non disponibile
        }
        json += ",";
        
        json += "\"cache_stats\":{";
        json += "\"charger_enabled\":" + String(charging_system_enabled ? "true" : "false") + ",";
        json += "\"temp_age\":" + String(tempData.tempValid ? (millis() - tempData.lastTempUpdate) : -1);
        json += "},";
        json += "\"real_data\":true,";
        json += "\"source\":\"charger_direct\"";
        json += "}";
        
        webServer.send(200, "application/json", json);
    });

    // === ENDPOINT API DEBUG TEST ===
    webServer.on("/api/test", HTTP_GET, []() {
        String json = "{";
        json += "\"status\":\"OK\",";
        json += "\"timestamp\":" + String(millis()) + ",";
        json += "\"test_data\":{";
        json += "\"battery\":12.5,";
        json += "\"current\":3.2,";
        json += "\"solar\":13.8,";
        json += "\"supercap\":11.2";
        json += "},";
        json += "\"message\":\"Test API funziona correttamente\"";
        json += "}";
        
        webServer.send(200, "application/json", json);
        DEBUG_VERBOSE_PRINTLN("API Test richiesta da: " + webServer.client().remoteIP().toString());
    });

    // === ENDPOINT API PING ===
    webServer.on("/api/ping", HTTP_GET, []() {
        String json = "{";
        json += "\"status\":\"pong\",";
        json += "\"timestamp\":" + String(millis());
        json += "}";
        webServer.send(200, "application/json", json);
    });

    // === ENDPOINT API INFO ===
    webServer.on("/api/info", HTTP_GET, []() {
        String json = "{";
        json += "\"name\":\"SonicBoom\",";
        json += "\"version\":\"1.0\",";
        json += "\"uptime\":" + String(millis()) + ",";
        json += "\"free_heap\":" + String(ESP.getFreeHeap());
        json += "}";
        webServer.send(200, "application/json", json);
    });

    // === ENDPOINT API POWER ===
    webServer.on("/api/power", HTTP_POST, []() {
        if (webServer.hasArg("plain")) {
            String body = webServer.arg("plain");
            
            // Parse JSON
            if (body.indexOf("\"power\":true") != -1) {
                setSystemPower(true);
                webServer.send(200, "application/json", "{\"result\":true,\"power\":true}");
            } else if (body.indexOf("\"power\":false") != -1) {
                setSystemPower(false);
                webServer.send(200, "application/json", "{\"result\":true,\"power\":false}");
                } else {
                webServer.send(400, "application/json", "{\"error\":\"Invalid power command\"}");
            }
                } else {
            webServer.send(400, "application/json", "{\"error\":\"Missing body\"}");
        }
    });

    webServer.on("/api/power/status", HTTP_GET, []() {
        String json = "{\"powerOn\":" + String(getSystemPowerState() ? "true" : "false") + "}";
        webServer.send(200, "application/json", json);
    });

    // === ENDPOINT API SORGENTE ===
    webServer.on("/api/source", HTTP_POST, []() {
        if (webServer.hasArg("plain")) {
            String body = webServer.arg("plain");
            
            // Estrai la sorgente dal JSON
            String source = "";
            int sourceStart = body.indexOf("\"source\":\"") + 10;
            int sourceEnd = body.indexOf("\"", sourceStart);
            if (sourceStart > 9 && sourceEnd > sourceStart) {
                source = body.substring(sourceStart, sourceEnd);
                
                uint8_t sourceCode = sourceStringToCode(source);
                setPowerSource(sourceCode);
                
                webServer.send(200, "application/json", "{\"result\":true,\"source\":\"" + source + "\"}");
            } else {
                webServer.send(400, "application/json", "{\"error\":\"Invalid source\"}");
            }
        } else {
            webServer.send(400, "application/json", "{\"error\":\"Missing body\"}");
        }
    });

    webServer.on("/api/status", HTTP_GET, []() {
        String activeSource = "rete"; // Default
        if (isBatteryEnabled()) activeSource = "batteria";
        else if (isSolarEnabled()) activeSource = "solare";
        else if (isDCDCEnabled()) activeSource = "rete";
        
        String json = "{\"activeSource\":\"" + activeSource + "\"}";
        webServer.send(200, "application/json", json);
    });

    // === ENDPOINT OTA ===
    webServer.on("/api/ota/toggle", HTTP_POST, []() {
        bool currentState = isOTAEnabled();
        // Toggle OTA state (implementazione dipende da ota_manager)
        webServer.send(200, "application/json", "{\"result\":true,\"ota_enabled\":" + String(!currentState ? "true" : "false") + "}");
    });

    // === ENDPOINT API CARICATORE SUPERCAP ===
    webServer.on("/api/charger/status", HTTP_GET, []() {
        // Usa la funzione di integrazione per ottenere lo stato del caricatore
        String chargerJSON = getChargingStatusJSON();
        
        // Se il JSON è vuoto o non valido, restituisci stato di errore
        if (chargerJSON.length() == 0 || chargerJSON.indexOf("enabled") == -1) {
            String errorJSON = "{";
            errorJSON += "\"enabled\":false,";
            errorJSON += "\"error\":\"Sistema ricarica non disponibile\",";
            errorJSON += "\"state\":\"Errore\",";
            errorJSON += "\"has_error\":true";
            errorJSON += "}";
            webServer.send(200, "application/json", errorJSON);
        } else {
            webServer.send(200, "application/json", chargerJSON);
        }
    });

    // === ENDPOINT API PARAMETRI CONFIGURAZIONE ===
    webServer.on("/api/charger/config", HTTP_GET, []() {
        String configJSON = getConfigParametersJSON();
        webServer.send(200, "application/json", configJSON);
    });

    // === ENDPOINT API CONFIG PER INTERFACCIA WEB SEMPLIFICATA ===
    webServer.on("/api/config", HTTP_GET, []() {
        // Usa la stessa funzione ma con nomi semplificati per l'interfaccia web
        String configJSON = getConfigParametersJSON();
        webServer.send(200, "application/json", configJSON);
    });

    webServer.on("/api/config", HTTP_POST, []() {
        DEBUG_CRITICAL_PRINTLN("🌐 ================ INIZIO POST /api/config ================");
        DEBUG_CRITICAL_PRINTLN("🌐 Timestamp: " + String(millis()) + "ms");
        DEBUG_CRITICAL_PRINTLN("🌐 Client IP: " + webServer.client().remoteIP().toString());
        DEBUG_VERBOSE_PRINTLN("🌐 Content-Type: " + webServer.header("Content-Type"));
        DEBUG_VERBOSE_PRINTLN("🌐 Content-Length: " + webServer.header("Content-Length"));
        
        bool success = false;
        String errorMsg = "Parametri mancanti";
        
        // Log di tutti gli argomenti ricevuti
        DEBUG_VERBOSE_PRINTLN("🌐 Argomenti ricevuti:");
        for (int i = 0; i < webServer.args(); i++) {
            DEBUG_VERBOSE_PRINTLN("    " + webServer.argName(i) + " = " + webServer.arg(i));
        }
        
        if (webServer.hasArg("target_voltage") && webServer.hasArg("max_current")) {
            float targetVoltage = webServer.arg("target_voltage").toFloat();
            float maxCurrent = webServer.arg("max_current").toFloat();
            
            // Usa valori default per min_voltage e capacitance se non forniti
            float minVoltage = webServer.hasArg("min_voltage") ? webServer.arg("min_voltage").toFloat() : 12.0f;
            float capacitance = webServer.hasArg("capacitance") ? webServer.arg("capacitance").toFloat() : 3300.0f;
            
            // Gestione data di acquisto (formato HTML yyyy-mm-dd)
            String purchaseDate = webServer.hasArg("purchase_date") ? webServer.arg("purchase_date") : "";
            
            DEBUG_CRITICAL_PRINTLN("🌐 PARAMETRI ESTRATTI:");
            DEBUG_CRITICAL_PRINTLN("    Target Voltage: " + String(targetVoltage, 3) + "V");
            DEBUG_CRITICAL_PRINTLN("    Max Current: " + String(maxCurrent, 3) + "A");
            DEBUG_CRITICAL_PRINTLN("    Min Voltage: " + String(minVoltage, 3) + "V");
            DEBUG_CRITICAL_PRINTLN("    Capacitance: " + String(capacitance, 1) + "F");
            DEBUG_CRITICAL_PRINTLN("    Purchase Date: " + (purchaseDate.length() > 0 ? purchaseDate : "non specificata"));
            
            // Validazione base
            DEBUG_PRINT("🌐 VALIDAZIONE PARAMETRI...");
            if (targetVoltage >= 12.0f && targetVoltage <= 20.0f && 
                maxCurrent >= 5.0f && maxCurrent <= 20.0f) {
                
                DEBUG_CRITICAL_PRINTLN("🌐 ✅ Validazione superata - Chiamo updateConfigParameters...");
                success = updateConfigParameters(minVoltage, targetVoltage, maxCurrent, capacitance);
                DEBUG_CRITICAL_PRINTLN("🌐 Risultato updateConfigParameters: " + String(success ? "SUCCESS" : "FAILED"));
                
                // Salva data di acquisto sempre (anche se vuota per cancellarla)
                if (success) {
                    if (purchaseDate.length() > 0) {
                        DEBUG_CRITICAL_PRINTLN("🌐 Salvataggio data di acquisto: " + purchaseDate);
                    } else {
                        DEBUG_CRITICAL_PRINTLN("🌐 Cancellazione data di acquisto (stringa vuota)");
                    }
                    
                    if (!savePurchaseDate(purchaseDate)) {
                        DEBUG_CRITICAL_PRINTLN("🌐 ⚠️ ATTENZIONE: Errore gestione data di acquisto");
                        // Non impostare success = false, la configurazione principale è OK
                    } else {
                        DEBUG_CRITICAL_PRINTLN("🌐 ✅ Data di acquisto gestita con successo");
                    }
                }
                
                if (!success) {
                    errorMsg = "Errore salvataggio parametri";
                    DEBUG_CRITICAL_PRINTLN("🌐 ❌ ERRORE: " + errorMsg);
                }
            } else {
                errorMsg = "Valori fuori range (V:12-20, I:5-20)";
                DEBUG_CRITICAL_PRINTLN("🌐 ❌ VALIDAZIONE FALLITA: " + errorMsg);
                DEBUG_CRITICAL_PRINTLN("    Target range: 12.0-20.0V, actual: " + String(targetVoltage, 3) + "V");
                DEBUG_CRITICAL_PRINTLN("    Current range: 5.0-20.0A, actual: " + String(maxCurrent, 3) + "A");
            }
        } else {
            DEBUG_CRITICAL_PRINTLN("🌐 ❌ PARAMETRI MANCANTI:");
            DEBUG_CRITICAL_PRINTLN("    target_voltage presente: " + String(webServer.hasArg("target_voltage") ? "SÌ" : "NO"));
            DEBUG_CRITICAL_PRINTLN("    max_current presente: " + String(webServer.hasArg("max_current") ? "SÌ" : "NO"));
        }
        
        String response = "{\"success\":" + String(success ? "true" : "false");
        if (!success) {
            response += ",\"error\":\"" + errorMsg + "\"";
        }
        response += "}";
        
        DEBUG_VERBOSE_PRINTLN("🌐 RISPOSTA JSON: " + response);
        webServer.send(200, "application/json", response);
        DEBUG_CRITICAL_PRINTLN("🌐 ================ FINE POST /api/config ================");
    });

    // === ENDPOINT REFRESH ACCESS POINT ===
    webServer.on("/api/ap/refresh", HTTP_POST, []() {
        DEBUG_PRINT("🔄 Richiesta refresh Access Point da interfaccia web");
        
        bool success = refreshAccessPoint();
        if (success) {
            String responseHTML = "<!DOCTYPE html>"
                                 "<html>"
                                 "<head>"
                                 "<meta charset=\"UTF-8\">"
                                 "<title>Refresh AP - SonicBoom</title>"
                                 "<meta http-equiv=\"refresh\" content=\"5;url=/\">"
                                 "<style>"
                                 "body { font-family: Arial; background: #1a1a1a; color: white; padding: 20px; text-align: center; }"
                                 ".success { background: #2d5a2d; padding: 20px; border-radius: 8px; margin: 20px auto; max-width: 500px; border: 2px solid #4CAF50; }"
                                 ".icon { font-size: 48px; margin-bottom: 15px; }"
                                 ".countdown { color: #4CAF50; font-weight: bold; }"
                                 "</style>"
                                 "</head>"
                                 "<body>"
                                 "<div class=\"success\">"
                                 "<div class=\"icon\">🔄</div>"
                                 "<h2>✅ Access Point Riavviato</h2>"
                                 "<p>L'Access Point è stato riavviato con successo per migliorare la stabilità.</p>"
                                 "<div style=\"background: #333; padding: 15px; border-radius: 5px; margin: 15px 0;\">"
                                 "<p>🚢 <strong>Ambiente Nautico:</strong> Refresh eseguito per ottimizzare la connettività marina.</p>"
                                 "</div>"
                                 "<p class=\"countdown\">Reindirizzamento automatico in 5 secondi...</p>"
                                 "<p><a href=\"/\" style=\"color: #4CAF50;\">Torna alla pagina principale</a></p>"
                                 "</div>"
                                 "</body>"
                                 "</html>";
            
            webServer.sendHeader("Content-Type", "text/html; charset=UTF-8");
            webServer.send(200, "text/html; charset=UTF-8", responseHTML);
        } else {
            String responseHTML = "<!DOCTYPE html>"
                                 "<html>"
                                 "<head>"
                                 "<meta charset=\"UTF-8\">"
                                 "<title>Refresh Saltato - SonicBoom</title>"
                                 "<meta http-equiv=\"refresh\" content=\"3;url=/\">"
                                 "<style>"
                                 "body { font-family: Arial; background: #1a1a1a; color: white; padding: 20px; text-align: center; }"
                                 ".info { background: #3a3a5a; padding: 20px; border-radius: 8px; margin: 20px auto; max-width: 500px; border: 2px solid #6bb6ff; }"
                                 ".icon { font-size: 48px; margin-bottom: 15px; }"
                                 "</style>"
                                 "</head>"
                                 "<body>"
                                 "<div class=\"info\">"
                                 "<div class=\"icon\">ℹ️</div>"
                                 "<h2>Refresh Access Point Saltato</h2>"
                                 "<p>Il refresh è stato saltato perché ci sono client attualmente connessi.</p>"
                                 "<p>Per preservare le connessioni attive, il refresh verrà eseguito automaticamente quando non ci saranno client connessi.</p>"
                                 "<p class=\"countdown\">Reindirizzamento automatico in 3 secondi...</p>"
                                 "<p><a href=\"/\" style=\"color: #6bb6ff;\">Torna alla pagina principale</a></p>"
                                 "</div>"
                                 "</body>"
                                 "</html>";
            
            webServer.sendHeader("Content-Type", "text/html; charset=UTF-8");
            webServer.send(200, "text/html; charset=UTF-8", responseHTML);
        }
    });

    webServer.on("/api/ap/force_refresh", HTTP_POST, []() {
        DEBUG_PRINT("🚢 Richiesta refresh FORZATO Access Point da interfaccia web");
        
        bool success = forceRefreshAccessPoint();
        if (success) {
            String responseHTML = "<!DOCTYPE html>"
                                 "<html>"
                                 "<head>"
                                 "<meta charset=\"UTF-8\">"
                                 "<title>Refresh Forzato AP - SonicBoom</title>"
                                 "<meta http-equiv=\"refresh\" content=\"8;url=/\">"
                                 "<style>"
                                 "body { font-family: Arial; background: #1a1a1a; color: white; padding: 20px; text-align: center; }"
                                 ".success { background: #2d5a2d; padding: 20px; border-radius: 8px; margin: 20px auto; max-width: 500px; border: 2px solid #4CAF50; }"
                                 ".icon { font-size: 48px; margin-bottom: 15px; }"
                                 ".countdown { color: #4CAF50; font-weight: bold; }"
                                 "</style>"
                                 "</head>"
                                 "<body>"
                                 "<div class=\"success\">"
                                 "<div class=\"icon\">🚢</div>"
                                 "<h2>✅ Refresh Forzato Completato</h2>"
                                 "<p>L'Access Point è stato riavviato forzatamente per massimizzare la stabilità nautica.</p>"
                                 "<div style=\"background: #333; padding: 15px; border-radius: 5px; margin: 15px 0;\">"
                                 "<p>⚠️ <strong>Nota:</strong> Eventuali client connessi sono stati disconnessi per consentire il refresh completo.</p>"
                                 "<p>🔄 <strong>Riconnessione:</strong> I dispositivi si riconnetteranno automaticamente alla rete <strong>" + AP_SSID + "</strong></p>"
                                 "</div>"
                                 "<p class=\"countdown\">Reindirizzamento automatico in 8 secondi...</p>"
                                 "<p><a href=\"/\" style=\"color: #4CAF50;\">Torna alla pagina principale</a></p>"
                                 "</div>"
                                 "</body>"
                                 "</html>";
            
            webServer.sendHeader("Content-Type", "text/html; charset=UTF-8");
            webServer.send(200, "text/html; charset=UTF-8", responseHTML);
        } else {
            String responseHTML = "<!DOCTYPE html>"
                                 "<html>"
                                 "<head>"
                                 "<meta charset=\"UTF-8\">"
                                 "<title>Errore Refresh - SonicBoom</title>"
                                 "<meta http-equiv=\"refresh\" content=\"3;url=/\">"
                                 "<style>"
                                 "body { font-family: Arial; background: #1a1a1a; color: white; padding: 20px; text-align: center; }"
                                 ".error { background: #5a2d2d; padding: 20px; border-radius: 8px; margin: 20px auto; max-width: 500px; border: 2px solid #ff6b6b; }"
                                 ".icon { font-size: 48px; margin-bottom: 15px; }"
                                 "</style>"
                                 "</head>"
                                 "<body>"
                                 "<div class=\"error\">"
                                 "<div class=\"icon\">❌</div>"
                                 "<h2>Errore Refresh Access Point</h2>"
                                 "<p>Si è verificato un errore durante il refresh forzato dell'Access Point.</p>"
                                 "<p>Il sistema continuerà a funzionare normalmente.</p>"
                                 "<p class=\"countdown\">Reindirizzamento automatico in 3 secondi...</p>"
                                 "<p><a href=\"/\" style=\"color: #ff6b6b;\">Torna alla pagina principale</a></p>"
                                 "</div>"
                                 "</body>"
                                 "</html>";
            
            webServer.sendHeader("Content-Type", "text/html; charset=UTF-8");
            webServer.send(500, "text/html; charset=UTF-8", responseHTML);
        }
    });

    // === ENDPOINT FORM HTML DIRETTO - UNICA MODALITÀ DI SALVATAGGIO ===
    webServer.on("/api/charger/config/form", HTTP_POST, []() {
        DEBUG_CRITICAL_PRINTLN("[FORM] ========== SALVATAGGIO RAPIDO FORM HTML ==========");
        
        // === VERIFICA PASSWORD DI SICUREZZA ===
        String password = webServer.arg("config_password");
        DEBUG_PRINT("[FORM] Verifica password di configurazione...");
        
        if (password != CONFIG_PASSWORD) {
            DEBUG_CRITICAL_PRINTLN("[FORM] ❌ ERRORE: Password errata - Accesso negato");
            
            // Pagina di errore per password errata
            String errorHTML = "<!DOCTYPE html>"
                              "<html>"
                              "<head>"
                              "<meta charset=\"UTF-8\">"
                              "<title>Accesso Negato - SonicBoom</title>"
                              "<style>"
                              "body { font-family: Arial; background: #1a1a1a; color: white; padding: 20px; text-align: center; }"
                              ".error { background: #5a2d2d; padding: 20px; border-radius: 8px; margin: 20px auto; max-width: 500px; border: 2px solid #ff6b6b; }"
                              ".back-btn { background: #4CAF50; color: white; padding: 10px 20px; border: none; border-radius: 5px; margin: 10px; cursor: pointer; }"
                              ".security-icon { font-size: 48px; margin-bottom: 15px; }"
                              "</style>"
                              "</head>"
                              "<body>"
                              "<div class=\"error\">"
                              "<div class=\"security-icon\">🔒</div>"
                              "<h2>❌ Accesso Negato</h2>"
                              "<p><strong>Password di configurazione errata!</strong></p>"
                              "<p>La modifica dei parametri critici richiede l'inserimento della password corretta.</p>"
                              "<div style=\"background: #3a1a1a; padding: 15px; border-radius: 5px; margin: 15px 0;\">"
                              "<p style=\"color: #ffaaaa; margin: 0;\">🛡️ <strong>Sicurezza:</strong> Questa protezione impedisce modifiche non autorizzate ai parametri di sistema.</p>"
                              "</div>"
                              "<button class=\"back-btn\" onclick=\"history.back()\">🔙 Torna Indietro</button>"
                              "<button class=\"back-btn\" onclick=\"window.location.href='/'\">🏠 Pagina Principale</button>"
                              "</div>"
                              "</body>"
                              "</html>";
            
            webServer.sendHeader("Content-Type", "text/html; charset=UTF-8");
            webServer.send(401, "text/html; charset=UTF-8", errorHTML);
            return;
        }
        
        DEBUG_CRITICAL_PRINTLN("[FORM] ✅ Password corretta - Accesso autorizzato");
        
        // Leggi parametri dal form HTML
        float min_voltage = webServer.arg("min_voltage").toFloat();
        float max_voltage = webServer.arg("max_voltage").toFloat();
        float max_current = webServer.arg("max_current").toFloat();
        float capacitance = webServer.arg("capacitance").toFloat();
        
        DEBUG_CRITICAL_PRINTLN("[FORM] Parametri ricevuti:");
        DEBUG_CRITICAL_PRINTLN("  - min_voltage: " + String(min_voltage, 2) + "V");
        DEBUG_CRITICAL_PRINTLN("  - max_voltage: " + String(max_voltage, 2) + "V");
        DEBUG_CRITICAL_PRINTLN("  - max_current: " + String(max_current, 1) + "A");
        DEBUG_CRITICAL_PRINTLN("  - capacitance: " + String(capacitance, 0) + "F");
        
        // Validazione rapida
        if (min_voltage >= max_voltage || min_voltage < 8 || max_voltage > 16 || max_current < 5 || max_current > 20) {
            DEBUG_CRITICAL_PRINTLN("[FORM] ERRORE: Parametri non validi");
            
            // Pagina di errore semplice
            String errorHTML = "<!DOCTYPE html>"
                              "<html>"
                              "<head>"
                              "<meta charset=\"UTF-8\">"
                              "<title>Errore Parametri - SonicBoom</title>"
                              "<style>"
                              "body { font-family: Arial; background: #1a1a1a; color: white; padding: 20px; text-align: center; }"
                              ".error { background: #5a2d2d; padding: 20px; border-radius: 8px; margin: 20px auto; max-width: 500px; }"
                              ".back-btn { background: #4CAF50; color: white; padding: 10px 20px; border: none; border-radius: 5px; margin: 10px; cursor: pointer; }"
                              "</style>"
                              "</head>"
                              "<body>"
                              "<div class=\"error\">"
                              "<h2>❌ Errore Parametri</h2>"
                              "<p>I parametri inseriti non sono validi:</p>"
                              "<ul style=\"text-align: left;\">"
                              "<li>Tensione min deve essere < tensione max</li>"
                                              "<li>Tensione min: 8.0-24.0V</li>"
                "<li>Tensione max: 10.0-24.0V</li>"
                              "<li>Corrente: 5.0-20.0A (IC7: 5-20A)</li>"
                              "</ul>"
                              "<button class=\"back-btn\" onclick=\"history.back()\">Torna Indietro</button>"
                              "<button class=\"back-btn\" onclick=\"window.location.href='/'\">Pagina Principale</button>"
                              "</div>"
                              "</body>"
                              "</html>";
            
            webServer.sendHeader("Content-Type", "text/html; charset=UTF-8");
            webServer.send(400, "text/html; charset=UTF-8", errorHTML);
            return;
        }
        
        // Salva parametri
        bool success = updateConfigParameters(min_voltage, max_voltage, max_current, capacitance);
        
        if (success) {
            DEBUG_CRITICAL_PRINTLN("[FORM] ✅ Parametri salvati con successo");
            
            // Pagina di successo con redirect automatico
            String successHTML = "<!DOCTYPE html>"
                                 "<html>"
                                 "<head>"
                                 "<meta charset=\"UTF-8\">"
                                 "<title>Parametri Salvati - SonicBoom</title>"
                                 "<meta http-equiv=\"refresh\" content=\"3;url=/\">"
                                 "<style>"
                                 "body { font-family: Arial; background: #1a1a1a; color: white; padding: 20px; text-align: center; }"
                                 ".success { background: #2d5a2d; padding: 20px; border-radius: 8px; margin: 20px auto; max-width: 500px; }"
                                 ".params { background: #333; padding: 15px; border-radius: 5px; margin: 15px 0; }"
                                 ".countdown { color: #4CAF50; font-weight: bold; }"
                                 "</style>"
                                 "</head>"
                                 "<body>"
                                 "<div class=\"success\">"
                                 "<h2>✅ Parametri Salvati!</h2>"
                                 "<div class=\"params\">"
                                 "<h3>Nuova Configurazione:</h3>"
                                 "<p>🔋 Tensione: " + String(min_voltage, 1) + "V - " + String(max_voltage, 1) + "V</p>"
                                 "<p>⚡ Corrente Max: " + String(max_current, 1) + "A</p>"
                                 "<p>🔧 Capacità: " + String(capacitance, 0) + "F</p>"
                                 "</div>"
                                 "<p class=\"countdown\">Reindirizzamento automatico in 3 secondi...</p>"
                                 "<p><a href=\"/\" style=\"color: #4CAF50;\">Torna alla pagina principale</a></p>"
                                 "</div>"
                                 "</body>"
                                 "</html>";
            
            webServer.sendHeader("Content-Type", "text/html; charset=UTF-8");
            webServer.send(200, "text/html; charset=UTF-8", successHTML);
        } else {
            DEBUG_CRITICAL_PRINTLN("[FORM] ❌ Errore salvataggio parametri");
            
            // Pagina di errore sistema
            String errorHTML = "<!DOCTYPE html>"
                              "<html>"
                              "<head>"
                              "<meta charset=\"UTF-8\">"
                              "<title>Errore Sistema - SonicBoom</title>"
                              "<style>"
                              "body { font-family: Arial; background: #1a1a1a; color: white; padding: 20px; text-align: center; }"
                              ".error { background: #5a2d2d; padding: 20px; border-radius: 8px; margin: 20px auto; max-width: 500px; }"
                              ".back-btn { background: #4CAF50; color: white; padding: 10px 20px; border: none; border-radius: 5px; margin: 10px; cursor: pointer; }"
                              "</style>"
                              "</head>"
                              "<body>"
                              "<div class=\"error\">"
                              "<h2>❌ Errore Sistema</h2>"
                              "<p>Impossibile salvare i parametri nel sistema.</p>"
                              "<p>Verificare la connessione e riprovare.</p>"
                              "<button class=\"back-btn\" onclick=\"history.back()\">Torna Indietro</button>"
                              "<button class=\"back-btn\" onclick=\"window.location.href='/'\">Pagina Principale</button>"
                              "</div>"
                              "</body>"
                              "</html>";
            
            webServer.sendHeader("Content-Type", "text/html; charset=UTF-8");
            webServer.send(500, "text/html; charset=UTF-8", errorHTML);
        }
        
        DEBUG_CRITICAL_PRINTLN("[FORM] ========== FINE SALVATAGGIO FORM ==========");
    });

    // Avvia il server
    webServer.begin();
    DEBUG_CRITICAL_PRINTLN("Server web avviato sulla porta 80");
}

/**
 * Gestisce le richieste del server web
 */
void handleWebServerRequests() {
    static unsigned long lastApiDebug = 0;
    static bool debugMessageSent = false;
    
    // Log debug ogni 30 secondi per verifica
    if (!debugMessageSent && (millis() - lastApiDebug > 30000)) {
        lastApiDebug = millis();
        debugMessageSent = true;
        DEBUG_VERBOSE_PRINTLN("🌐 WEB SERVER: handleClient() attivo - API disponibili su:");
        DEBUG_VERBOSE_PRINTLN("   - /api/sensors (dati sensori)");
        DEBUG_VERBOSE_PRINTLN("   - /api/charger/status (stato ricarica)");
        DEBUG_VERBOSE_PRINTLN("   - /api/test (test di connettività)");
    }
    
    webServer.handleClient();
    dnsServer.processNextRequest();
}

String buildDashboardHTML() {
    // Ottieni i dati dalla cache invece di fare letture dirette
    SensorCache cachedData = SensorCacheManager::getFreshData(2000);
    
    String html = "";
    
    // Sezione letture sensori
    html += "<div class='card sensor-readings'>";
    html += "<h2 class='card-title'>📊 Letture Sensori</h2>";
    
    // === SEZIONE TENSIONI E CORRENTE (4 COLONNE) ===
    html += "<h3 style='color: var(--primary-color); margin: 20px 0 15px 0;'>⚡ Tensioni e Corrente</h3>";
    html += "<div class='voltage-current-grid'>";
    
    // Tensione batteria
    html += "<div class='reading-item'>";
    html += "<div class='reading-icon'>🔋</div>";
    html += "<div class='reading-label'>Tensione Batteria</div>";
    html += "<div class='reading-value' id='battery-voltage'>";
    if (cachedData.adcValid) {
        html += String(cachedData.batteryVoltage, 1) + " V";
    } else {
        html += "-- V";
    }
    html += "</div>";
    html += "<canvas id='batteryChart' class='mini-chart'></canvas>";
    html += "</div>";
    
    // Corrente
    html += "<div class='reading-item'>";
    html += "<div class='reading-icon'>⚡</div>";
    html += "<div class='reading-label'>Corrente</div>";
    html += "<div class='reading-value' id='current'>";
    if (cachedData.adcValid) {
        html += String(cachedData.current, 1) + " A";
    } else {
        html += "-- A";
    }
    html += "</div>";
    html += "<canvas id='currentChart' class='mini-chart'></canvas>";
    html += "</div>";
    
    // Tensione pannello solare
    html += "<div class='reading-item'>";
    html += "<div class='reading-icon'>☀️</div>";
    html += "<div class='reading-label'>Pannello Solare</div>";
    html += "<div class='reading-value' id='solar-voltage'>";
    if (cachedData.adcValid) {
        html += String(cachedData.solarVoltage, 1) + " V";
    } else {
        html += "-- V";
    }
    html += "</div>";
    html += "<canvas id='solarChart' class='mini-chart'></canvas>";
    html += "</div>";
    
    // Tensione supercondensatori
    html += "<div class='reading-item'>";
    html += "<div class='reading-icon'>🔋</div>";
    html += "<div class='reading-label'>Supercondensatori</div>";
    html += "<div class='reading-value' id='supercap-voltage'>";
    if (cachedData.adcValid) {
        html += String(cachedData.supercapVoltage, 1) + " V";
    } else {
        html += "-- V";
    }
    html += "</div>";
    html += "<canvas id='supercapChart' class='mini-chart'></canvas>";
    html += "</div>";
    
    html += "</div>"; // Fine voltage-current-grid
    
    // === SEZIONE CAPACITÀ SUPERCAP ===
    html += "<h3 style='color: var(--primary-color); margin: 30px 0 15px 0;'>🔧 Parametri Supercap</h3>";
    html += "<div class='capacitance-grid'>";
    
    // Capacità calcolata
    html += "<div class='reading-item'>";
    html += "<div class='reading-icon'>📊</div>";
    html += "<div class='reading-label'>Capacità Calcolata</div>";
    html += "<div class='reading-value' id='capacitance'>";
    html += "-- F"; // Verrà aggiornato via JavaScript
    html += "</div>";
    html += "<div class='reading-info' style='font-size: 0.8rem; color: var(--text-secondary); margin-top: 5px;'>";
    html += "Stima in tempo reale";
    html += "</div>";
    html += "</div>";
    
    html += "</div>"; // Fine capacitance-grid
    
    // === SEZIONE TEMPERATURE (3 COLONNE) ===
    html += "<h3 style='color: var(--primary-color); margin: 30px 0 15px 0;'>🌡️ Temperature</h3>";
    html += "<div class='temperature-grid'>";
    
    // Temperatura 1
    html += "<div class='reading-item'>";
    html += "<div class='reading-icon'>🌡️</div>";
    html += "<div class='reading-label'>Temperatura 1</div>";
    html += "<div class='reading-value' id='temp0'>";
    if (cachedData.tempValid && cachedData.temperatures.size() > 0 && !isnan(cachedData.temperatures[0])) {
        html += String(cachedData.temperatures[0], 1) + " °C";
    } else {
        html += "--";
    }
    html += "</div>";
    html += "<canvas id='temp1Chart' class='mini-chart'></canvas>";
    html += "</div>";
    
    // Temperatura 2
    html += "<div class='reading-item'>";
    html += "<div class='reading-icon'>🌡️</div>";
    html += "<div class='reading-label'>Temperatura 2</div>";
    html += "<div class='reading-value' id='temp1'>";
    if (cachedData.tempValid && cachedData.temperatures.size() > 1 && !isnan(cachedData.temperatures[1])) {
        html += String(cachedData.temperatures[1], 1) + " °C";
    } else {
        html += "--";
    }
    html += "</div>";
    html += "<canvas id='temp2Chart' class='mini-chart'></canvas>";
    html += "</div>";
    
    // Temperatura 3 (se disponibile)
    html += "<div class='reading-item'>";
    html += "<div class='reading-icon'>🌡️</div>";
    html += "<div class='reading-label'>Temperatura 3</div>";
    html += "<div class='reading-value' id='temp2'>";
    if (cachedData.tempValid && cachedData.temperatures.size() > 2 && !isnan(cachedData.temperatures[2])) {
        html += String(cachedData.temperatures[2], 1) + " °C";
    } else {
        html += "--";
    }
    html += "</div>";
    html += "<canvas id='temp3Chart' class='mini-chart'></canvas>";
    html += "</div>";
    
    html += "</div>"; // Fine temperature-grid
    
    // Timestamp ultimo aggiornamento e statistiche cache
    html += "<div style='text-align: center; margin-top: 20px; color: var(--text-secondary); font-size: 0.9rem;'>";
    html += "Ultimo aggiornamento: <span id='last-update-time'>--:--:--</span><br>";
    if (cachedData.adcValid || cachedData.tempValid) {
        html += "<small>Cache: ADC ";
        html += cachedData.adcValid ? String(millis() - cachedData.lastUpdate) + "ms" : "N/A";
        html += " | Temp ";
        html += cachedData.tempValid ? String(millis() - cachedData.lastTempUpdate) + "ms" : "N/A";
        html += "</small>";
    }
    html += "</div>";
    
    html += "</div>"; // Fine card sensor-readings
    
    return html;
}