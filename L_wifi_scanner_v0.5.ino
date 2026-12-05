#include "WiFi.h"
extern "C" {
  #include "esp_wifi.h"
}


// -------- structure of a packet -------- //

// Header only (24 bytes)
typedef struct __attribute__((packed)) {
  uint16_t frame_ctrl;       // 16 bits = 2 bytes
  uint16_t duration_id;      // 16 bits = 2 bytes
  uint8_t addr1[6];          // Receiver / Destination (6 bytes)
  uint8_t addr2[6];          // Transmitter / Source (6 bytes)
  uint8_t addr3[6];          // Filtering / BSSID (6 bytes)
  uint16_t sequence_ctrl;    // 16 bits = 2 bytes
} wifi_ieee80211_mac_hdr_t;  // Total: 24 bytes

// Header + payload
typedef struct __attribute__((packed)) {
  wifi_ieee80211_mac_hdr_t hdr;
  uint8_t payload[0];
} wifi_ieee80211_packet_t;


// -------- handles duplicate mac -------- //

// Deduplication table settings
#define MAX_DEVICES 64
#define TTL_MS 30000 // Ignore the same MAC for 30 seconds

struct SeenMac {
  uint8_t mac[6];
  unsigned long lastSeen;
};

SeenMac seenList[MAX_DEVICES];

// -------- Channel hopping variables -------- //
uint8_t currentChannel = 1;
unsigned long lastHop = 0;


// -------- handles checks duplicate mac -------- //

// Returns true if MAC was already seen within TTL_MS

bool isDuplicate(const uint8_t* mac) {  // true - ignore, false = new device print it
  unsigned long now = millis();         // capture current uptime
  int freeSlot = -1;                    // track index of first avaliable 
  int oldestSlot = 0;                   // track which active slot is oldest 

  // loops through the 64 slots 
  for (int i = 0; i < MAX_DEVICES; i++) {
    // mark that slot as reusable if it has never been used (never been used would be lastseen==0)
    // or if more than 30 second hs passed since mac address was heard from (ttl_ms)
    bool expired = (seenList[i].lastSeen == 0) || (now - seenList[i].lastSeen > TTL_MS);
    // checking active slots 
    if (!expired) {
      // if there is a match
      if (memcmp(seenList[i].mac, mac, 6) == 0) { 
        seenList[i].lastSeen = now; // Reset the timer to now
        return true; // return true to skip printing info 
      }
      // if there is no match
      if (seenList[i].lastSeen < seenList[oldestSlot].lastSeen) {
        // update oldest slot to point to this 
        oldestSlot = i;
      }
    // record avaliable slot 
    } else if (freeSlot == -1) { // expired/empty not recorded
      // save the first empty to this 
      freeSlot = i;
    }
  }

  // saving : Use a free slot, or overwrite the oldest active entry if full
  int targetSlot = (freeSlot != -1) ? freeSlot : oldestSlot; // picking a free slot 
  memcpy(seenList[targetSlot].mac, mac, 6); // copies the 6 bytes to the new mac address 
  seenList[targetSlot].lastSeen = now; // update the time to be now 
  return false; // return false and print it 
}



// Callback function executed every time a packet is captured
void snifferCallback(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT) return;

  wifi_promiscuous_pkt_t* pkt = (wifi_promiscuous_pkt_t*)buf;
  if (pkt->rx_ctrl.sig_len < sizeof(wifi_ieee80211_mac_hdr_t)) return;

  wifi_ieee80211_packet_t* ipkt = (wifi_ieee80211_packet_t*)pkt->payload;

  // Check 802.11 frame type (0 = Management) and subtype (4 = Probe Request)
  uint8_t frameType    = (ipkt->hdr.frame_ctrl >> 2) & 0x03;
  uint8_t frameSubtype = (ipkt->hdr.frame_ctrl >> 4) & 0x0F;
  if (frameType != 0 || frameSubtype != 4) return;

  const uint8_t* srcMac = ipkt->hdr.addr2;

  // Skip if already logged recently
  if (isDuplicate(srcMac)) return;

  Serial.printf("Probe | Ch %02d | RSSI %3d | MAC %02X:%02X:%02X:%02X:%02X:%02X\n",
                pkt->rx_ctrl.channel,
                pkt->rx_ctrl.rssi,
                srcMac[0], srcMac[1], srcMac[2], srcMac[3], srcMac[4], srcMac[5]);
}

void setup() {
  Serial.begin(115200);
  // 1. Initialize Wi-Fi in Station mode and disconnect from any network
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(); // disconnect from any network connected on the esp32
  delay(100);

  // filter
  wifi_promiscuous_filter_t filt = {
    .filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT
  };
  esp_wifi_set_promiscuous_filter(&filt);

  // Enable promiscuous mode and register the callback
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_promiscuous_rx_cb(&snifferCallback); // runs on every packet captured
  

  // 3. Set the Wi-Fi channel to listen on (1 to 13)
esp_wifi_set_channel(currentChannel, WIFI_SECOND_CHAN_NONE); // only 20MHz
  Serial.println("Probe Request sniffer started on Channel 1...");

  
}

void loop() {
  if (millis() - lastHop >= 250) {
    lastHop = millis();
    currentChannel = (currentChannel % 13) + 1;
    esp_wifi_set_channel(currentChannel, WIFI_SECOND_CHAN_NONE);
  }
}
