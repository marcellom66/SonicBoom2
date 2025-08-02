/**
 * @file script.js
 * @brief Script principale per l'interfaccia web del sistema SonicBoom
 * @author Sistema SonicBoom
 * @version 1.0.0
 */

/**
 * @brief Sistema semplificato di prevenzione errori
 * Versione ottimizzata per performance migliori
 */
(function() {
    'use strict';
    
    // Prevenzione ridefinizione custom elements
    const originalDefine = window.customElements.define;
    window.customElements.define = function(name, constructor, options) {
        if (!window.customElements.get(name)) {
            return originalDefine.call(this, name, constructor, options);
        }
    };
    
    console.log('[INIT] Sistema protezione attivato');
})();

/**
 * @defgroup Config Configurazione
 * @brief Configurazioni di base per l'applicazione web
 * @{
 */

/**
 * @brief Configurazione dell'applicazione
 * 
 * Contiene i parametri di configurazione principali dell'applicazione
 * come endpoint WebSocket, intervalli di aggiornamento e timeout.
 */
const CONFIG = {
    /** @brief Endpoint WebSocket, si adatta automaticamente all'host corrente */
    wsEndpoint: `ws://${window.location.hostname}/ws`,
    
    /** @brief Intervallo di riconnessione ottimizzato (ms) */
    reconnectInterval: 15000,
    
    /** @brief Intervallo di aggiornamento dell'uptime ottimizzato (ms) */
    uptimeInterval: 5000,
    
    /** @brief Timeout ottimizzato per feedback (ms) */
    saveFeedbackTimeout: 2000,
    
    /** @brief Intervalli ottimali basati su test performance ESP32-C6 */
    sensorUpdate: 12000,      // 12 secondi - dati sensori real-time
    statusUpdate: 20000,      // 20 secondi - stato sistema
    keepAlive: 60000,         // 60 secondi - keep-alive ping
    infoUpdate: 120000,       // 2 minuti - informazioni statiche
    requestTimeout: 30000     // 30 secondi - timeout richieste
};

/** @} */ // Fine del gruppo Config

/**
 * @defgroup UserInterface Interfaccia Utente
 * @brief Componenti di gestione dell'interfaccia utente
 * @{
 */

/**
 * @class SonicBoomApp
 * @brief Classe principale per la gestione dell'applicazione
 * 
 * Questa classe gestisce l'intera applicazione del sistema SonicBoom,
 * inclusa la comunicazione WebSocket con il backend, l'aggiornamento
 * dell'interfaccia utente e la gestione dei comandi dell'utente.
 */
class SonicBoomApp {
    /**
     * @brief Costruttore della classe SonicBoomApp
     * 
     * Inizializza i riferimenti agli elementi DOM, i valori di sistema,
     * e avvia i vari componenti dell'applicazione.
     */
    constructor() {
        /**
         * @brief Riferimenti agli elementi DOM principali dell'interfaccia
         */
        this.elements = {
            connectionIndicator: document.querySelector('.indicator'),
            connectionStatus: document.querySelector('#connection-status'),
            systemState: document.querySelector('#system-state'),
            uptime: document.querySelector('#uptime'),
            
            // Letture elettriche
            voltage: document.querySelector('#voltage-value'),
            current: document.querySelector('#current-value'),
            power: document.querySelector('#power-value'),
            
            // Letture temperatura
            temperatures: {
                input: document.querySelector('#temp-input-value'),
                output: document.querySelector('#temp-output-value'),
                ambient: document.querySelector('#temp-ambient-value'),
                transformer: document.querySelector('#temp-transformer-value')
            },
            
            // Controlli dei limiti
            currentLimit: document.querySelector('#current-limit'),
            currentLimitValue: document.querySelector('#current-limit-value'),
            voltageLimit: document.querySelector('#voltage-limit'),
            voltageLimitValue: document.querySelector('#voltage-limit-value'),
            
            // Pulsanti di selezione
            sourceButtons: document.querySelectorAll('.source-btn'),
            modeButtons: document.querySelectorAll('.mode-btn'),
            
            // Pulsanti di azione
            startButton: document.querySelector('#start-btn'),
            stopButton: document.querySelector('#stop-btn'),
            emergencyButton: document.querySelector('#emergency-btn')
        };
        
        /**
         * @brief Valori attuali del sistema
         * 
         * Contiene lo stato corrente del sistema, le letture e i limiti.
         * Questi valori vengono aggiornati tramite i messaggi WebSocket
         * ricevuti dal backend.
         */
        this.systemValues = {
            state: 'idle',
            uptime: 0,
            source: 'amp1',
            mode: 'normal',
            limits: {
                current: 0,
                voltage: 0
            },
            readings: {
                voltage: 0,
                current: 0,
                power: 0,
                temperatures: {
                    input: 0,
                    output: 0,
                    ambient: 0,
                    transformer: 0
                }
            }
        };
        
        /** @brief Riferimento alla connessione WebSocket */
        this.socket = null;
        
        /** @brief Timer per la riconnessione e l'uptime */
        this.reconnectTimer = null;
        this.uptimeTimer = null;
        
        // Inizializzazione dell'applicazione
        this.init();
    }
    
    /**
     * @brief Inizializzazione dell'applicazione
     * 
     * Configura tutti i componenti dell'applicazione e avvia la connessione
     * con il backend tramite WebSocket.
     */
    init() {
        // Inizializza i controlli dell'interfaccia
        this.initControls();
        
        // Aggiorna lo stato dei pulsanti sorgente in base alla sorgente attiva
        fetch('/api/status')
            .then(response => response.json())
            .then(data => {
                const active = data.activeSource;
                this.setActiveSource(active);
            })
            .catch(() => {/* Ignora errori, fallback su default */});
        
        // Avvia la connessione WebSocket
        this.connectWebSocket();
        
        // Inizializza il timer dell'uptime
        this.startUptimeTimer();
        
        // Aggiorna l'interfaccia con i valori iniziali
        this.updateUI();
    }
    
    /**
     * @brief Inizializza i controlli dell'interfaccia utente
     * 
     * Configura i listener degli eventi per tutti i controlli dell'interfaccia
     * utente, inclusi slider, pulsanti e selettori.
     */
    initControls() {
        // Inizializza slider corrente
        this.elements.currentLimit.addEventListener('input', (e) => {
            const value = e.target.value;
            this.elements.currentLimitValue.textContent = `${value} A`;
            this.systemValues.limits.current = parseFloat(value);
            this.sendCommand('setCurrentLimit', value);
        });
        
        // Inizializza slider tensione
        this.elements.voltageLimit.addEventListener('input', (e) => {
            const value = e.target.value;
            this.elements.voltageLimitValue.textContent = `${value} V`;
            this.systemValues.limits.voltage = parseFloat(value);
            this.sendCommand('setVoltageLimit', value);
        });
        
        // Inizializza pulsanti sorgente
        this.elements.sourceButtons.forEach(button => {
            button.addEventListener('click', () => {
                const source = button.dataset.source;
                console.log(`[DEBUG] Click su sorgente: ${source}`);

                // Invia richiesta POST REST per cambiare sorgente
                fetch('/api/source', {
                    method: 'POST',
                    headers: { 'Content-Type': 'application/json' },
                    body: JSON.stringify({ source })
                })
                .then(response => {
                    console.log('[DEBUG] Risposta HTTP ricevuta:', response);
                    return response.json();
                })
                .then(data => {
                    console.log('[DEBUG] Risposta JSON:', data);
                    if (data.result) {
                this.setActiveSource(source);
                        showMessage(`Sorgente attivata: ${source}`, 'success');
                    } else {
                        showMessage('Errore nell\'attivazione della sorgente', 'error');
                    }
                })
                .catch((err) => {
                    console.error('[DEBUG] Errore fetch /api/source:', err);
                    showMessage('Errore di comunicazione con il dispositivo', 'error');
                });
            });
        });
        
        // Inizializza pulsanti modalità
        this.elements.modeButtons.forEach(button => {
            button.addEventListener('click', () => {
                const mode = button.dataset.mode;
                this.setActiveMode(mode);
                this.sendCommand('setMode', mode);
            });
        });
        
        // Inizializza pulsante di avvio
        this.elements.startButton.addEventListener('click', () => {
            this.sendCommand('start');
        });
        
        // Inizializza pulsante di arresto
        this.elements.stopButton.addEventListener('click', () => {
            this.sendCommand('stop');
        });
        
        // Inizializza pulsante di emergenza
        this.elements.emergencyButton.addEventListener('click', () => {
            this.sendCommand('emergency');
        });
    }
    
    /**
     * Gestisce la connessione WebSocket con il server
     */
    connectWebSocket() {
        // Pulisce eventuali timer di riconnessione precedenti
        if (this.reconnectTimer) {
            clearTimeout(this.reconnectTimer);
        }
        
        try {
            // Imposta indicatore su "connessione in corso"
            this.updateConnectionStatus('connecting');
            
            // Crea una nuova connessione WebSocket
            this.socket = new WebSocket(CONFIG.wsEndpoint);
            
            // Gestisce l'apertura della connessione
            this.socket.onopen = () => {
                this.updateConnectionStatus('connected');
                console.log('WebSocket connesso');
                
                // Richiedi lo stato corrente del sistema
                this.sendCommand('getStatus');
            };
            
            // Gestisce i messaggi in arrivo
            this.socket.onmessage = (event) => {
                try {
                    // Parsing del messaggio JSON
                    const data = JSON.parse(event.data);
                    this.handleMessage(data);
                } catch (error) {
                    console.error('Errore nel parsing del messaggio:', error);
                }
            };
            
            // Gestisce la chiusura della connessione
            this.socket.onclose = () => {
                this.updateConnectionStatus('disconnected');
                console.log('WebSocket disconnesso, riconnessione in corso...');
                
                // Programma una riconnessione
                this.reconnectTimer = setTimeout(() => {
                    this.connectWebSocket();
                }, CONFIG.reconnectInterval);
            };
            
            // Gestisce gli errori di connessione
            this.socket.onerror = (error) => {
                console.error('Errore WebSocket:', error);
                this.socket.close();
            };
            
        } catch (error) {
            console.error('Errore nella creazione del WebSocket:', error);
            this.updateConnectionStatus('disconnected');
            
            // Programma una riconnessione
            this.reconnectTimer = setTimeout(() => {
                this.connectWebSocket();
            }, CONFIG.reconnectInterval);
        }
    }
    
    /**
     * Gestisce i messaggi ricevuti dal server
     * @param {Object} data - I dati ricevuti dal server
     */
    handleMessage(data) {
        if (!data || !data.type) return;
        
        switch (data.type) {
            case 'status':
                // Aggiorna lo stato del sistema
                this.updateSystemStatus(data);
                break;
                
            case 'readings':
                // Aggiorna le letture in tempo reale
                this.updateReadings(data);
                break;
                
            case 'alert':
                // Gestisce gli alert dal sistema
                this.showAlert(data.message, data.level);
                break;
                
            default:
                console.log('Messaggio non gestito:', data);
        }
    }
    
    /**
     * Invia un comando al server
     * @param {string} command - Il comando da inviare
     * @param {*} value - Il valore opzionale da inviare con il comando
     */
    sendCommand(command, value = null) {
        if (!this.socket || this.socket.readyState !== WebSocket.OPEN) {
            console.error('WebSocket non connesso, impossibile inviare il comando');
            return;
        }
        
        // Prepara il messaggio
        const message = {
            command,
            value
        };
        
        // Invia il messaggio come stringa JSON
        this.socket.send(JSON.stringify(message));
    }
    
    /**
     * Aggiorna lo stato del sistema con i dati ricevuti
     * @param {Object} data - I dati di stato ricevuti
     */
    updateSystemStatus(data) {
        if (!data.status) return;
        
        // Aggiorna i valori di sistema
        this.systemValues.state = data.status.state || 'idle';
        this.systemValues.uptime = data.status.uptime || 0;
        this.systemValues.source = data.status.source || 'amp1';
        this.systemValues.mode = data.status.mode || 'normal';
        
        // Aggiorna i limiti
        if (data.status.limits) {
            this.systemValues.limits.current = data.status.limits.current || 0;
            this.systemValues.limits.voltage = data.status.limits.voltage || 0;
        }
        
        // Aggiorna l'interfaccia
        this.updateUI();
    }
    
    /**
     * Aggiorna le letture in tempo reale
     * @param {Object} data - I dati delle letture
     */
    updateReadings(data) {
        if (!data.readings) return;
        
        // Aggiorna i valori elettrici
        if (data.readings.electrical) {
            this.systemValues.readings.voltage = data.readings.electrical.voltage || 0;
            this.systemValues.readings.current = data.readings.electrical.current || 0;
            this.systemValues.readings.power = data.readings.electrical.power || 0;
        }
        
        // Aggiorna le temperature
        if (data.readings.temperatures) {
            this.systemValues.readings.temperatures.input = data.readings.temperatures.input || 0;
            this.systemValues.readings.temperatures.output = data.readings.temperatures.output || 0;
            this.systemValues.readings.temperatures.ambient = data.readings.temperatures.ambient || 0;
            this.systemValues.readings.temperatures.transformer = data.readings.temperatures.transformer || 0;
        }
        
        // Aggiorna l'interfaccia solo per le letture
        this.updateReadingsUI();
    }
    
    /**
     * Aggiorna lo stato della connessione
     * @param {string} status - Lo stato della connessione ('connected', 'connecting', 'disconnected')
     */
    updateConnectionStatus(status) {
        // Rimuove tutte le classi di stato
        this.elements.connectionIndicator.classList.remove('connected', 'connecting');
        
        // Aggiorna il testo dello stato
        switch (status) {
            case 'connected':
                this.elements.connectionStatus.textContent = 'Connesso';
                this.elements.connectionIndicator.classList.add('connected');
                break;
            case 'connecting':
                this.elements.connectionStatus.textContent = 'Connessione...';
                this.elements.connectionIndicator.classList.add('connecting');
                break;
            case 'disconnected':
                this.elements.connectionStatus.textContent = 'Disconnesso';
                break;
        }
    }
    
    /**
     * Avvia il timer per l'aggiornamento dell'uptime
     */
    startUptimeTimer() {
        if (this.uptimeTimer) {
            clearInterval(this.uptimeTimer);
        }
        
        this.uptimeTimer = setInterval(() => {
            if (this.systemValues.state !== 'idle' && this.systemValues.state !== 'error') {
                // Incrementa l'uptime solo se il sistema è attivo
                this.systemValues.uptime += 1;
                this.updateUptimeDisplay();
            }
        }, CONFIG.uptimeInterval);
    }
    
    /**
     * Formatta l'uptime in un formato leggibile
     * @returns {string} - L'uptime formattato
     */
    formatUptime() {
        const seconds = this.systemValues.uptime;
        const hours = Math.floor(seconds / 3600);
        const minutes = Math.floor((seconds % 3600) / 60);
        const remainingSeconds = seconds % 60;
        
        return `${hours.toString().padStart(2, '0')}:${minutes.toString().padStart(2, '0')}:${remainingSeconds.toString().padStart(2, '0')}`;
    }
    
    /**
     * Aggiorna il display dell'uptime
     */
    updateUptimeDisplay() {
        this.elements.uptime.textContent = this.formatUptime();
    }
    
    /**
     * @brief Imposta la sorgente attiva nell'interfaccia
     * 
     * Aggiorna visivamente quale sorgente è attualmente selezionata
     * aggiungendo/rimuovendo classi CSS appropriate.
     * 
     * @param {string} source - La sorgente da impostare come attiva ('amp1' o 'amp2')
     */
    setActiveSource(source) {
        this.elements.sourceButtons.forEach(button => {
            button.classList.remove('active');
            if (button.dataset.source === source) {
                button.classList.add('active');
            }
        });
    }
    
    /**
     * @brief Imposta la modalità attiva nell'interfaccia
     * 
     * Aggiorna visivamente quale modalità è attualmente selezionata
     * aggiungendo/rimuovendo classi CSS appropriate.
     * 
     * @param {string} mode - La modalità da impostare come attiva ('normal', ecc.)
     */
    setActiveMode(mode) {
        this.elements.modeButtons.forEach(button => {
            button.classList.remove('active');
            if (button.dataset.mode === mode) {
                button.classList.add('active');
            }
        });
    }
    
    /**
     * Aggiorna l'interfaccia completa con i valori attuali
     */
    updateUI() {
        // Aggiorna lo stato del sistema
        this.elements.systemState.textContent = this.translateState(this.systemValues.state);
        
        // Aggiorna l'uptime
        this.updateUptimeDisplay();
        
        // Aggiorna i controlli dei limiti
        this.elements.currentLimit.value = this.systemValues.limits.current;
        this.elements.currentLimitValue.textContent = `${this.systemValues.limits.current} A`;
        this.elements.voltageLimit.value = this.systemValues.limits.voltage;
        this.elements.voltageLimitValue.textContent = `${this.systemValues.limits.voltage} V`;
        
        // Imposta la sorgente attiva
        this.setActiveSource(this.systemValues.source);
        
        // Imposta la modalità attiva
        this.setActiveMode(this.systemValues.mode);
        
        // Aggiorna le letture
        this.updateReadingsUI();
    }
    
    /**
     * Aggiorna solo le parti dell'interfaccia relative alle letture
     */
    updateReadingsUI() {
        // Aggiorna le letture elettriche
        this.elements.voltage.textContent = `${this.systemValues.readings.voltage.toFixed(1)} V`;
        this.elements.current.textContent = `${this.systemValues.readings.current.toFixed(2)} A`;
        this.elements.power.textContent = `${this.systemValues.readings.power.toFixed(0)} W`;
        
        // Aggiorna le temperature
        this.elements.temperatures.input.textContent = `${this.systemValues.readings.temperatures.input.toFixed(1)} °C`;
        this.elements.temperatures.output.textContent = `${this.systemValues.readings.temperatures.output.toFixed(1)} °C`;
        this.elements.temperatures.ambient.textContent = `${this.systemValues.readings.temperatures.ambient.toFixed(1)} °C`;
        this.elements.temperatures.transformer.textContent = `${this.systemValues.readings.temperatures.transformer.toFixed(1)} °C`;
        
        // Applica classi per valori di avviso o errore
        this.updateReadingAlertClasses();
    }
    
    /**
     * @brief Applica classi CSS per valori di avviso o errore
     * 
     * Analizza i valori delle temperature e applica classi di avviso
     * o errore quando vengono superati determinati livelli di soglia.
     * Questo permette di evidenziare valori critici nell'interfaccia.
     */
    updateReadingAlertClasses() {
        // Rimuove classi esistenti
        this.elements.temperatures.input.classList.remove('warning-value', 'error-value');
        this.elements.temperatures.output.classList.remove('warning-value', 'error-value');
        this.elements.temperatures.transformer.classList.remove('warning-value', 'error-value');
        
        // Aggiungi classi di avviso per temperature elevate
        if (this.systemValues.readings.temperatures.input > 60) {
            this.elements.temperatures.input.classList.add('warning-value');
        }
        if (this.systemValues.readings.temperatures.input > 80) {
            this.elements.temperatures.input.classList.add('error-value');
        }
        
        if (this.systemValues.readings.temperatures.output > 60) {
            this.elements.temperatures.output.classList.add('warning-value');
        }
        if (this.systemValues.readings.temperatures.output > 80) {
            this.elements.temperatures.output.classList.add('error-value');
        }
        
        if (this.systemValues.readings.temperatures.transformer > 50) {
            this.elements.temperatures.transformer.classList.add('warning-value');
        }
        if (this.systemValues.readings.temperatures.transformer > 70) {
            this.elements.temperatures.transformer.classList.add('error-value');
        }
    }
    
    /**
     * @brief Traduce lo stato del sistema in italiano
     * 
     * Converte le chiavi di stato in inglese in messaggi in italiano
     * più comprensibili per l'utente finale.
     * 
     * @param {string} state - Lo stato da tradurre (valore in inglese)
     * @returns {string} - Lo stato tradotto in italiano
     */
    translateState(state) {
        const translations = {
            'idle': 'Inattivo',
            'running': 'In esecuzione',
            'error': 'Errore',
            'warning': 'Avviso',
            'emergency': 'Emergenza'
        };
        
        return translations[state] || state;
    }
    
    /**
     * @brief Mostra un alert all'utente
     * 
     * Visualizza un messaggio di alert all'utente con un livello
     * di severità appropriato (info, warning, error).
     * 
     * @param {string} message - Il messaggio da mostrare
     * @param {string} level - Il livello dell'alert ('info', 'warning', 'error')
     */
    showAlert(message, level = 'info') {
        // Implementazione semplice di un alert
        alert(`${level.toUpperCase()}: ${message}`);
    }
}

/** @} */ // Fine del gruppo UserInterface

/**
 * @defgroup Initialization Inizializzazione
 * @brief Inizializzazione dell'applicazione
 * @{
 */

/**
 * @brief Inizializza l'applicazione quando il DOM è caricato
 * 
 * Crea una nuova istanza dell'applicazione SonicBoomApp e la assegna
 * a una variabile globale per facilitare l'accesso dalla console.
 */
document.addEventListener('DOMContentLoaded', () => {
    // Previeni inizializzazione multipla
    if (window.app) {
        console.warn('[DEBUG] App già inizializzata, skip reinizializzazione');
        return;
    }
    
    // Crea una nuova istanza dell'applicazione
    window.app = new SonicBoomApp();
});

/** @} */ // Fine del gruppo Initialization

/**
 * Gestione aggiornamento OTA
 */
document.addEventListener('DOMContentLoaded', function() {
    // Previeni inizializzazione multipla del gestore OTA
    if (window.otaManagerInitialized) {
        console.warn('[DEBUG] Gestore OTA già inizializzato, skip reinizializzazione');
        return;
    }
    window.otaManagerInitialized = true;
    
    // Elementi UI OTA
    const uploadButton = document.getElementById('upload-btn');
    const firmwareFileInput = document.getElementById('firmware-file');
    const otaStatus = document.getElementById('ota-status');
    const progressBar = document.getElementById('ota-progress-bar');
    const firmwareVersion = document.getElementById('firmware-version');
    
    // Versione attuale mostrata all'avvio
    updateFirmwareVersion();
    
    // Evento click sul pulsante di aggiornamento
    uploadButton.addEventListener('click', function() {
        // Verifica che sia stato selezionato un file
        if (!firmwareFileInput.files.length) {
            showMessage('Seleziona un file firmware (.bin) prima di procedere', 'warning');
            return;
        }
        
        const file = firmwareFileInput.files[0];
        
        // Verifica che il file sia di tipo .bin
        if (!file.name.endsWith('.bin')) {
            showMessage('Il file deve essere in formato .bin', 'error');
            return;
        }
        
        // Conferma prima di procedere
        if (!confirm('Stai per aggiornare il firmware. Il dispositivo verrà riavviato al termine. Vuoi continuare?')) {
            return;
        }
        
        // Inizia il processo di upload
        uploadFirmware(file);
    });
    
    /**
     * Carica il firmware tramite fetch API
     */
    function uploadFirmware(file) {
        // Imposta lo stato e disabilita il pulsante
        otaStatus.textContent = 'Caricamento in corso...';
        uploadButton.disabled = true;
        
        const reader = new FileReader();
        reader.onload = function() {
            const fileContent = reader.result;
            
            // Crea una nuova richiesta XMLHttpRequest 
            // (fetch non supporta monitoraggio upload)
            const xhr = new XMLHttpRequest();
            
            // Endpoint per upload firmware (nota: questo deve essere implementato sul server)
            xhr.open('POST', '/update', true);
            
            // Monitoraggio avanzamento
            xhr.upload.onprogress = function(event) {
                if (event.lengthComputable) {
                    const percentComplete = (event.loaded / event.total) * 100;
                    updateProgress(percentComplete);
                }
            };
            
            // Gestione completamento caricamento
            xhr.onload = function() {
                if (xhr.status === 200) {
                    otaStatus.textContent = 'Upload completato. Riavvio in corso...';
                    progressBar.style.backgroundColor = 'var(--success)';
                    showMessage('Firmware aggiornato con successo! Il dispositivo si riavvierà.', 'info');
                    
                    // Attendi 5 secondi e poi prova a riconnetterti
                    setTimeout(function() {
                        checkDeviceOnline();
                    }, 5000);
                } else {
                    otaStatus.textContent = "Errore nell'aggiornamento";
                    showMessage("Errore durante l'aggiornamento del firmware: " + xhr.responseText, 'error');
                    uploadButton.disabled = false;
                }
            };
            
            // Gestione errori
            xhr.onerror = function() {
                otaStatus.textContent = 'Errore di connessione';
                showMessage("Errore di connessione durante l'upload", 'error');
                uploadButton.disabled = false;
            };
            
            // Invia i dati del file
            xhr.setRequestHeader('Content-Type', 'application/octet-stream');
            xhr.send(fileContent);
        };
        
        // Leggi il file come ArrayBuffer
        reader.readAsArrayBuffer(file);
    }
    
    /**
     * Aggiorna la barra di avanzamento
     */
    function updateProgress(percent) {
        const roundedPercent = Math.round(percent);
        progressBar.style.width = roundedPercent + '%';
        otaStatus.textContent = 'Caricamento: ' + roundedPercent + '%';
    }
    
    /**
     * Verifica che il dispositivo sia online dopo il riavvio
     */
    function checkDeviceOnline() {
        fetch('/api/status', { timeout: 5000 })
            .then(response => {
                if (response.ok) {
                    otaStatus.textContent = 'Dispositivo riavviato con successo';
                    showMessage('Connessione ristabilita. Firmware aggiornato!', 'success');
                    updateFirmwareVersion();
                    uploadButton.disabled = false;
                }
            })
            .catch(() => {
                // Riprova tra 5 secondi
                otaStatus.textContent = 'In attesa del riavvio...';
                setTimeout(checkDeviceOnline, 5000);
            });
    }
    
    /**
     * Aggiorna la versione firmware mostrata nell'interfaccia
     */
    function updateFirmwareVersion() {
        fetch('/api/info')
            .then(response => response.json())
            .then(data => {
                if (data.version) {
                    firmwareVersion.textContent = data.version;
                }
            })
            .catch(error => {
                console.error('Errore nel recupero della versione:', error);
            });
    }
});

/**
 * Mostra un messaggio all'utente
 */
function showMessage(message, type) {
    // Cerca un container esistente o creane uno nuovo
    let messageContainer = document.querySelector('.message-container');
    if (!messageContainer) {
        messageContainer = document.createElement('div');
        messageContainer.className = 'message-container';
        document.body.appendChild(messageContainer);
    }
    
    // Crea il messaggio
    const messageElement = document.createElement('div');
    messageElement.className = 'message ' + type;
    messageElement.textContent = message;
    
    // Aggiungi un pulsante di chiusura
    const closeButton = document.createElement('span');
    closeButton.className = 'close-btn';
    closeButton.innerHTML = '&times;';
    closeButton.onclick = function() {
        messageElement.remove();
    };
    
    messageElement.appendChild(closeButton);
    messageContainer.appendChild(messageElement);
    
    // Rimuovi automaticamente dopo 5 secondi
    setTimeout(function() {
        if (messageElement.parentNode) {
            messageElement.remove();
        }
    }, 5000);
}

// SonicBoom - Funzione per aggiornare la capacità calcolata
function updateCapacitance() {
    fetch('/api/sensors')
        .then(response => response.json())
        .then(data => {
            console.log('Dati API ricevuti:', data);
            
            // Aggiorna la capacità se disponibile
            if (data.capacitance !== undefined && data.capacitance !== null) {
                const capacitanceElement = document.getElementById('capacitance');
                if (capacitanceElement) {
                    capacitanceElement.textContent = data.capacitance + ' F';
                    console.log('Capacità aggiornata:', data.capacitance + ' F');
                } else {
                    console.warn('Elemento capacitance non trovato');
                }
            } else {
                const capacitanceElement = document.getElementById('capacitance');
                if (capacitanceElement) {
                    capacitanceElement.textContent = '-- F';
                }
                console.log('Capacità non disponibile dall\'API');
            }
        })
        .catch(error => {
            console.error('Errore aggiornamento capacità:', error);
        });
}

// Esporta la funzione per uso globale
window.updateCapacitance = updateCapacitance;