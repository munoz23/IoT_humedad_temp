
#include <WiFi.h>
#include "DHT.h"
#include "ThingSpeak.h"
#include "Config.h"
#include "MisClases.h"

// ========== Instancias de Clases ==========
SensorDHT dht(DHT_PIN, DHT_TYPE);
LDR ldr(LDR_PIN);
Led led(LED_PIN);
Boton botonReset(BUTTON_PIN);
WiFiClient client;
GestorThingSpeak gestor(THINGSPEAK_CHANNEL_ID, THINGSPEAK_API_KEY, &client);

// ========== Estado de Alerta e Interacción ==========
bool alertaActiva = false;      // Estado de la alerta por temperatura alta
bool alertaSilenciada = false;  // Flag que indica si el usuario silenció el LED manualmente

// ========== Declaración de Funciones ==========
void ejecutarReset();

void setup() {
  Serial.begin(SERIAL_BAUDRATE);

  // Inicializar sensores
  dht.begin();
  ldr.begin();
  led.begin();
  botonReset.begin();

  // Conectar a WiFi
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Wifi not connected");
  }

  Serial.println("Wifi connected!");
  Serial.println("Local IP: " + WiFi.localIP().toString());

  WiFi.mode(WIFI_MODE);
  gestor.begin();
  
  Serial.println("\n========== SISTEMA INICIADO ==========");
  Serial.println("[SETUP] DHT22 en pin: " + String(DHT_PIN));
  Serial.println("[SETUP] Boton reset en pin: " + String(BUTTON_PIN));
  Serial.println("[SETUP] LED en pin: " + String(LED_PIN));
  Serial.println("[SETUP] LDR en pin: " + String(LDR_PIN));
  Serial.println("[SETUP] Canal ThingSpeak: " + String(THINGSPEAK_CHANNEL_ID));
  Serial.println("[SETUP] Servidor ThingSpeak: " + String(THINGSPEAK_SERVER));
  Serial.println("[SETUP] API Key configurada");
  Serial.println("====================================\n");
}

void loop() {

  // ========== LEER SENSORES ==========
  dht.leer();
  float temperatura = dht.temperatura();
  float humedad = dht.humedad();
  int valorLDR = ldr.leer();

  // ========== LÓGICA DE ALERTA Y CONTROL DE LED ==========
  // Si la temperatura supera el umbral configurado, se activa la alerta (si no está silenciada)
  if (temperatura > TEMPERATURE_THRESHOLD) {
    if (!alertaSilenciada) {
      alertaActiva = true;
    }
  } else {
    // Si la temperatura desciende por debajo del umbral, restablecemos los estados
    alertaActiva = false;
    alertaSilenciada = false;
  }

  // Controlar el LED indicador según el estado de la alerta
  if (alertaActiva) {
    led.on();
  } else {
    led.off();
  }

  // ========== MOSTRAR DATOS EN MONITOR SERIAL ==========
  Serial.print("[SENSORES] Temp: " + String(temperatura, 2) + "°C");
  Serial.print(" | Humedad: " + String(humedad, 1) + "%");
  Serial.print(" | LDR: " + String(valorLDR));
  Serial.print(" | Alerta: " + String(alertaActiva ? "ACTIVA" : "OK"));
  Serial.println(" | Silenciada: " + String(alertaSilenciada ? "SI" : "NO"));

  // ========== MANEJO DEL BOTON Y ALERTA (LED + Botón) ==========
  if (botonReset.fuePresionado()) {
    Serial.println("[BOTON] ⚠️ BOTÓN PRESIONADO");
    
    // Si se mantiene presionado por el tiempo establecido, inicia el reset de ThingSpeak y ESP32
    if (botonReset.estaPresionadoDurante(BUTTON_PRESS_DURATION)) {
      Serial.println("\n[RESET] 🔄 INICIANDO RESET DEL SISTEMA...");
      ejecutarReset();
    } else {
      // Pulsación corta: si hay alerta activa, la silenciamos manualmente
      if (alertaActiva) {
        alertaActiva = false;
        alertaSilenciada = true;
        led.off();
        Serial.println("[BOTON] ✅ Pulsación corta detectada. Alerta de temperatura silenciada manualmente.");
      } else {
        Serial.println("[BOTON] Pulsación corta detectada, pero no hay una alerta activa para silenciar.");
      }
    }
  }

  // ========== ENVIAR A THINGSPEAK ==========
  if (gestor.puedoEnviar()) {
    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("[THINGSPEAK] Enviando datos...");
      
      // Establecer campos
      gestor.establecerCampo(TS_FIELD_TEMPERATURE, temperatura);
      gestor.establecerCampo(TS_FIELD_HUMIDITY, humedad);
      gestor.establecerCampo(TS_FIELD_LDR, valorLDR);
      gestor.establecerCampo(TS_FIELD_RESET_FLAG, RESET_FLAG_INACTIVE);
      
      // Enviar datos
      if (gestor.enviarDatos()) {
        Serial.println("[THINGSPEAK] ✅ Datos enviados correctamente");
      } else {
        Serial.println("[THINGSPEAK] ❌ Error al enviar datos");
      }
    } else {
      Serial.println("[THINGSPEAK] ⚠️ Sin conexión WiFi");
      WiFi.reconnect();
    }
  }

  Serial.println("-------------------------------------------");
  delay(SERIAL_LOG_INTERVAL);
}

// ========== FUNCIONES AUXILIARES ==========
void ejecutarReset() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[RESET] Reconectando WiFi...");
    WiFi.reconnect();
    delay(3000);
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("[RESET] Limpiando datos en ThingSpeak...");
    
    // Limpiar campos
    gestor.resetearCampos();
    gestor.establecerCampo(TS_FIELD_RESET_FLAG, RESET_FLAG_ACTIVE);
    
    // Enviar reset
    if (gestor.enviarDatos()) {
      Serial.println("[RESET] ✅ Datos reseteados exitosamente");
      Serial.println("[RESET] Campo 1 (Temp): 0°C");
      Serial.println("[RESET] Campo 2 (Humedad): 0%");
      Serial.println("[RESET] Campo 3 (LDR): 0");
      Serial.println("[RESET] Campo 4 (Reset): 1");
      Serial.println("[RESET] Las graficas en ThingSpeak se han reseteado");
    } else {
      Serial.println("[RESET]  Error al resetear ThingSpeak");
    }
  } else {
    Serial.println("[RESET]  Sin conexión WiFi");
  }
  
  Serial.println("[RESET] Reiniciando ESP32 en 3 segundos...");
  delay(RESET_ESP32_DELAY);
  ESP.restart();
}