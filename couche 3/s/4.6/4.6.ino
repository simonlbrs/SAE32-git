#include <M5Stack.h>
#include <SimpleWiNo.h>

SimpleWiNo wino;

#define ADRESSE_NOEUD      0x0001
#define MON_PAN            0x0010
#define MULTICAST_ADDRESS  0x1010
#define CANAL              3
#define TTL_MAX            7
#define TAILLE_TABLE       10    // AJOUT 4.6

// AJOUT 4.6 : structure et table circulaire des 10 derniers paquets
struct identifiant {
  uint16_t srcAddr;
  uint8_t  sqn;
};

struct identifiant tableRoutage[TAILLE_TABLE];
uint8_t indexTable = 0;

uint8_t data[64];
uint8_t rxData[64];
uint8_t len;
uint16_t src;
uint8_t nseq = 0;

// AJOUT 4.6 : retourne 1 si deja dans la table, sinon l'enregistre et retourne 0
int isPacketRouted(struct identifiant id) {
  for (int k = 0; k < TAILLE_TABLE; k++) {
    if (tableRoutage[k].srcAddr == id.srcAddr && tableRoutage[k].sqn == id.sqn) {
      return 1;
    }
  }

  tableRoutage[indexTable] = id;
  indexTable++;
  if (indexTable == TAILLE_TABLE) {
    indexTable = 0;
  }
  return 0;
}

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

  // AJOUT 4.6 : initialisation de la table
  for (int k = 0; k < TAILLE_TABLE; k++) {
    tableRoutage[k].srcAddr = 0xFFFF;
    tableRoutage[k].sqn     = 255;
  }

  M5.Lcd.clear(BLACK);
  M5.Lcd.setTextSize(2);
  M5.Lcd.println("4.6 Pret");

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

    // AJOUT 4.6 : enregistrer notre propre paquet dans la table
    struct identifiant monId = { ADRESSE_NOEUD, nseq };
    isPacketRouted(monId);

    wino.send(0xFFFF, data, packetLen);
    verifierEcran();
    M5.Lcd.printf("TX S:%X #%u\n", ADRESSE_NOEUD, nseq);

    nseq++;
  }

  // Reception et routage avec table de 10 paquets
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

      struct identifiant idRecu = { srcAddr, rxNseq };

      // AJOUT 4.6 : appel de isPacketRouted() avant routage
      if (isPacketRouted(idRecu)) {
        M5.Lcd.printf("En table #%u\n", rxNseq);
      } else if (ttl > TTL_MAX) {
        M5.Lcd.printf("Drop TTL=%u\n", ttl);
      } else {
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