#include <Arduino.h>
#include "WiFi.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define ALERT_LED 2

// display on screen 
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64     
#define OLED_ADDR 0x3C   
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);


// Timing 
const uint16_t STRIKE_MS     = 40;  
const uint16_t PAUSE_MS      = 80;
const uint32_t SCAN_INTERVAL = 10000;

void display_text(const char *str){
  display.clearDisplay();              // wipe buffer
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(str);
  display.display();    
  delay(3000);              
}

void display_summary(int n, int open_network_counter){
    display.clearDisplay();              // wipe buffer
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.print("Networks: ");
    display.println(n);                  // total count
    display.print("Open/weak: ");
    display.println(open_network_counter);
    display.display();                   // push buffer to screen
    delay(3000);                         // hold summary 3s               
}

void showWeakOpenList(int n) {     // void = returns nothing; (int n) = takes the count in
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("WEAK / OPEN:");
  for (int i = 0; i < n; i++) {
    if ( WiFi.encryptionType(i) == WIFI_AUTH_OPEN || WiFi.encryptionType(i) == WIFI_AUTH_WEP || WiFi.encryptionType(i) == WIFI_AUTH_WPA_PSK ) {
      display.print(WiFi.SSID(i).substring(0, 12));
      display.print(" ");
      display.println(WiFi.RSSI(i));
    }
  }
  display.display();
  delay(4000);
}


void setup() {
  Serial.begin(115200);
  pinMode(ALERT_LED, OUTPUT);
  digitalWrite(ALERT_LED, LOW);
    // start the display; halt if it fails
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("OLED not found");
    while (true);            // stop here if the screen didn't start
  }
  display.clearDisplay();          // wipe the buffer
  display.setTextSize(1);          // smallest font
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);         // top-left corner

  WiFi.mode(WIFI_STA);
  WiFi.STA.begin();

}



// Sharp 
void alert(){
  for (uint8_t i = 0; i < 3; i++){
    digitalWrite(ALERT_LED, HIGH);  // change state of the LED by setting the pin to the HIGH voltage level
    delay(STRIKE_MS);                      // wait for a second
    digitalWrite(ALERT_LED, LOW);   // change state of the LED by setting the pin to the LOW voltage level
    delay(PAUSE_MS);                      // wait for a second
  }
}


void ScanWiFi() {
  display_text("Scanning");
  // WiFi.scanNetworks will return the number of networks found.
  int n = WiFi.scanNetworks();
  int weak_or_open_count = 0; 

  if (n == 0) {
    display_text("No Network were found..");
    return;
  }

  Serial.printf("%d networks detected.\n", n);
  Serial.println("No. | SSID                             | RSSI | CH | Enc");

    
  for (int i = 0; i < n; ++i) {
    Serial.printf("%2d  | ", i + 1);
    Serial.printf("%-32.32s | ", WiFi.SSID(i).c_str());
    Serial.printf("%4d | ", WiFi.RSSI(i));
    Serial.printf("%2d | ", WiFi.channel(i));
      
    switch (WiFi.encryptionType(i)) {
      case WIFI_AUTH_OPEN:            Serial.print("OPEN — FILTH"); weak_or_open_count++ ; break;
      case WIFI_AUTH_WEP:             Serial.print("WEP — WEAK"); weak_or_open_count++ ; break;
      case WIFI_AUTH_WPA_PSK:         Serial.print("WPA — OUTDATED"); weak_or_open_count++ ; break;
      case WIFI_AUTH_WPA2_PSK:        Serial.print("[WPA2]"); break;
      case WIFI_AUTH_WPA_WPA2_PSK:    Serial.print("WPA+WPA2"); break;
      case WIFI_AUTH_WPA2_ENTERPRISE: Serial.print("WPA2-EAP"); break;
      case WIFI_AUTH_WPA3_PSK:        Serial.print("WPA3"); break;
      case WIFI_AUTH_WPA2_WPA3_PSK:   Serial.print("WPA2+WPA3"); break;
      case WIFI_AUTH_WAPI_PSK:        Serial.print("WAPI"); break;
      default:                        Serial.print("unknown");
    }
      Serial.println();
    }
    
    display_summary(n, weak_or_open_count);

    if (weak_or_open_count > 0) {
      alert();
      showWeakOpenList(n);
    } else {
      display_text("No open networks..");
    }

  WiFi.scanDelete();
  Serial.println("Scan complete. Memory cleared.");
}


void loop() {
  Serial.println("\n=====================================");
  Serial.println("Default band scan:");
  Serial.println("=====================================");

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 4, 2)
  WiFi.setBandMode(WIFI_BAND_MODE_AUTO);
#endif
  ScanWiFi();

#if CONFIG_SOC_WIFI_SUPPORT_5G
  delay(1000);
  Serial.println("\n=====================================");
  Serial.println("2.4 GHz only:");
  Serial.println("=====================================");
  WiFi.setBandMode(WIFI_BAND_MODE_2G_ONLY);
  ScanWiFi();

  delay(1000);
  Serial.println("\n=====================================");
  Serial.println("5 GHz only:");
  Serial.println("=====================================");
  WiFi.setBandMode(WIFI_BAND_MODE_5G_ONLY);
  ScanWiFi();
#endif
  Serial.println("\nStand by. Next survey in 10 seconds.");
  delay(SCAN_INTERVAL);
}
