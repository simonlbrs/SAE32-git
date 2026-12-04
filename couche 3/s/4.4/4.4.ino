#include <M5Stack.h>
#include <SimpleWiNo.h>

SimpleWiNo wino;

#define ADRESSE_NOEUD      0x0001
#define MON_PAN            0x0010
#define MULTICAST_ADDRESS  0x1010
#define CANAL              3
#define TTL_MAX            7

uint8_t data[64];
uint8_t rxData[64];
uint8_t len;
uint16_t src;
uint8_t nseq = 0;

// AJOUT 4.5 : memorisation du dernier paquet route/emis
uint16_t lastSrc  = 0xFFFF;
uint8_t  lastNseq = 255;

void verifierEcran() {
  if (M5.Lcd.getCursorY() > 220) {
    M5.Lcd.clear(BLACK);
    M5.Lcd.setCursor(0, 0);
  }
}

void setup() {
  M5.begin();
  M5.Power.begin();
  Serial.begin(115200);

  M5.Lcd.clear(BLACK);
  M5.Lcd.setTextSize(2);
  M5.Lcd.println("4.5 Pret");

  wino.init();
  wino.set(NODE_SHORT_ADDRESS, ADRESSE_NOEUD);
  wino.set(NODE_PANID, MON_PAN);
  wino.set(NODE_CHANNEL, CANAL);
  wino.set(NODE_TXPOWER, 7);
}

void loop() {
  M5.update();
  wino.process();

  // Emission sur appui bouton A
  if (M5.BtnA.wasPressed()) {
    uint8_t packetLen = 0;

    wino.encodeUi16(MULTICAST_ADDRESS, &data[packetLen]); packetLen += 2;
    data[packetLen++] = 0;
    wino.encodeUi16(ADRESSE_NOEUD, &data[packetLen]);     packetLen += 2;
    data[packetLen++] = nseq;
    data[packetLen++] = 'O';
    data[packetLen++] = 'K';

    // AJOUT 4.5 : memoriser notre propre paquet
    lastSrc  = ADRESSE_NOEUD;
    lastNseq = nseq;

    wino.send(0xFFFF, data, packetLen);
    verifierEcran();
    M5.Lcd.printf("TX S:%X #%u\n", ADRESSE_NOEUD, nseq);

    nseq++;
  }

  // Reception et routage anti-inondation
  if (wino.recv(&src, rxData, &len)) {
    if (len < 6) return;

    uint16_t multicastAddress;
    uint8_t ttl;
    uint16_t srcAddr;
    uint8_t rxNseq;
    int i = 0;

    multicastAddress = wino.decodeUi16(&rxData[i]); i += 2;
    ttl              = rxData[i++];
    srcAddr          = wino.decodeUi16(&rxData[i]); i += 2;
    rxNseq           = rxData[i++];

    if (multicastAddress == MULTICAST_ADDRESS) {
      verifierEcran();

      // AJOUT 4.5 : verifier si deja route
      if (srcAddr == lastSrc && rxNseq == lastNseq) {
        M5.Lcd.printf("Deja vu #%u\n", rxNseq);
      } else if (ttl > TTL_MAX) {
        M5.Lcd.printf("Drop TTL=%u\n", ttl);
      } else {
        lastSrc  = srcAddr;
        lastNseq = rxNseq;

        M5.Lcd.printf("S:%X #%u T:%u ", srcAddr, rxNseq, ttl);
        for (int j = i; j < len; j++) {
          M5.Lcd.print((char)rxData[j]);
        }
        M5.Lcd.println();

        rxData[2] = ttl + 1;
        wino.send(0xFFFF, rxData, len);
      }
    }
  }
}