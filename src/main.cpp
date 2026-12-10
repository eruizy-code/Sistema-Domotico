/*
=========================================================
   MINI SISTEMA DOMOTICO - ESP32 (WIFI INTERACTIVO + WEB)
   Con corrección PWM LEDC para ventilador (GPIO 26)
=========================================================
*/

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <DHT.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ESP32Servo.h>

// ========================================================
// PINES
// ========================================================
#define PIN_DHT       4
#define TIPO_DHT      DHT11

#define PIN_LDR       34
#define PIN_PIR       13
#define PIN_REED      14

#define PIN_LED       25
#define PIN_FAN       26
#define PIN_BUZZER    27

#define PIN_SERVO     18

#define OLED_SDA      21
#define OLED_SCL      22

#define OLED_WIDTH    128
#define OLED_HEIGHT   64
#define CANAL_FAN 14
#define FREQ_FAN  25000
#define RES_FAN   8

// ========================================================
// OBJETOS
// ========================================================
WebServer server(80);
Preferences preferencias;
DHT dht(PIN_DHT, TIPO_DHT);
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
Servo servoCerradura;

// ========================================================
// VARIABLES DEL SISTEMA
// ========================================================
// Define aqui tu red WiFi (2.4 GHz) y contrasena para conectar automaticamente
const char* WIFI_SSID = "Camilo";
const char* WIFI_PASS = "123456789";

String ssidGuardado = "";
String passGuardado = "";

volatile bool banderaPIR = false;

bool movimientoDetectado = false;
bool puertaAbierta = false;
bool alarmaIntrusion = false;

// Banderas y estados de control manual
bool manualServo = false;
int anguloServoManual = 90;

bool manualLuz = false;
int pwmLuzManual = 0;

bool manualFan = false;
int pwmFanManual = 0;

bool manualBuzzer = false;
bool estadoBuzzerManual = false;

float temperatura = NAN;
float humedad = NAN;

int valorLDR = 0;
int pwmFan = 0;
int pwmLuz = 0;

unsigned long tiempoDHT = 0;
unsigned long tiempoMovimiento = 0;
unsigned long tiempoOLED = 0;
unsigned long tiempoSerial = 0;
unsigned long tiempoReconexionWiFi = 0;
bool wifiConfigurado = false;

// ========================================================
// CONFIGURACION
// ========================================================
const float TEMP_MIN_FAN = 25.0;
const float TEMP_MAX_FAN = 26.0;
const int PWM_ARRANQUE_FAN = 120;

const int UMBRAL_LDR = 1800;
const unsigned long TIEMPO_PIR_MS = 10000;

const int ANGULO_CERRADO = 90;
const int ANGULO_ABIERTO = 0;

// ========================================================
// PAGINA WEB (HTML + CSS + JS EN TIEMPO REAL)
// ========================================================
const char PAGINA_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="es">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Domótica ESP32</title>
  <style>
    body { font-family: Arial, sans-serif; background: #121212; color: #f0f0f0; margin: 0; padding: 15px; text-align: center; }
    h1 { color: #00e5ff; font-size: 1.5rem; margin-bottom: 15px; }
    .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(150px, 1fr)); gap: 12px; max-width: 700px; margin: 0 auto 20px; }
    .card { background: #1e1e1e; padding: 15px; border-radius: 10px; box-shadow: 0 4px 6px rgba(0,0,0,0.4); }
    .card h3 { margin: 0 0 8px; font-size: 0.9rem; color: #aaa; text-transform: uppercase; }
    .val { font-size: 1.4rem; font-weight: bold; color: #fff; }
    .tag { font-size: 0.75rem; color: #00e5ff; margin-top: 4px; }
    .controls { max-width: 700px; margin: 0 auto; background: #1e1e1e; padding: 15px; border-radius: 10px; }
    .ctrl-row { display: flex; justify-content: space-between; align-items: center; padding: 10px 0; border-bottom: 1px solid #333; }
    .ctrl-row:last-child { border-bottom: none; }
    button { padding: 8px 14px; border: none; border-radius: 6px; font-weight: bold; cursor: pointer; margin-left: 5px; }
    .btn-on { background: #00c853; color: #fff; }
    .btn-off { background: #d50000; color: #fff; }
    .btn-auto { background: #2979ff; color: #fff; width: 100%; padding: 12px; margin-top: 15px; font-size: 1rem; }
    .alerta { color: #ff1744 !important; }
  </style>
</head>
<body>
  <h1>PANEL DOMÓTICA ESP32</h1>

  <div class="grid">
    <div class="card"><h3>Temperatura</h3><div class="val" id="temp">-- °C</div></div>
    <div class="card"><h3>Humedad</h3><div class="val" id="hum">-- %</div></div>
    <div class="card"><h3>Luz (LDR)</h3><div class="val" id="ldr">0</div></div>
    <div class="card"><h3>Puerta</h3><div class="val" id="puerta">--</div></div>
    <div class="card"><h3>Movimiento PIR</h3><div class="val" id="pir">--</div></div>
    <div class="card"><h3>Alarma</h3><div class="val" id="alarma">--</div><div class="tag" id="modoBuz">AUTO</div></div>
    <div class="card"><h3>Tira LED</h3><div class="val" id="led">--</div><div class="tag" id="modoLed">AUTO</div></div>
    <div class="card"><h3>Ventilador</h3><div class="val" id="fan">0%</div><div class="tag" id="modoFan">AUTO</div></div>
  </div>

  <div class="controls">
    <h2 style="margin-top:0; font-size:1.1rem; color:#00e5ff;">Control Manual de Actuadores</h2>
    <div class="ctrl-row">
      <span>Tira LED 12V</span>
      <div>
        <button class="btn-on" onclick="enviarCmd('encender')">Encender</button>
        <button class="btn-off" onclick="enviarCmd('apagar')">Apagar</button>
      </div>
    </div>
    <div class="ctrl-row">
      <span>Ventilador 12V</span>
      <div>
        <button class="btn-on" onclick="enviarCmd('fan on')">Encender</button>
        <button class="btn-off" onclick="enviarCmd('fan off')">Apagar</button>
      </div>
    </div>
    <div class="ctrl-row">
      <span>Buzzer Alarma</span>
      <div>
        <button class="btn-on" onclick="enviarCmd('buzzer on')">Encender</button>
        <button class="btn-off" onclick="enviarCmd('buzzer off')">Apagar</button>
      </div>
    </div>
    <div class="ctrl-row">
      <span>Cerradura Servo (<span id="modoSrv">AUTO</span>)</span>
      <div>
        <button class="btn-on" onclick="enviarCmd('girar')">Abrir (0°)</button>
        <button class="btn-off" onclick="enviarCmd('devolver')">Cerrar (90°)</button>
      </div>
    </div>
    <button class="btn-auto" onclick="enviarCmd('auto')">RESTAURAR MODO AUTOMÁTICO (SENSORES)</button>
  </div>

  <script>
    function enviarCmd(cmd) {
      fetch('/cmd?c=' + encodeURIComponent(cmd)).then(() => actualizarDatos());
    }

    function actualizarDatos() {
      fetch('/datos')
        .then(r => r.json())
        .then(d => {
          document.getElementById('temp').innerText = d.temp;
          document.getElementById('hum').innerText = d.hum;
          document.getElementById('ldr').innerText = d.ldr;
          document.getElementById('puerta').innerText = d.puerta;
          document.getElementById('pir').innerText = d.pir;

          const elAlarma = document.getElementById('alarma');
          elAlarma.innerText = d.alarma;
          elAlarma.className = d.alarma === 'ACTIVA' ? 'val alerta' : 'val';

          document.getElementById('led').innerText = d.led;
          document.getElementById('fan').innerText = d.fan + '%';

          document.getElementById('modoLed').innerText = d.mLed;
          document.getElementById('modoFan').innerText = d.mFan;
          document.getElementById('modoBuz').innerText = d.mBuz;
          document.getElementById('modoSrv').innerText = d.mSrv;
        });
    }

    setInterval(actualizarDatos, 1000);
    window.onload = actualizarDatos;
  </script>
</body>
</html>
)rawliteral";

// ========================================================
// FUNCION PARA PREGUNTAR WIFI POR MONITOR SERIAL
// ========================================================
String leerLineaSerial(unsigned long tiempoEsperaMs) {
  unsigned long inicio = millis();
  String texto = "";
  while (millis() - inicio < tiempoEsperaMs) {
    if (Serial.available() > 0) {
      texto = Serial.readStringUntil('\n');
      texto.trim();
      return texto;
    }
    delay(10);
  }
  return "";
}

void configurarWiFiInteractivo() {
  // Asegura modo estacion limpio y sin bloqueo de reconexion previa
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false);
  WiFi.setAutoReconnect(true);

  // Usa las credenciales definidas directamente en el codigo (si estan configuradas)
  String ssidDirecto = String(WIFI_SSID);
  String passDirecto = String(WIFI_PASS);
  ssidDirecto.trim();

  if (ssidDirecto.length() > 0 && ssidDirecto != "TU_NOMBRE_DE_WIFI") {
    ssidGuardado = ssidDirecto;
    passGuardado = passDirecto;
    wifiConfigurado = true;
    Serial.println("\n==========================================");
    Serial.print("Conectando directamente a WiFi: ");
    Serial.println(ssidGuardado);
  } else {
    preferencias.begin("wifi-config", false);
    ssidGuardado = preferencias.getString("ssid", "");
    passGuardado = preferencias.getString("pass", "");

    while (Serial.available() > 0) Serial.read();

    Serial.println("\n==========================================");
    if (ssidGuardado.length() > 0) {
      Serial.print("Red guardada encontrada: ");
      Serial.println(ssidGuardado);
      Serial.println("Escribe un NUEVO nombre de WiFi en los proximos 10 segundos para cambiarla,");
      Serial.println("o no escribas nada para conectarte a la red guardada...");
    } else {
      Serial.println("No hay red WiFi guardada.");
      Serial.println("Escribe el NOMBRE de tu red WiFi (2.4GHz) y presiona Enter:");
    }

    unsigned long espera = (ssidGuardado.length() > 0) ? 10000 : 60000;
    String nuevoSSID = leerLineaSerial(espera);

    if (nuevoSSID.length() > 0) {
      ssidGuardado = nuevoSSID;
      Serial.print("Nombre recibido: ");
      Serial.println(ssidGuardado);

      Serial.println("Ahora escribe la CONTRASENA del WiFi y presiona Enter (si es abierta escribe SIN):");
      String nuevoPass = leerLineaSerial(60000);
      if (nuevoPass == "SIN" || nuevoPass == "sin") {
        passGuardado = "";
      } else {
        passGuardado = nuevoPass;
      }

      preferencias.putString("ssid", ssidGuardado);
      preferencias.putString("pass", passGuardado);
      Serial.println("Datos guardados en memoria!");
    }
    preferencias.end();

    if (ssidGuardado.length() == 0) {
      wifiConfigurado = false;
      Serial.println("No se ingreso ningun WiFi. Continuando sin internet.");
      return;
    }

    wifiConfigurado = true;
    Serial.print("Conectando a: ");
    Serial.println(ssidGuardado);
  }

  WiFi.begin(ssidGuardado.c_str(), passGuardado.c_str());
  int intentos = 0;
  while (WiFi.status() != WL_CONNECTED && intentos < 40) {
    delay(500);
    Serial.print(".");
    intentos++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n¡WiFi CONECTADO!");
    Serial.print("Abre en tu navegador: http://");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nError al conectar inicialmente. Reintentando en segundo plano...");
    Serial.println("Revisa: 1) Red 2.4 GHz (no 5 GHz), 2) Nombre/contrasena exactos, 3) Escribe 'wifi' para reconfigurar.");
  }
}

// Reintenta conectar en segundo plano sin congelar el bucle principal
void mantenerConexionWiFi() {
  if (!wifiConfigurado || ssidGuardado.length() == 0) return;

  if (WiFi.status() != WL_CONNECTED) {
    unsigned long ahora = millis();
    if (ahora - tiempoReconexionWiFi >= 10000) {
      tiempoReconexionWiFi = ahora;
      Serial.print("[WiFi] Reintentando conexion a '");
      Serial.print(ssidGuardado);
      Serial.println("'...");
      WiFi.disconnect();
      WiFi.begin(ssidGuardado.c_str(), passGuardado.c_str());
    }
  }
}

// ========================================================
// INTERRUPCION PIR
// ========================================================
void IRAM_ATTR detectarPIR() {
  banderaPIR = true;
}

// ========================================================
// PROCESAR COMANDOS (SERIAL Y WEB)
// ========================================================
void ejecutarComando(String comando) {
  comando.trim();
  String cmdMin = comando;
  cmdMin.toLowerCase();

  if (cmdMin == "wifi") {
    configurarWiFiInteractivo();
  }
  else if (cmdMin == "girar") {
    manualServo = true;
    anguloServoManual = ANGULO_ABIERTO;
    Serial.println(">> COMANDO: Servo GIRADO (0 grados)");
  }
  else if (cmdMin == "devolver") {
    manualServo = true;
    anguloServoManual = ANGULO_CERRADO;
    Serial.println(">> COMANDO: Servo DEVUELTO (90 grados)");
  }
  else if (cmdMin == "encender") {
    manualLuz = true;
    pwmLuzManual = 255;
    Serial.println(">> COMANDO: Tira LED ENCENDIDA (Manual)");
  }
  else if (cmdMin == "apagar") {
    manualLuz = true;
    pwmLuzManual = 0;
    Serial.println(">> COMANDO: Tira LED APAGADA (Manual)");
  }
  else if (cmdMin == "fan on") {
    manualFan = true;
    pwmFanManual = 255;
    Serial.println(">> COMANDO: Ventilador ENCENDIDO (Manual)");
  }
  else if (cmdMin == "fan off") {
    manualFan = true;
    pwmFanManual = 0;
    Serial.println(">> COMANDO: Ventilador APAGADO (Manual)");
  }
  else if (cmdMin == "buzzer on") {
    manualBuzzer = true;
    estadoBuzzerManual = true;
    Serial.println(">> COMANDO: Buzzer ENCENDIDO (Manual)");
  }
  else if (cmdMin == "buzzer off") {
    manualBuzzer = true;
    estadoBuzzerManual = false;
    Serial.println(">> COMANDO: Buzzer APAGADO (Manual)");
  }
  else if (cmdMin == "auto") {
    manualServo = false;
    manualLuz = false;
    manualFan = false;
    manualBuzzer = false;
    Serial.println(">> COMANDO: Modo AUTOMATICO restaurado");
  }
  else if (comando.length() > 0) {
    Serial.print(">> Comando no valido: ");
    Serial.println(comando);
  }
}

void leerComandosSerial() {
  if (Serial.available() > 0) {
    String comando = Serial.readStringUntil('\n');
    ejecutarComando(comando);
  }
}

// ========================================================
// RUTAS DEL SERVIDOR WEB
// ========================================================
void handleRoot() {
  server.send_P(200, "text/html", PAGINA_HTML);
}

void handleDatos() {
  String json = "{";
  json += "\"temp\":\"" + (isnan(temperatura) ? String("--") : String(temperatura, 1) + " °C") + "\",";
  json += "\"hum\":\"" + (isnan(humedad) ? String("--") : String(humedad, 0) + " %") + "\",";
  json += "\"ldr\":" + String(valorLDR) + ",";
  json += "\"puerta\":\"" + String(puertaAbierta ? "ABIERTA" : "CERRADA") + "\",";
  json += "\"pir\":\"" + String(movimientoDetectado ? "DETECTADO" : "NO") + "\",";
  json += "\"alarma\":\"" + String(alarmaIntrusion ? "ACTIVA" : "NORMAL") + "\",";
  json += "\"led\":\"" + String(pwmLuz > 0 ? "ENCENDIDA" : "APAGADA") + "\",";
  json += "\"fan\":" + String(map(pwmFan, 0, 255, 0, 100)) + ",";
  json += "\"mLed\":\"" + String(manualLuz ? "MANUAL" : "AUTO") + "\",";
  json += "\"mFan\":\"" + String(manualFan ? "MANUAL" : "AUTO") + "\",";
  json += "\"mBuz\":\"" + String(manualBuzzer ? "MANUAL" : "AUTO") + "\",";
  json += "\"mSrv\":\"" + String(manualServo ? "MANUAL" : "AUTO") + "\"";
  json += "}";
  server.send(200, "application/json", json);
}

void handleCmd() {
  if (server.hasArg("c")) {
    ejecutarComando(server.arg("c"));
  }
  server.send(200, "text/plain", "OK");
}

// ========================================================
// LECTURA DE SENSORES
// ========================================================
void leerDHT() {
  if (millis() - tiempoDHT >= 2000) {
    tiempoDHT = millis();
    float h = dht.readHumidity();
    float t = dht.readTemperature();

    if (!isnan(h) && !isnan(t)) {
      humedad = h;
      temperatura = t;
    }
  }
}

void leerLDR() {
  valorLDR = analogRead(PIN_LDR);
}

void leerPuerta() {
  puertaAbierta = (digitalRead(PIN_REED) == HIGH);
}

void procesarMovimiento() {
  if (banderaPIR) {
    banderaPIR = false;
    movimientoDetectado = true;
    tiempoMovimiento = millis();
    Serial.println(">>> MOVIMIENTO DETECTADO <<<");
  }

  if (movimientoDetectado && (millis() - tiempoMovimiento >= TIEMPO_PIR_MS)) {
    movimientoDetectado = false;
  }
}

// ========================================================
// CONTROL DE ACTUADORES
// ========================================================
void controlVentilador() {
  if (manualFan) {
    pwmFan = pwmFanManual;
  }
  else {
    if (isnan(temperatura) || temperatura <= TEMP_MIN_FAN) {
      pwmFan = 0;
    }
    else if (temperatura >= TEMP_MAX_FAN) {
      pwmFan = 255;
    }
    else {
      float proporcion = (temperatura - TEMP_MIN_FAN) / (TEMP_MAX_FAN - TEMP_MIN_FAN);
      pwmFan = PWM_ARRANQUE_FAN + (int)(proporcion * (255 - PWM_ARRANQUE_FAN));
    }
  }

  // En ESP32 Core 3.x se usa ledcWrite sobre el pin adjuntado en setup()
  ledcWrite(CANAL_FAN, (uint32_t)pwmFan);
}

void controlLuz() {
  if (manualLuz) {
    pwmLuz = pwmLuzManual;
  }
  else {
    pwmLuz = (valorLDR < UMBRAL_LDR) ? 255 : 0;
  }

  digitalWrite(PIN_LED, pwmLuz > 0 ? HIGH : LOW);
}

void controlAlarma() {
  if (manualBuzzer) {
    alarmaIntrusion = estadoBuzzerManual;
  }
  else {
    alarmaIntrusion = puertaAbierta && movimientoDetectado;
  }

  digitalWrite(PIN_BUZZER, alarmaIntrusion ? HIGH : LOW);
}

void controlServo() {
  if (manualServo) {
    servoCerradura.write(anguloServoManual);
  }
  else {
    servoCerradura.write(puertaAbierta ? ANGULO_ABIERTO : ANGULO_CERRADO);
  }
}

// ========================================================
// OLED Y MONITOR SERIAL
// ========================================================
void mostrarOLED() {
  if (millis() - tiempoOLED < 500) return;
  tiempoOLED = millis();

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(0, 0);
  if (WiFi.status() == WL_CONNECTED) {
    display.println(WiFi.localIP());
  } else {
    display.println("MINI DOMOTICA ESP32");
  }
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  display.setCursor(0, 13);
  display.print("T:");
  isnan(temperatura) ? display.print("--") : display.print(temperatura, 1);
  display.print("C");

  display.setCursor(65, 13);
  display.print("H:");
  isnan(humedad) ? display.print("--") : display.print(humedad, 0);
  display.print("%");

  display.setCursor(0, 25);
  display.print("LDR:");
  display.print(valorLDR);

  display.setCursor(0, 36);
  display.print("FAN:");
  display.print(map(pwmFan, 0, 255, 0, 100));
  display.print("%");

  display.setCursor(65, 36);
  display.print("LUZ:");
  display.print(pwmLuz > 0 ? "ON" : "OFF");

  display.setCursor(0, 47);
  display.print("PUERTA:");
  display.print(puertaAbierta ? "ABIERTA" : "CERRADA");

  display.setCursor(0, 57);
  display.print("PIR:");
  display.print(movimientoDetectado ? "MOV" : "NO");

  display.setCursor(65, 57);
  display.print("AL:");
  display.print(alarmaIntrusion ? "ACTIVA" : "NORMAL");

  display.display();
}

void mostrarSerial() {
  Serial.println("\n========== SISTEMA DOMOTICO ==========");
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Web IP: http://");
    Serial.println(WiFi.localIP());
  }
  Serial.print("Temperatura: ");
  isnan(temperatura) ? Serial.println("Error DHT11") : Serial.println(String(temperatura) + " C");

  Serial.print("Humedad: ");
  isnan(humedad) ? Serial.println("Error DHT11") : Serial.println(String(humedad) + " %");

  Serial.print("LDR ADC: ");
  Serial.println(valorLDR);

  Serial.print("Iluminacion: ");
  Serial.print(pwmLuz > 0 ? "ENCENDIDA" : "APAGADA");
  Serial.println(manualLuz ? " [MANUAL]" : " [AUTO]");

  Serial.print("Ventilador: ");
  Serial.print(map(pwmFan, 0, 255, 0, 100));
  Serial.println(manualFan ? "% [MANUAL]" : "% [AUTO]");

  Serial.print("Puerta: ");
  Serial.print(puertaAbierta ? "ABIERTA" : "CERRADA");
  Serial.println(manualServo ? " (Servo: MANUAL)" : " (Servo: AUTO)");

  Serial.print("Movimiento: ");
  Serial.println(movimientoDetectado ? "DETECTADO" : "NO");

  Serial.print("Alarma: ");
  Serial.print(alarmaIntrusion ? "ACTIVA" : "NORMAL");
  Serial.println(manualBuzzer ? " [MANUAL]" : " [AUTO]");
  Serial.println("====================================");
}

// ========================================================
// INICIALIZACION
// ========================================================
void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50);

  // 1. Servo primero
  servoCerradura.setPeriodHertz(50);
  servoCerradura.attach(PIN_SERVO, 500, 2400);
  servoCerradura.write(ANGULO_CERRADO);

  // 2. Sensores
  dht.begin();
  pinMode(PIN_LDR, INPUT);
  pinMode(PIN_REED, INPUT_PULLUP);
  pinMode(PIN_PIR, INPUT);

  // 3. Actuadores
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  digitalWrite(PIN_LED, LOW);
  digitalWrite(PIN_BUZZER, LOW);

  // Adjuntar PWM LEDC al pin del ventilador (25 kHz, 8 bits: 0-255)
  ledcSetup(CANAL_FAN, FREQ_FAN, RES_FAN);
  ledcAttachPin(PIN_FAN, CANAL_FAN);
  ledcWrite(CANAL_FAN, 0);
  // 4. PIR interrupcion
  attachInterrupt(digitalPinToInterrupt(PIN_PIR), detectarPIR, RISING);

  // 5. OLED I2C
  Wire.begin(OLED_SDA, OLED_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("ERROR: OLED no encontrada");
  } else {
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("Configurando WiFi");
    display.println("Revisa Monitor Serial");
    display.display();
  }

  // 6. Preguntar WiFi por Monitor Serial
  configurarWiFiInteractivo();

  server.on("/", handleRoot);
  server.on("/datos", handleDatos);
  server.on("/cmd", handleCmd);
  server.begin();

  Serial.println("Sistema listo. Escribe 'wifi' en cualquier momento para cambiar de red.");
}

// ========================================================
// BUCLE PRINCIPAL
// ========================================================
void loop() {
  mantenerConexionWiFi();
  server.handleClient();
  leerComandosSerial();

  leerDHT();
  leerLDR();
  leerPuerta();
  procesarMovimiento();

  controlVentilador();
  controlLuz();
  controlAlarma();
  controlServo();

  mostrarOLED();

  if (millis() - tiempoSerial >= 2000) {
    tiempoSerial = millis();
    mostrarSerial();
  }
}