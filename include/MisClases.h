#include <Arduino.h>
#include <DHT.h>
class Led {
  private:
    int pin;
  public:
    Led(int p) { pin = p; }
    void begin() { pinMode(pin, OUTPUT); }
    void on()    { digitalWrite(pin, HIGH); }
    void off()   { digitalWrite(pin, LOW); }
};


class Boton {
  private:
    int pin;
    bool estadoAnterior;
    unsigned long ultimoCambio;
    const unsigned long DEBOUNCE_DELAY = 50;

  public:
    Boton(int p) { 
      pin = p; 
      estadoAnterior = HIGH; 
      ultimoCambio = 0; 
    }
    
    void begin() { 
      pinMode(pin, INPUT_PULLUP); 
    }
    
    bool leer() {
      return digitalRead(pin);
    }
    
    // Detecta flanco de bajada (HIGH -> LOW) aplicando debounce
    bool fuePresionado() {
      bool estadoActual = leer();
      if (estadoActual != estadoAnterior) {
        ultimoCambio = millis();
      }
      
      if ((millis() - ultimoCambio) > DEBOUNCE_DELAY) {
        if (estadoAnterior == HIGH && estadoActual == LOW) {
          estadoAnterior = estadoActual;
          return true;
        }
        estadoAnterior = estadoActual;
      }
      return false;
    }
    
    // Comprueba si el boton se mantiene presionado (LOW) durante un tiempo determinado (ms)
    bool estaPresionadoDurante(unsigned long duracionMs) {
      unsigned long tiempoInicio = millis();
      while (millis() - tiempoInicio < duracionMs) {
        if (leer() == HIGH) { // Si se libera antes del tiempo, retorna false
          return false;
        }
        delay(10);
      }
      return true;
    }
};


class Potenciometro {
  private:
    int pin;
  public:
    Potenciometro(int p) { pin = p; }
    void begin() { pinMode(pin, INPUT); }
    int leer()   { return analogRead(pin); }
};


class SensorDHT {
  private:
    DHT dht;
    float ultimaTemp;
    float ultimaHum;
  public:
    SensorDHT(int pin, int tipo = DHT22) : dht(pin, tipo) {
      ultimaTemp = -999;
      ultimaHum  = -999;
    }

    void begin() { dht.begin(); }

    bool leer() {
      float t = dht.readTemperature();
      float h = dht.readHumidity();
      if (isnan(t) || isnan(h)) return false;
      ultimaTemp = t;
      ultimaHum  = h;
      return true;
    }

    float temperatura() { return ultimaTemp; }
    float humedad()     { return ultimaHum;  }
    bool  valido()      { return ultimaTemp != -999; }
};

class Ultrasonico {
  private:
    int pinTrig, pinEcho;
  public:
    Ultrasonico(int trig, int echo) : pinTrig(trig), pinEcho(echo) {}

    void begin() {
      pinMode(pinTrig, OUTPUT);
      pinMode(pinEcho, INPUT);
    }

    long distancia() {
      digitalWrite(pinTrig, LOW);
      delayMicroseconds(2);
      digitalWrite(pinTrig, HIGH);
      delayMicroseconds(10);
      digitalWrite(pinTrig, LOW);

      long duracion = pulseIn(pinEcho, HIGH, 30000);
      if (duracion == 0) return -1;
      return duracion * 0.034 / 2;
    }
};

// ============================================================
// Clase LDR (Fotorresistencia)
// ============================================================
class LDR {
  private:
    int pin;
    int ultimoValor;
  public:
    LDR(int p) { 
      pin = p;
      ultimoValor = 0;
    }
    
    void begin() { 
      pinMode(pin, INPUT); 
    }
    
    int leer() { 
      ultimoValor = analogRead(pin);
      return ultimoValor;
    }
    
    int obtenerUltimo() {
      return ultimoValor;
    }
    
    bool esOscuro(int umbral = 1000) {
      return leer() < umbral;
    }
    
    bool esClaro(int umbral = 1000) {
      return leer() >= umbral;
    }
};

// ============================================================
// Clase Botón Mejorada con Debounce
// ============================================================
class BotonAvanzado {
  private:
    int pin;
    bool estadoAnterior;
    unsigned long tiempoDebounce;
    unsigned long ultimoCambio;
    const unsigned long DEBOUNCE_DELAY = 50;
    
  public:
    BotonAvanzado(int p) { 
      pin = p;
      estadoAnterior = HIGH;
      tiempoDebounce = 0;
      ultimoCambio = 0;
    }
    
    void begin() { 
      pinMode(pin, INPUT_PULLUP);
    }
    
    bool leer() {
      return digitalRead(pin);
    }
    
    bool fuePresionado() {
      bool estadoActual = leer();
      if (estadoActual != estadoAnterior) {
        ultimoCambio = millis();
      }
      
      if ((millis() - ultimoCambio) > DEBOUNCE_DELAY) {
        if (estadoAnterior == HIGH && estadoActual == LOW) {
          estadoAnterior = estadoActual;
          return true;
        }
        estadoAnterior = estadoActual;
      }
      return false;
    }
    
    bool estaPusePresionado(unsigned long duracionMs) {
      if (fuePresionado()) {
        unsigned long tiempoInicio = millis();
        while (millis() - tiempoInicio < duracionMs) {
          if (leer() == HIGH) return false;
          delay(10);
        }
        return true;
      }
      return false;
    }
};

// ============================================================
// Clase ThingSpeak Manager
// ============================================================
#include "ThingSpeak.h"
#include "Config.h"

class GestorThingSpeak {
  private:
    int channelID;
    const char* apiKey;
    WiFiClient* client;
    unsigned long ultimoEnvio;
    
  public:
    GestorThingSpeak(int channel, const char* key, WiFiClient* wifiClient) {
      channelID = channel;
      apiKey = key;
      client = wifiClient;
      ultimoEnvio = 0;
    }
    
    void begin() {
      ThingSpeak.begin(*client);
    }
    
    void establecerCampo(int numeroCampo, float valor) {
      ThingSpeak.setField(numeroCampo, valor);
    }
    
    bool enviarDatos() {
      if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[TS] Reconectando WiFi...");
        WiFi.reconnect();
        delay(WIFI_RECONNECT_DELAY);
        return false;
      }
      
      int responseCode = ThingSpeak.writeFields(channelID, apiKey);
      ultimoEnvio = millis();
      
      if (responseCode == TS_SUCCESS) {
        Serial.println("[TS] Datos enviados exitosamente");
        return true;
      } else {
        Serial.println("[TS] Error: " + String(responseCode));
        return false;
      }
    }
    
    void resetearCampos() {
      for (int i = 1; i <= 8; i++) {
        ThingSpeak.setField(i, 0);
      }
    }
    
    unsigned long tiempoDesdeUltimoEnvio() {
      return millis() - ultimoEnvio;
    }
    
    bool puedoEnviar(unsigned long intervaloMs = THINGSPEAK_UPDATE_INTERVAL) {
      return (millis() - ultimoEnvio) >= intervaloMs;
    }
};