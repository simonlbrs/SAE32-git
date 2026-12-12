#include <M5Stack.h>
#include <SimpleWiNo.h>

// [1] Configuration du nœud
#define MY_MAC_ADDRESS    0x0001  // unique par M5Stack
#define MULTICAST_ADDRESS 0x00A3  // groupe de l'équipe 3
#define BROADCAST_MAC     0xFFFF
#define TTL_MAX           7
#define TABLE_SIZE        10
#define HEADER_LEN        6       // 2 + 1 + 2 + 1
#define MAX_DATA_LEN      64      // taille max utile d'une trame
#define OFF_DST           0
#define OFF_TTL           2
#define OFF_SRC           3
#define OFF_SQN           5

SimpleWiNo wino;

// [2] Identifiant et table
struct identifiant {
  uint16_t srcAddr;
  uint8_t sqn;
};

struct identifiant table[TABLE_SIZE];
uint8_t indexTable = 0;   // prochaine case libre
uint8_t nseq = 0;         // numéro de la source

// [3] isPacketRouted()
int isPacketRouted(struct identifiant id) {
  for (int k = 0; k < TABLE_SIZE; k++) {
    if (table[k].srcAddr == id.srcAddr && table[k].sqn == id.sqn) {
      return 1;                  // trouvé : on sort tout de suite
    }
  }
  table[indexTable] = id;        // absent : on le mémorise
  indexTable++;
  if (indexTable == TABLE_SIZE) {
    indexTable = 0;              // circulaire
  }
  return 0;
}

// [4] Envoi : attendre que la MAC soit libre
void nwkSend(uint8_t *data, uint8_t len) {
  while (wino.isBusy()) {
    wino.process();
  }
  wino.send(BROADCAST_MAC, data, len);
}

// [5] Source : construire l'en-tête
void sourceSend() {
  uint8_t data[MAX_DATA_LEN];
  uint8_t packetLen = 0;

  wino.encodeUi16(MULTICAST_ADDRESS, &data[packetLen]);
  packetLen += 2;

  data[packetLen] = 0;
  packetLen += 1;

  wino.encodeUi16(MY_MAC_ADDRESS, &data[packetLen]);
  packetLen += 2;

  data[packetLen] = nseq;
  packetLen += 1;

  packetLen += snprintf((char *)&data[packetLen],
                        MAX_DATA_LEN - packetLen, "Hello %u", nseq);

  // [6] Mémoriser son propre paquet, puis émettre
  struct identifiant id = { MY_MAC_ADDRESS, nseq };
  isPacketRouted(id);     // l'écho reçu de B sera ignoré
  nwkSend(data, packetLen);
  M5.Lcd.printf("TX  src=%04X seq=%u\n", MY_MAC_ADDRESS, nseq);
  nseq++;                 // uint8_t : 255 + 1 = 0
}

// [7] Décodage de l'en-tête
void nwkReceive(uint16_t macSrc, uint8_t *data, uint8_t len) {
  if (len < HEADER_LEN) return;               // trop court

  uint16_t dst = wino.decodeUi16(&data[OFF_DST]);
  uint8_t  ttl = data[OFF_TTL];

  struct identifiant id;
  id.srcAddr = wino.decodeUi16(&data[OFF_SRC]);
  id.sqn     = data[OFF_SQN];

  // [8] Filtres : groupe, TTL, doublon
  if (dst != MULTICAST_ADDRESS) return;
  if (ttl > TTL_MAX) return;
  if (isPacketRouted(id)) return;             // déjà traité

  // [9] Destination : afficher
  char texte[MAX_DATA_LEN];
  uint8_t n = len - HEADER_LEN;
  memcpy(texte, &data[HEADER_LEN], n);
  texte[n] = '\0';
  M5.Lcd.printf("RX  src=%04X seq=%u ttl=%u : %s\n", id.srcAddr, id.sqn, ttl, texte);

  // [10] Routeur : une seule ré-émission
  if (ttl < TTL_MAX) {
    data[OFF_TTL] = ttl + 1;                  // seul champ modifié
    nwkSend(data, len);
  }
}

void setup() {
  M5.begin();
  M5.Lcd.setTextSize(2);
  wino.start(MY_MAC_ADDRESS, nwkReceive);
}

void loop() {
  M5.update();
  wino.process();

  if (M5.BtnA.wasPressed()) {
    sourceSend();
  }
}