#include "esp_camera.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <time.h>

// ================= USER CONFIGURATION =================
const char* ssid     = "WIFI_NAME";      // Must be 2.4 GHz Wi-Fi
const char* password = "PASSWORD";
const char* botToken = "BOT_TOKEN";      // From @BotFather
const char* chatId   = "CHAT_ID";        // Numeric Chat ID from getUpdates

const char* telegramHost = "api.telegram.org";
const int   httpsPort    = 443;

// ================= HARDWARE PINS ======================
#define BUTTON_PIN 13   // Doorbell push button (other pin to GND)
#define BUZZER_PIN 14   // Optional indoor active buzzer (+ pin)
#define FLASH_PIN  4    // Built-in Flash LED

// AI-Thinker ESP32-CAM Camera Pins
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// Cooldown to prevent spam if the bell is pressed repeatedly
const unsigned long COOLDOWN_MS = 10000;
unsigned long lastTriggerTime = 0;

// ================= CAMERA INIT ========================
bool initCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0       = Y2_GPIO_NUM;
  config.pin_d1       = Y3_GPIO_NUM;
  config.pin_d2       = Y4_GPIO_NUM;
  config.pin_d3       = Y5_GPIO_NUM;
  config.pin_d4       = Y6_GPIO_NUM;
  config.pin_d5       = Y7_GPIO_NUM;
  config.pin_d6       = Y8_GPIO_NUM;
  config.pin_d7       = Y9_GPIO_NUM;
  config.pin_xclk     = XCLK_GPIO_NUM;
  config.pin_pclk     = PCLK_GPIO_NUM;
  config.pin_vsync    = VSYNC_GPIO_NUM;
  config.pin_href     = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn     = PWDN_GPIO_NUM;
  config.pin_reset    = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  // VGA (640x480) gives fast Telegram uploads and stable RAM usage
  config.frame_size   = FRAMESIZE_VGA;
  config.jpeg_quality = 12;
  config.fb_count     = 1;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x\n", err);
    return false;
  }
  return true;
}

// ================= TIMESTAMP (IST) ====================
String getTimestamp() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo, 2000)) {
    return "Time unavailable";
  }
  char buf[30];
  strftime(buf, sizeof(buf), "%d-%m-%Y %I:%M %p", &timeinfo);
  return String(buf);
}

// ================= SEND PHOTO TO TELEGRAM =============
void sendPhotoToTelegram(camera_fb_t* fb) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi disconnected. Reconnecting...");
    WiFi.disconnect();
    WiFi.begin(ssid, password);
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
      delay(500);
      Serial.print(".");
    }
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("\nReconnect failed. Skipping upload.");
      return;
    }
  }

  WiFiClientSecure client;
  client.setInsecure(); // Skips root CA verification for simplicity
  client.setTimeout(15000);

  Serial.println("Connecting to Telegram API...");
  if (!client.connect(telegramHost, httpsPort)) {
    Serial.println("Connection to api.telegram.org failed!");
    return;
  }

  String boundary = "----ESP32CAMTelegramBoundary";
  String caption  = "Doorbell Alert! Visitor at front door (" + getTimestamp() + ")";

  // Build multipart/form-data text fields
  String head = "";
  head += "--" + boundary + "\r\n";
  head += "Content-Disposition: form-data; name=\"chat_id\"\r\n\r\n";
  head += String(chatId) + "\r\n";

  head += "--" + boundary + "\r\n";
  head += "Content-Disposition: form-data; name=\"caption\"\r\n\r\n";
  head += caption + "\r\n";

  head += "--" + boundary + "\r\n";
  head += "Content-Disposition: form-data; name=\"photo\"; filename=\"doorbell.jpg\"\r\n";
  head += "Content-Type: image/jpeg\r\n\r\n";

  String tail = "\r\n--" + boundary + "--\r\n";
  size_t totalLength = head.length() + fb->len + tail.length();

  // Send HTTP POST headers
  client.println("POST /bot" + String(botToken) + "/sendPhoto HTTP/1.1");
  client.println("Host: " + String(telegramHost));
  client.println("Content-Type: multipart/form-data; boundary=" + boundary);
  client.println("Content-Length: " + String(totalLength));
  client.println("Connection: close");
  client.println();

  // Send form fields
  client.print(head);

  // Stream JPEG image in 1024-byte chunks for stable TLS upload
  const size_t chunkSize = 1024;
  size_t bytesRemaining = fb->len;
  uint8_t* ptr = fb->buf;

  while (bytesRemaining > 0) {
    size_t toWrite = (bytesRemaining > chunkSize) ? chunkSize : bytesRemaining;
    client.write(ptr, toWrite);
    ptr += toWrite;
    bytesRemaining -= toWrite;
  }

  // Send closing boundary
  client.print(tail);

  // Read Telegram's response
  Serial.println("Waiting for Telegram response...");
  unsigned long timeout = millis();
  while (client.connected() && millis() - timeout < 10000) {
    while (client.available()) {
      String line = client.readStringUntil('\n');
      if (line.indexOf("\"ok\":true") >= 0) {
        Serial.println("SUCCESS: Photo delivered to Telegram!");
      }
      Serial.println(line);
      timeout = millis();
    }
  }

  client.stop();
}

// ================= SETUP ==============================
void setup() {
  Serial.begin(115200);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(FLASH_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  digitalWrite(FLASH_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  if (!initCamera()) {
    Serial.println("Restarting in 3 seconds...");
    delay(3000);
    ESP.restart();
  }

  Serial.print("Connecting to Wi-Fi");
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWi-Fi connected!");

  // Configure NTP for IST (UTC + 5:30 = 19800 seconds)
  configTime(19800, 0, "pool.ntp.org");
  Serial.println("Telegram Smart Doorbell Ready! Press button on GPIO 13...");
}

// ================= MAIN LOOP ==========================
void loop() {
  if (digitalRead(BUTTON_PIN) == LOW) {
    delay(50); // Button debounce

    if (digitalRead(BUTTON_PIN) == LOW && (millis() - lastTriggerTime > COOLDOWN_MS || lastTriggerTime == 0)) {
      lastTriggerTime = millis();
      Serial.println("\nDoorbell pressed!");

      // Ring optional indoor buzzer briefly
      digitalWrite(BUZZER_PIN, HIGH);
      delay(400);
      digitalWrite(BUZZER_PIN, LOW);

      // Flash LED, discard one old frame, and capture a fresh photo
      digitalWrite(FLASH_PIN, HIGH);
      delay(200);

      camera_fb_t* fb = esp_camera_fb_get();
      if (fb) esp_camera_fb_return(fb);

      fb = esp_camera_fb_get();
      digitalWrite(FLASH_PIN, LOW);

      if (!fb) {
        Serial.println("Camera capture failed!");
        return;
      }

      Serial.printf("Photo captured (%u bytes). Sending to Telegram...\n", fb->len);
      sendPhotoToTelegram(fb);
      esp_camera_fb_return(fb);
    }
  }
  delay(20);
}