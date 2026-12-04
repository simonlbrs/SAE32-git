#include <M5Stack.h>
#include <SimpleWiNo.h>

SimpleWiNo wino;

#define ADRESSE_NOEUD      0x0001
#define MON_PAN            0x0010
#define MULTICAST_ADDRESS  0x1010
#define CANAL              3

uint8_t data[64];
uint8_t rxData[64];
uint8_t len;
uint16_t src;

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
  M5.Lcd.println("4.2 Pret");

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

    wino.encodeUi16(MULTICAST_ADDRESS, &data[packetLen]);
    packetLen += 2;

    data[packetLen++] = 'O';
    data[packetLen++] = 'K';

    wino.send(0xFFFF, data, packetLen);
    verifierEcran();
    M5.Lcd.println("Envoi OK");
  }

  // Reception et routage (provoque la tempete)
  if (wino.recv(&src, rxData, &len)) {
    if (len < 2) return;

    uint16_t multicastAddress;
    int i = 0;

    multicastAddress = wino.decodeUi16(&rxData[i]);
    i += 2;

    if (multicastAddress == MULTICAST_ADDRESS) {
      verifierEcran();
      M5.Lcd.print("Recu+Relais: ");
      for (int j = i; j < len; j++) {
        M5.Lcd.print((char)rxData[j]);
      }
      M5.Lcd.println();

                                      
      wino.send(0xFFFF, rxData, len);          //Ajout 4.2 :   
    }                                          //re-emission en broadcast
  }
}