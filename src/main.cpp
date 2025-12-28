#include <Adafruit_SSD1306.h>
#include <Arduino.h>
#include <WiFiManager.h>
#include <WiFiUdp.h>
#include <Wire.h>

constexpr const char *ap_name = "Light Setup AP";
constexpr const char *ap_password = nullptr;

constexpr const uint16_t udp_port = 5000;

TwoWire display_wire;

constexpr int screen_width = 128;
constexpr int screen_height = 32;
constexpr int oled_reset = -1;
Adafruit_SSD1306 display(screen_width, screen_height, &display_wire,
                         oled_reset);

WiFiUDP udp;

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
    udp.begin(udp_port);

    const IPAddress ip = WiFi.localIP();
    const String ip_str = ip.toString();
    display.printf("IP: %s\n", ip_str.c_str());
    display.printf("Port: %d\n", udp_port);
    display.display();
  } else {
    display.println("Failed to connect");
    display.display();
    sleep_forever();
  }
}

static char udp_receive_buffer[UDP_TX_PACKET_MAX_SIZE];

void loop() {
  const int packet_size = udp.parsePacket();
  if (packet_size >= 1) {
    const int n = udp.read(udp_receive_buffer, UDP_TX_PACKET_MAX_SIZE);
    display.clearDisplay();
    display.setCursor(0, 0);
    display.printf("Received %d bytes\n", n);
    display.printf("First: %d\n", udp_receive_buffer[0]);
    display.display();
  }
}
