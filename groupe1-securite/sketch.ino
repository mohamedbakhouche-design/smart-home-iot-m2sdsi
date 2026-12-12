#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>

// WiFi Wokwi
const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

// AWS IoT Core
const char* AWS_ENDPOINT =
  "************.amazonaws.com";
const char* MQTT_CLIENT_ID = "maison-securite-esp32";
const char* MQTT_TOPIC = "maison/securite/evenement";

// GPIO
#define PIR_PIN 26
#define DOOR_PIN 25
#define LED_PIN 13
#define BUZZER_PIN 14

// AWS certificates
const char* ROOT_CA = R"EOF(
-----BEGIN CERTIFICATE-----
***********
-----END CERTIFICATE-----
)EOF";

const char* DEVICE_CERT = R"EOF(
-----BEGIN CERTIFICATE-----
***********
-----END CERTIFICATE-----
)EOF";

const char* PRIVATE_KEY = R"EOF(
-----BEGIN RSA PRIVATE KEY-----
***********

)EOF";

WiFiClientSecure secureClient;
PubSubClient mqtt(secureClient);

bool previousIntrusion = false;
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


void publishAlert(bool motion, bool doorOpen, bool intrusion) {
  char payload[200];

  snprintf(payload, sizeof(payload),
    "{\"motion\":%s,\"door_open\":%s,"
    "\"intrusion\":%s,\"device\":\"Maison_Security_ESP32\"}",
    motion ? "true" : "false",
    doorOpen ? "true" : "false",
    intrusion ? "true" : "false"
  );

  if (mqtt.publish(MQTT_TOPIC, payload)) {
    Serial.println("Alert published to AWS:");
    Serial.println(payload);
  } else {
    Serial.println("Publish failed!");
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(PIR_PIN, INPUT);
  pinMode(DOOR_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  secureClient.setCACert(ROOT_CA);
  secureClient.setCertificate(DEVICE_CERT);
  secureClient.setPrivateKey(PRIVATE_KEY);

  mqtt.setServer(AWS_ENDPOINT, 8883);
  mqtt.setBufferSize(512);

  connectWiFi();
  connectAWS();

  Serial.println("SMART HOME SECURITY SYSTEM READY");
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

  int motion = digitalRead(PIR_PIN);
  bool doorOpen = (digitalRead(DOOR_PIN) == LOW);

  bool intrusion = (motion == HIGH || doorOpen);

  digitalWrite(LED_PIN, intrusion ? HIGH : LOW);
  digitalWrite(BUZZER_PIN, intrusion ? HIGH : LOW);

  if (intrusion != previousIntrusion) {

    Serial.println("-----------------------------");

    if (intrusion) {
      Serial.println("!!! INTRUSION DETECTED !!!");

      if (motion == HIGH) {
        Serial.println("Motion detected!");
      }

      if (doorOpen) {
        Serial.println("WARNING: Door opened!");
      }

    } else {
      Serial.println("House is SAFE - No intrusion");
    }

    if (mqtt.connected()) {
      publishAlert(motion == HIGH, doorOpen, intrusion);
    } else {
      Serial.println("MQTT disconnected - alert not sent!");
    }

    previousIntrusion = intrusion;
  }

  delay(100);
}
