#include <ESP8266WiFi.h>
#include <PubSubClient.h>

// --- ตั้งค่า WiFi ---
const char* ssid = "LAPTOP-12BHIBPI 3908";
const char* password = "00000000";

// --- ตั้งค่า MQTT Broker (ใช้ IP ตรง) ---
IPAddress mqttIP(44, 232, 241, 40);
const int mqtt_port = 1883;
const char* topic_sub = "iot/room1/led";

WiFiClient espClient;
PubSubClient client(espClient);

const int ledPin = D1; // GPIO5 = D1

// ===== WiFi =====
bool ensureWiFi(unsigned long timeoutMs = 20000) {
  if (WiFi.status() == WL_CONNECTED) return true;

  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);

  WiFi.disconnect(true);
  delay(300);

  WiFi.begin(ssid, password);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi connected");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
    return true;
  } else {
    Serial.print("WiFi connect FAILED, status=");
    Serial.println(WiFi.status());
    return false;
  }
}

// ===== MQTT =====
bool ensureMQTT() {
  if (client.connected()) return true;
  if (WiFi.status() != WL_CONNECTED) return false;

  Serial.print("Attempting MQTT connection...");

  String clientId = "ESP8266Client-";
  clientId += String(ESP.getChipId(), HEX);
  clientId += "-";
  clientId += String(random(0xffff), HEX);

  // connect() สำเร็จ = TCP + MQTT handshake ผ่านแล้ว
  if (client.connect(clientId.c_str())) {
    Serial.println("connected");
    client.subscribe(topic_sub);
    Serial.print("Subscribed: ");
    Serial.println(topic_sub);
    return true;
  } else {
    Serial.print("failed, rc=");
    Serial.println(client.state()); // -2 = TCP connect fail
    return false;
  }
}

// ===== MQTT callback =====
void callback(char* topic, byte* payload, unsigned int length) {
  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("] ");

  String message;
  message.reserve(length);
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  message.trim();
  message.toUpperCase();
  Serial.println(message);

  if (message == "ON") {
    digitalWrite(ledPin, HIGH);
    Serial.println("LED is NOW ON");
  } else if (message == "OFF") {
    digitalWrite(ledPin, LOW);
    Serial.println("LED is NOW OFF");
  }
}

void setup() {
  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, LOW);

  Serial.begin(115200);
  randomSeed(micros());

  // ตั้งค่า MQTT
  client.setServer(mqttIP, mqtt_port);
  client.setCallback(callback);
  client.setKeepAlive(60);
  client.setSocketTimeout(10);

  Serial.print("MQTT target IP: ");
  Serial.println(mqttIP);

  // ต่อ WiFi / MQTT รอบแรก
  ensureWiFi(30000);
  ensureMQTT();
}

void loop() {
  static unsigned long lastWifiTry = 0;
  static unsigned long lastMqttTry = 0;

  // 1) ดูแล WiFi (ลองใหม่ทุก 5 วิ ถ้าหลุด)
  if (WiFi.status() != WL_CONNECTED) {
    if (millis() - lastWifiTry > 5000) {
      lastWifiTry = millis();
      ensureWiFi(20000);
    }
    return; // ยังไม่มี WiFi ไม่ต้องทำ MQTT
  }

  // 2) ดูแล MQTT (ลองใหม่ทุก 3 วิ ถ้าหลุด)
  if (!client.connected()) {
    if (millis() - lastMqttTry > 3000) {
      lastMqttTry = millis();
      ensureMQTT();
    }
    return;
  }

  // 3) เมื่อทุกอย่างพร้อม
  client.loop();
}
