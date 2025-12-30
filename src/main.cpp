// Has to be included first to avoid conflicts.
#include <FastLED.h>

#include <Adafruit_SSD1306.h>
#include <Arduino.h>
#include <WiFiManager.h>
#include <WiFiUdp.h>
#include <Wire.h>

constexpr const char *ap_name = "Light Setup AP";
constexpr const char *ap_password = nullptr;

constexpr const uint16_t udp_port = 5000;

TwoWire display_wire = TwoWire(0);

constexpr int screen_width = 128;
constexpr int screen_height = 32;
constexpr int oled_reset = -1;
Adafruit_SSD1306 display(screen_width, screen_height, &display_wire,
                         oled_reset);

WiFiUDP udp;

constexpr int led_num = 200;
CRGB leds[led_num];

static void sleep_forever() {
  while (true) {
    delay(1000);
  }
}

static void init_leds() {
  FastLED.addLeds<WS2812B, GPIO_NUM_13>(leds, led_num);
  for (int i = 0; i < led_num; ++i) {
    leds[i] = CRGB(130, 100, 50);
  }
  FastLED.show();
}

static void init_display_or_exit() {
  constexpr int display_sda = GPIO_NUM_22;
  constexpr int display_scl = GPIO_NUM_23;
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
  init_leds();
  init_display_or_exit();

  pinMode(GPIO_NUM_34, INPUT_PULLUP);

  display.print("Startup...");
  display.display();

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

static char udp_receive_buffer[2000];

static constexpr uint32_t make_package_id(uint8_t d1, uint8_t d2, uint8_t d3,
                                          uint8_t d4) {
  return (static_cast<uint32_t>(d1) << 24) | (static_cast<uint32_t>(d2) << 16) |
         (static_cast<uint32_t>(d3) << 8) | (static_cast<uint32_t>(d4) << 0);
}

enum class PackageType : uint32_t {
  Unknown = 0,
  Individual = make_package_id('I', 'N', 'D', 'I'),
  Full = make_package_id('F', 'U', 'L', 'L'),
};

struct IndividualMsg {
  int index;
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

struct FullMsg {
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

class MessageHandler {
private:
  const char *data_;
  const int len_;
  int i_ = 0;

public:
  MessageHandler(const char *data, const int len) : data_(data), len_(len) {}

  void handle() {
    const PackageType package_type = this->read_package_type();
    switch (package_type) {
    case PackageType::Unknown: {
      break;
    }
    case PackageType::Individual: {
      this->handle_individual();
      break;
    }
    case PackageType::Full: {
      this->handle_full();
      break;
    }
    }
  }

  PackageType read_package_type() {
    if (len_ - i_ < 4) {
      return PackageType::Unknown;
    }
    const uint8_t d1 = uint8_t(data_[i_ + 0]);
    const uint8_t d2 = uint8_t(data_[i_ + 1]);
    const uint8_t d3 = uint8_t(data_[i_ + 2]);
    const uint8_t d4 = uint8_t(data_[i_ + 3]);
    i_ += 4;
    const uint32_t package_id = make_package_id(d1, d2, d3, d4);

    switch (package_id) {
    case uint32_t(PackageType::Individual):
      return PackageType::Individual;
    case uint32_t(PackageType::Full):
      return PackageType::Full;
    default:
      return PackageType::Unknown;
    }
  }

  void handle_individual() {
    const int remaining = len_ - i_;
    if (remaining % sizeof(IndividualMsg) != 0) {
      return;
    }
    const int count = remaining / sizeof(IndividualMsg);
    const IndividualMsg *messages =
        reinterpret_cast<const IndividualMsg *>(data_ + i_);
    for (int msg_i = 0; msg_i < count; ++msg_i) {
      const IndividualMsg &msg = messages[msg_i];
      if (msg.index < 0 || msg.index >= led_num) {
        continue;
      }
      leds[msg.index] = CRGB(msg.r, msg.g, msg.b);
    }
    FastLED.show();
  }

  void handle_full() {
    const int remaining = len_ - i_;
    if (remaining != sizeof(FullMsg)) {
      return;
    }
    const FullMsg &msg = *reinterpret_cast<const FullMsg *>(data_ + i_);
    for (int i = 0; i < led_num; ++i) {
      leds[i] = CRGB(msg.r, msg.g, msg.b);
    }
    FastLED.show();
  }
};

static int last_slider_value = 0;

void loop() {
  const int slider_value = analogRead(GPIO_NUM_34);
  if (abs(slider_value - last_slider_value) > 100) {
    last_slider_value = slider_value;
    FastLED.setBrightness(slider_value / 16);
    FastLED.show();
  }
  const int packet_size = udp.parsePacket();
  if (packet_size >= 1) {
    const int n = udp.read(udp_receive_buffer, sizeof(udp_receive_buffer));
    MessageHandler handler(udp_receive_buffer, n);
    handler.handle();
  }
}
