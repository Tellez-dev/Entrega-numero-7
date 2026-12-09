// ESTACION RECEPTORA: recibe el nivel por MQTT, actualiza el LED rojo y devuelve la confirmacion
// ESP32 en Wokwi. Libreria: PubSubClient (Nick O'Leary).
#include <WiFi.h>
#include <PubSubClient.h>
#include <esp_system.h>

// Debe ser IGUAL al del emisor.
#define GRUPO "g7-tanque-m7q2"

const char* WIFI_SSID  = "Wokwi-GUEST";
const char* WIFI_CLAVE = "";
const int   WIFI_CANAL = 6;
const char* BROKER     = "broker.hivemq.com";
const uint16_t PUERTO  = 1883;

const int PIN_LED_ROJO = 26;    // encendido = nivel bajo; apagado = nivel normal (330 ohm)

WiFiClient red;
PubSubClient mqtt(red);

String temaDatos, temaRecibos;
unsigned long tReintento = 0;

void alRecibir(char* tema, byte* datos, unsigned int largo) {
  String m;
  for (unsigned int i = 0; i < largo; i++) m += (char)datos[i];
  Serial.print("RX: ");
  Serial.println(m);

  // Formato esperado: identificador|secuencia|estado
  int p1 = m.indexOf('|');
  int p2 = (p1 >= 0) ? m.indexOf('|', p1 + 1) : -1;
  if (p1 < 0 || p2 < 0) {
    Serial.println("Formato invalido: se ignora");
    return;
  }
  String estado = m.substring(p2 + 1);
  if (estado == "NIVEL_BAJO") {
    digitalWrite(PIN_LED_ROJO, HIGH);
    Serial.println("LED rojo: ENCENDIDO (nivel bajo)");
  } else if (estado == "NIVEL_NORMAL") {
    digitalWrite(PIN_LED_ROJO, LOW);
    Serial.println("LED rojo: APAGADO (nivel normal)");
  } else {
    Serial.println("Estado desconocido: se ignora");
    return;
  }

  if (mqtt.publish(temaRecibos.c_str(), m.c_str())) {
    Serial.print("ACK enviado: ");
    Serial.println(m);
  } else {
    Serial.println("Fallo al enviar el ACK");
  }
}

void intentarMqtt() {
  if (mqtt.connected() || millis() - tReintento < 3000) return;
  tReintento = millis();
  String cid = "receptor-" + String(GRUPO) + "-" + String((uint32_t)esp_random(), HEX);
  Serial.print("Conectando a MQTT... ");
  if (mqtt.connect(cid.c_str())) {
    Serial.println("OK");
    mqtt.subscribe(temaDatos.c_str());
    Serial.print("Escuchando: ");
    Serial.println(temaDatos);
  } else {
    Serial.print("fallo, rc=");
    Serial.print(mqtt.state());
    Serial.println(". Reintento en 3 s");
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED_ROJO, OUTPUT);
  digitalWrite(PIN_LED_ROJO, LOW);

  temaDatos   = String("poligran/s7/") + GRUPO + "/nivel";
  temaRecibos = String("poligran/s7/") + GRUPO + "/recibos";

  Serial.print("Conectando a Wi-Fi");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_CLAVE, WIFI_CANAL);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
    Serial.print(".");
    if (millis() - t0 > 10000) {            // reintenta cada 10 s
      Serial.println();
      Serial.print("Reintentando, estado=");
      Serial.println(WiFi.status());
      WiFi.disconnect();
      delay(500);
      WiFi.begin(WIFI_SSID, WIFI_CLAVE, WIFI_CANAL);
      t0 = millis();
    }
  }
  Serial.println();
  Serial.print("IP local: ");
  Serial.println(WiFi.localIP());

  mqtt.setServer(BROKER, PUERTO);
  mqtt.setCallback(alRecibir);
}

void loop() {
  intentarMqtt();
  mqtt.loop();
}
