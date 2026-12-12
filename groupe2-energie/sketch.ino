#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <time.h>

// ---------- WiFi (reseau fourni par Wokwi) ----------
const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

// ---------- AWS IoT Core (A REMPLACER par TES valeurs) ----------
const char* AWS_ENDPOINT = "**************.amazonaws.com";   // = Device data endpoint (IoT Core > Settings)
const char* MQTT_CLIENT_ID = "maison-energie-esp32";   // doit etre unique par appareil
const char* TOPIC_MESURE = "maison/energie/mesure";        // l'ESP32 publie ici
const char* TOPIC_CMD = "maison/energie/lumiere/cmd";      // l'ESP32 ecoute ici

// ---------- Broches ----------
#define LIGHT_SENSOR_PIN 34   // potentiometre = capteur de puissance de la lampe
#define AC_SENSOR_PIN 35      // potentiometre = capteur de puissance de la climatisation
#define RELAY_PIN 26          // module relais = alimentation de la lampe
#define LED_PIN 27            // LED = etat logique de la lampe (allumee / eteinte)
#define AC_LED_PIN 25         // LED bleue = climatisation (allumee quand elle consomme)
const int AC_ON_THRESHOLD_W = 50;   // au-dessus de ce seuil, la clim est consideree en marche

// Niveau qui ACTIVE le relais (inverser en LOW si le relais reagit a l'envers)
#define RELAY_ON_LEVEL HIGH

// ---------- Parametres de simulation ----------
const int MAX_LIGHT_W = 100;    // puissance max de la lampe (W)
const int MAX_AC_W = 1500;      // puissance max de la climatisation (W)
const unsigned long PUBLISH_INTERVAL = 5000;   // une mesure toutes les 5 s

// ---------- Certificats (coller le contenu des fichiers telecharges depuis AWS) ----------
const char* ROOT_CA = R"EOF(
-----BEGIN CERTIFICATE-----
**************
-----END CERTIFICATE-----
)EOF";

const char* DEVICE_CERT = R"EOF(
-----BEGIN CERTIFICATE-----
**************
-----END CERTIFICATE-----
)EOF";

const char* PRIVATE_KEY = R"EOF(
-----BEGIN RSA PRIVATE KEY-----
**************
-----END RSA PRIVATE KEY-----
)EOF";

WiFiClientSecure net;
PubSubClient mqtt(net);

bool lightOn = true;
unsigned long lastPublish = 0;

// Commande le relais et la LED temoin
void applyLight(bool on) {
  lightOn = on;
  digitalWrite(RELAY_PIN, on ? RELAY_ON_LEVEL : !RELAY_ON_LEVEL);
  digitalWrite(LED_PIN, on ? HIGH : LOW);
  Serial.println(on ? ">>> Lampe ALLUMEE (relais ferme)" : ">>> Lampe ETEINTE (relais ouvert)");
}

// Appelee a chaque message recu sur TOPIC_CMD, par exemple {"light":"off"}
void onMessage(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  Serial.print("Commande recue: ");
  Serial.println(msg);

  if (msg.indexOf("off") >= 0) applyLight(false);
  else if (msg.indexOf("on") >= 0) applyLight(true);
}

void connectWiFi() {
  Serial.print("Connexion WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD, 6);
  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
    Serial.print(".");
  }
  Serial.println(" OK");
}

// TLS verifie les dates des certificats : l'heure doit etre correcte
void syncTime() {
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  time_t now = time(nullptr);
  int tries = 0;
  while (now < 1700000000 && tries < 40) {
    delay(500);
    now = time(nullptr);
    tries++;
  }
  Serial.println("Heure synchronisee");
}

void connectAWS() {
  while (!mqtt.connected()) {
    Serial.println("Connexion a AWS IoT Core...");
    if (mqtt.connect(MQTT_CLIENT_ID)) {
      Serial.println("AWS IoT Core connecte !");
      mqtt.subscribe(TOPIC_CMD);
    } else {
      Serial.print("Echec, code=");
      Serial.println(mqtt.state());
      delay(3000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(AC_LED_PIN, OUTPUT);
  applyLight(true);

  connectWiFi();
  syncTime();

  net.setCACert(ROOT_CA);
  net.setCertificate(DEVICE_CERT);
  net.setPrivateKey(PRIVATE_KEY);

  mqtt.setServer(AWS_ENDPOINT, 8883);
  mqtt.setCallback(onMessage);
  mqtt.setBufferSize(512);
  mqtt.setKeepAlive(60);   // laisse plus de temps si la simulation ralentit
}

void loop() {
  if (!mqtt.connected()) connectAWS();
  mqtt.loop();

  if (millis() - lastPublish >= PUBLISH_INTERVAL) {
    lastPublish = millis();

    // Lecture des capteurs (0..4095) convertie en Watts
    // Si le relais est ouvert, la lampe ne consomme plus rien
    int lightW = lightOn ? map(analogRead(LIGHT_SENSOR_PIN), 0, 4095, 0, MAX_LIGHT_W) : 0;
    int acW = map(analogRead(AC_SENSOR_PIN), 0, 4095, 0, MAX_AC_W);
    int totalW = lightW + acW;

    // La LED bleue represente la climatisation : allumee si elle consomme
    digitalWrite(AC_LED_PIN, acW > AC_ON_THRESHOLD_W ? HIGH : LOW);

    char payload[200];
    snprintf(payload, sizeof(payload),
             "{\"device\":\"Maison_Energy_ESP32\",\"light_w\":%d,\"ac_w\":%d,\"total_w\":%d,\"light_on\":%s}",
             lightW, acW, totalW, lightOn ? "true" : "false");

    if (mqtt.publish(TOPIC_MESURE, payload)) {
      Serial.print("Mesure publiee: ");
      Serial.println(payload);
    } else {
      Serial.println("Echec de publication");
    }
  }
}