#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include "DHT.h"

// WiFi Wokwi
const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

// AWS IoT Core
const char* AWS_ENDPOINT =
  "*********************.amazonaws.com";

const char* MQTT_CLIENT_ID = "maison-environnement-esp32";
const char* MQTT_TOPIC = "maison/environnement/mesure";

// GPIO
#define DHT_PIN 15
#define DHT_TYPE DHT22
#define SMOKE_SENSOR_PIN 34
#define SMOKE_DOUT_PIN 4
#define ALERT_LED_PIN 27

// Seuils
const float TEMP_THRESHOLD_C = 35.0;
const int SMOKE_THRESHOLD_RAW = 2000;
const unsigned long PUBLISH_INTERVAL = 5000;

// AWS certificates
const char* ROOT_CA = R"EOF(
-----BEGIN CERTIFICATE-----
****************
-----END CERTIFICATE-----
)EOF";

const char* DEVICE_CERT = R"EOF(
-----BEGIN CERTIFICATE-----
*************
-----END CERTIFICATE-----
)EOF";

const char* PRIVATE_KEY = R"EOF(
-----BEGIN RSA PRIVATE KEY-----
******************
-----END RSA PRIVATE KEY-----
)EOF";

DHT dht(DHT_PIN, DHT_TYPE);
WiFiClientSecure secureClient;
PubSubClient mqtt(secureClient);

unsigned long lastPublish = 0;
unsigned long lastReconnectAttempt = 0;

void connectWiFi() {
  Serial.print("Connecting to WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi connected!");
  Serial.println(WiFi.localIP());
}

void connectAWS() {
  if (mqtt.connected()) {
    return;
  }

  Serial.println("Connecting to AWS IoT Core...");

  if (mqtt.connect(MQTT_CLIENT_ID)) {
    Serial.println("AWS IoT Core connected!");
  } else {
    Serial.print("MQTT connection failed. State: ");
    Serial.println(mqtt.state());
  }
}

void publishEnvironment(float temp, float hum, bool smoke, int gasRaw) {
  char payload[220];

  snprintf(payload, sizeof(payload),
    "{\"temperature\":%.1f,\"humidity\":%.1f,"
    "\"smoke\":%s,\"gas_raw\":%d,\"device\":\"Maison_Env_ESP32\"}",
    temp, hum, smoke ? "true" : "false", gasRaw
  );

  if (mqtt.publish(MQTT_TOPIC, payload)) {
    Serial.println("Data published to AWS:");
    Serial.println(payload);
  } else {
    Serial.println("Publish failed!");
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(SMOKE_DOUT_PIN, INPUT);
  pinMode(ALERT_LED_PIN, OUTPUT);
  dht.begin();

  secureClient.setCACert(ROOT_CA);
  secureClient.setCertificate(DEVICE_CERT);
  secureClient.setPrivateKey(PRIVATE_KEY);

  mqtt.setServer(AWS_ENDPOINT, 8883);
  mqtt.setBufferSize(512);

  connectWiFi();
  connectAWS();

  Serial.println("SMART HOME ENVIRONMENT SYSTEM READY");
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  }

  if (!mqtt.connected()) {
    if (millis() - lastReconnectAttempt > 5000) {
      lastReconnectAttempt = millis();
      connectAWS();
    }
  } else {
    mqtt.loop();
  }

  if (millis() - lastPublish >= PUBLISH_INTERVAL) {
    lastPublish = millis();

    float temperature = dht.readTemperature();
    float humidity = dht.readHumidity();

    if (isnan(temperature) || isnan(humidity)) {
      Serial.println("DHT22 read error!");
      return;
    }

    int gasRaw = analogRead(SMOKE_SENSOR_PIN);
    bool smokeDetected = (digitalRead(SMOKE_DOUT_PIN) == LOW) || (gasRaw > SMOKE_THRESHOLD_RAW);
    bool tempAlert = (temperature > TEMP_THRESHOLD_C);

    digitalWrite(ALERT_LED_PIN, (smokeDetected || tempAlert) ? HIGH : LOW);

    if (mqtt.connected()) {
      publishEnvironment(temperature, humidity, smokeDetected, gasRaw);
    } else {
      Serial.println("MQTT disconnected - data not sent!");
    }
  }

  delay(100);
}