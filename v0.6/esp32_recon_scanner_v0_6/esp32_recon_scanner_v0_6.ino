// Wi-Fi probe request + BLE advertisement sniffer (ESP32)
// Requires library: NimBLE-Arduino 2.x (by h2zero) - replaces the much larger built-in BLE stack

#include <WiFi.h>
#include <esp_wifi.h>
#include <NimBLEDevice.h>

// -------- Settings -------- //
#define MAX_DEVICES   64
#define TTL_MS        30000UL   // ignore the same MAC for 30 s
#define HOP_MS        250UL     // Wi-Fi channel dwell time
#define MAX_CHANNEL   13
#define BLE_SCAN_MS   5000      // BLE scan window before results are cleared

// -------- Scan mode -------- //
// Must stay ABOVE every function: the Arduino IDE auto-inserts function
// prototypes near the top of the sketch, and applyMode(Mode) needs this type
// to exist by then.
enum Mode { MODE_WIFI, MODE_BLE, MODE_BOTH };
static Mode mode = MODE_BOTH;

// -------- 802.11 MAC header (24 bytes) -------- //
typedef struct __attribute__((packed)) {
  uint16_t frame_ctrl;
  uint16_t duration_id;
  uint8_t  addr1[6];   // receiver
  uint8_t  addr2[6];   // transmitter (source)
  uint8_t  addr3[6];   // BSSID
  uint16_t sequence_ctrl;
} wifi_mac_hdr_t;

// -------- Deduplication -------- //
struct SeenMac {
  uint8_t  mac[6];
  uint32_t lastSeen;   // 0 = never used
};

// One table per radio: the Wi-Fi and BLE callbacks run on different tasks,
// so separate tables avoid two tasks writing the same memory at once.
static SeenMac wifiSeen[MAX_DEVICES];
static SeenMac bleSeen[MAX_DEVICES];

// true = seen within TTL (skip), false = new (print)
static bool isDuplicate(SeenMac* table, const uint8_t* mac) {
  uint32_t now = millis();
  int freeSlot = -1;
  int oldestSlot = 0;

  for (int i = 0; i < MAX_DEVICES; i++) {
    bool expired = (table[i].lastSeen == 0) || (now - table[i].lastSeen > TTL_MS);
    if (!expired) {
      if (memcmp(table[i].mac, mac, 6) == 0) {
        table[i].lastSeen = now;
        return true;
      }
      if (table[i].lastSeen < table[oldestSlot].lastSeen) oldestSlot = i;
    } else if (freeSlot == -1) {
      freeSlot = i;
    }
  }

  int target = (freeSlot != -1) ? freeSlot : oldestSlot;
  memcpy(table[target].mac, mac, 6);
  table[target].lastSeen = now;
  return false;
}

// -------- Wi-Fi: probe requests -------- //
static void snifferCallback(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT) return;

  const wifi_promiscuous_pkt_t* pkt = (const wifi_promiscuous_pkt_t*)buf;
  if (pkt->rx_ctrl.sig_len < sizeof(wifi_mac_hdr_t)) return;

  const wifi_mac_hdr_t* hdr = (const wifi_mac_hdr_t*)pkt->payload;
  uint8_t frameType    = (hdr->frame_ctrl >> 2) & 0x03;
  uint8_t frameSubtype = (hdr->frame_ctrl >> 4) & 0x0F;
  if (frameType != 0 || frameSubtype != 4) return;   // management / probe request only

  const uint8_t* m = hdr->addr2;
  if (isDuplicate(wifiSeen, m)) return;

  Serial.printf("WIFI | Ch %2d | %4d dBm | %02X:%02X:%02X:%02X:%02X:%02X\n",
                pkt->rx_ctrl.channel, pkt->rx_ctrl.rssi,
                m[0], m[1], m[2], m[3], m[4], m[5]);
}

// -------- BLE: advertisements -------- //
class ScanCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* dev) override {
    if (isDuplicate(bleSeen, dev->getAddress().getVal())) return;

    Serial.printf("BLE  |       | %4d dBm | %s | %s\n",
                  dev->getRSSI(),
                  dev->getAddress().toString().c_str(),
                  dev->haveName() ? dev->getName().c_str() : "-");
  }
};

static ScanCallbacks scanCallbacks;
static NimBLEScan* pBLEScan;
static uint8_t currentChannel = 1;
static uint32_t lastHop = 0;

// -------- Mode switching (serial input) -------- //
static bool wifiOn() { return mode == MODE_WIFI || mode == MODE_BOTH; }
static bool bleOn()  { return mode == MODE_BLE  || mode == MODE_BOTH; }

// Stop everything, clear dedup tables, start only what the mode needs.
// Order matters: both sources are stopped BEFORE the tables are cleared,
// so no callback can be writing to a table while it is being wiped.
static void applyMode(Mode newMode) {
  esp_wifi_set_promiscuous(false);
  pBLEScan->stop();
  pBLEScan->clearResults();

  memset(wifiSeen, 0, sizeof(wifiSeen));   // devices print again after a switch
  memset(bleSeen,  0, sizeof(bleSeen));

  mode = newMode;
  if (wifiOn()) esp_wifi_set_promiscuous(true);
  if (bleOn())  pBLEScan->start(BLE_SCAN_MS);

  Serial.printf("Mode: %s\n", mode == MODE_WIFI ? "WIFI" : mode == MODE_BLE ? "BLE" : "BOTH");
}

static void readCommand() {
  if (!Serial.available()) return;
  char c = Serial.read();
  switch (c) {
    case 'w': applyMode(MODE_WIFI); break;
    case 'b': applyMode(MODE_BLE);  break;
    case 'a': applyMode(MODE_BOTH); break;
    default: break;   // ignore newlines and other keys
  }
}

void setup() {
  Serial.begin(115200);

  // Wi-Fi: station mode, not connected, promiscuous on management frames
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);

  wifi_promiscuous_filter_t filt = { .filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT };
  esp_wifi_set_promiscuous_filter(&filt);
  esp_wifi_set_promiscuous_rx_cb(&snifferCallback);
  esp_wifi_set_channel(currentChannel, WIFI_SECOND_CHAN_NONE);

  // BLE: active scan so device names (scan responses) are received
  NimBLEDevice::init("");
  pBLEScan = NimBLEDevice::getScan();
  pBLEScan->setScanCallbacks(&scanCallbacks, false);
  pBLEScan->setActiveScan(true);
  pBLEScan->setInterval(100);
  pBLEScan->setWindow(99);

  Serial.println("Commands: w = Wi-Fi only, b = BLE only, a = both");
  applyMode(MODE_BOTH);
}

void loop() {
  readCommand();

  // Hop Wi-Fi channels 1..13
  if (wifiOn() && millis() - lastHop >= HOP_MS) {
    lastHop = millis();
    currentChannel = (currentChannel % MAX_CHANNEL) + 1;
    esp_wifi_set_channel(currentChannel, WIFI_SECOND_CHAN_NONE);
  }

  // Restart BLE scan when the window ends; clear stored results to free memory
  if (bleOn() && !pBLEScan->isScanning()) {
    pBLEScan->clearResults();
    pBLEScan->start(BLE_SCAN_MS);
  }

  delay(10);
}