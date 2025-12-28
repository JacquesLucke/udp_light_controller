#include <Adafruit_SSD1306.h>
#include <Arduino.h>
#include <WiFiManager.h>
#include <Wire.h>

constexpr const char *ap_name = "Light Setup AP";
constexpr const char *ap_password = nullptr;

TwoWire display_wire;

constexpr int screen_width = 128;
constexpr int screen_height = 32;
constexpr int oled_reset = -1;
Adafruit_SSD1306 display(screen_width, screen_height, &display_wire,
                         oled_reset);

static void sleep_forever() {
  while (true) {
    delay(1000);
  }
}

static void init_display_or_exit() {
  constexpr int display_sda = D1;
  constexpr int display_scl = D2;
  display_wire.begin(display_sda, display_scl);

  constexpr int display_address_128_32 = 0x3c;
  if (!display.begin(SSD1306_SWITCHCAPVCC, display_address_128_32)) {
    Serial.println(F("SSD1306 allocation failed"));
    sleep_forever();
  }
  display.clearDisplay();
  display.display();
  display.setTextColor(SSD1306_WHITE);
}

void setup() {
  init_display_or_exit();

  display.print("Startup...");
  display.display();

  pinMode(LED_BUILTIN, OUTPUT);
  WiFi.mode(WIFI_STA);

  Serial.begin(115200);

  WiFiManager wm;
  // wm.resetSettings();

  wm.setAPCallback([&](WiFiManager * /*wm*/) {
    display.clearDisplay();
    display.setCursor(0, 0);
    display.printf("Connect to\n\"%s\"", ap_name);
    display.display();
  });
  wm.setPreSaveConfigCallback([&]() {
    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("Saving config...");
    display.display();
  });

  const bool success = wm.autoConnect(ap_name, ap_password);
  display.clearDisplay();
  display.setCursor(0, 0);
  if (success) {
    const IPAddress ip = WiFi.localIP();
    const String ip_str = ip.toString();
    display.printf("IP: %s", ip_str.c_str());
    display.display();
  } else {
    display.println("Failed to connect");
    display.display();
    sleep_forever();
  }
}

void loop() {
  digitalWrite(LED_BUILTIN, HIGH);
  delay(1000);
  digitalWrite(LED_BUILTIN, LOW);
  delay(1000);
}
