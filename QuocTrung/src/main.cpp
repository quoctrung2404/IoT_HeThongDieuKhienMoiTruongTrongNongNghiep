#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

/* ===== WIFI ===== */
const char *ssid = "Wokwi-GUEST";
const char *password = "";

/* ===== MQTT ===== */
const char *mqtt_server = "broker.hivemq.com";

/* ===== PIN ===== */
#define DHTPIN 15
#define DHTTYPE DHT22
#define SOIL_PIN 34
#define RELAY 22
#define BTN 4

WiFiClient espClient;
PubSubClient client(espClient);
DHT dht(DHTPIN, DHTTYPE);

/* ===== BIẾN ===== */
bool autoMode = true;
bool pumpState = false;
bool lastBtnState = HIGH;

unsigned long lastMsg = 0;
unsigned long lastReconnect = 0;
unsigned long lastDebounce = 0;

/* ===== WIFI ===== */
void setup_wifi()
{
  Serial.println("Dang ket noi WiFi...");
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED)
  {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi OK");
}

/* ===== CALLBACK MQTT ===== */
void callback(char *topic, byte *payload, unsigned int length)
{
  String msg = "";

  for (int i = 0; i < length; i++)
  {
    msg += (char)payload[i];
  }

  msg.trim();
  msg.toUpperCase();

  Serial.print("Nhan du lieu: ");
  Serial.println(msg);

  // ===== MODE =====
  if (String(topic) == "esp32/mode")
  {
    autoMode = (msg == "AUTO");
  }

  // ===== PUMP =====
  if (String(topic) == "esp32/pump")
  {
    // chỉ nhận khi MANUAL
    if (!autoMode)
    {
      if (msg == "ON")
        pumpState = true;
      else if (msg == "OFF")
        pumpState = false;
    }
  }
}

/* ===== MQTT CONNECT (KHÔNG TREO) ===== */
void reconnect()
{
  if (millis() - lastReconnect < 3000)
    return;

  lastReconnect = millis();

  Serial.print("Dang ket noi MQTT...");

  if (client.connect("ESP32_HOME"))
  {
    Serial.println("OK");

    client.subscribe("esp32/mode");
    client.subscribe("esp32/pump");

    // đồng bộ mode
    client.publish("esp32/mode", autoMode ? "AUTO" : "MANUAL");
  }
  else
  {
    Serial.print("Loi: ");
    Serial.println(client.state());
  }
}

/* ===== SETUP ===== */
void setup()
{
  Serial.begin(115200);

  pinMode(RELAY, OUTPUT);
  digitalWrite(RELAY, LOW);

  pinMode(BTN, INPUT_PULLUP);

  setup_wifi();

  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);

  dht.begin();
}

/* ===== LOOP ===== */
void loop()
{
  if (!client.connected())
    reconnect();

  client.loop();

  // ===== BUTTON (CHỐNG RUNG) =====
  bool currentBtn = digitalRead(BTN);

  if (lastBtnState == HIGH && currentBtn == LOW && millis() - lastDebounce > 200)
  {
    lastDebounce = millis();

    autoMode = !autoMode;
    Serial.println(autoMode ? "AUTO" : "MANUAL");

    client.publish("esp32/mode", autoMode ? "AUTO" : "MANUAL");
  }

  lastBtnState = currentBtn;

  // ===== SEND DATA =====
  if (millis() - lastMsg > 2000)
  {
    lastMsg = millis();

    float temp = dht.readTemperature();
    float hum = dht.readHumidity();
    int soil = analogRead(SOIL_PIN);

    if (isnan(temp) || isnan(hum))
    {
      Serial.println("Loi DHT");
      return;
    }

    // ===== AUTO =====
    if (autoMode)
    {
      pumpState = (soil < 2000);
    }

    digitalWrite(RELAY, pumpState);

    // ===== JSON GIỮ NGUYÊN =====
    String payload = "{";
    payload += "\"Nhiệt độ\":" + String(temp) + ",";
    payload += "\"Độ ẩm KK\":" + String(hum) + ",";
    payload += "\"Độ ẩm đất\":" + String(soil) + ",";
    payload += "\"Trạng thái bơm\":\"" + String(pumpState ? "ON" : "OFF") + "\",";
    payload += "\"Chế độ\":\"" + String(autoMode ? "AUTO" : "MANUAL") + "\"";
    payload += "}";

    client.publish("esp32/home", payload.c_str());

    Serial.println(payload);
  }
}