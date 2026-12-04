#include <M5Stack.h>
#include <SimpleWiNo.h>

SimpleWiNo wino;

#define ADRESSE_NOEUD      0x0001
#define MON_PAN            0x0010
#define MULTICAST_ADDRESS  0x1010
#define CANAL              3
#define TTL_MAX            7     // AJOUT 4.3
#define TAILLE_TABLE       10    // AJOUT 4.6 : taille de la table de memorisation

// AJOUT 4.6 : structure identifiant un paquet par son couple {adresse source, num de sequence}
struct identifiant {
  uint16_t srcAddr;
  uint8_t  sqn;
};

struct identifiant tableRoutage[TAILLE_TABLE]; // AJOUT 4.6 : tableau des 10 derniers paquets routés
uint8_t indexTable = 0;                        // AJOUT 4.6 : index global de la prochaine place libre

uint8_t data[64];
uint8_t rxData[64];
uint8_t len;
uint16_t src;
uint8_t nseq = 0;                // AJOUT 4.4 : compteur de sequence

// AJOUT 4.6 : verifie si le paquet est deja dans la table
// retourne 1 si deja present, sinon l'enregistre a indexTable et retourne 0
int isPacketRouted(struct identifiant id) {
  for (int k = 0; k < TAILLE_TABLE; k++) {
    if (tableRoutage[k].srcAddr == id.srcAddr && tableRoutage[k].sqn == id.sqn) {
      return 1;                  // paquet deja present ==> on sort directement de la fonction
    }
  }

  tableRoutage[indexTable] = id; // paquet inconnu ==> enregistrement a la prochaine place libre
  indexTable++;
  if (indexTable == TAILLE_TABLE) {
    indexTable = 0;              // table pleine ==> retour a l'index 0 (table circulaire)
  }
  return 0;                      // nouveau paquet ==> autorise le routage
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

  // AJOUT 4.6 : initialisation de la table avec des valeurs neutres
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

    wino.encodeUi16(MULTICAST_ADDRESS, &data[packetLen]);
    packetLen += 2;
    //-----   format voulu : | @dst (2B) | ttl (1B) | @src (2B) | nseq (1B) | Payload |   ---------//
    data[packetLen++] = 0;                                  // AJOUT 4.3 : ttl
    wino.encodeUi16(ADRESSE_NOEUD, &data[packetLen]);       // AJOUT 4.4 : @src
    packetLen += 2;
    data[packetLen++] = nseq;                               // AJOUT 4.4 : nseq
    data[packetLen++] = 'O';
    data[packetLen++] = 'K';

    // AJOUT 4.6 : memoriser notre propre paquet dans la table pour ne pas le re-router
    struct identifiant monId = { ADRESSE_NOEUD, nseq };
    isPacketRouted(monId);

    wino.send(0xFFFF, data, packetLen);
    verifierEcran();
    M5.Lcd.printf("TX S:%X #%u\n", ADRESSE_NOEUD, nseq);

    nseq++;
  }

  // Reception et routage anti-inondation (table de 10 paquets)
  if (wino.recv(&src, rxData, &len)) {
    if (len < 6) return;

    uint16_t multicastAddress;
    uint8_t ttl;
    uint16_t srcAddr;
    uint8_t rxNseq;
    int i = 0;

    multicastAddress = wino.decodeUi16(&rxData[i]); i += 2;
    ttl              = rxData[i++];                         // AJOUT 4.3 : lecture du TTL
    srcAddr          = wino.decodeUi16(&rxData[i]); i += 2; // AJOUT 4.4 : lecture de @src
    rxNseq           = rxData[i++];                         // AJOUT 4.4 : lecture du num de sequence

    if (multicastAddress == MULTICAST_ADDRESS) {
      verifierEcran();

      struct identifiant idRecu = { srcAddr, rxNseq };      // AJOUT 4.6 : creation de l'identifiant du paquet reçu

      // AJOUT 4.6 : appel de isPacketRouted() avant chaque routage
      if (isPacketRouted(idRecu)) {                         // retourne 1 ==> deja present dans la table (ignore)
        M5.Lcd.printf("En table #%u\n", rxNseq);
      } else if (ttl > TTL_MAX) {                           // AJOUT 4.3 : verification si le message
        M5.Lcd.printf("Drop TTL=%u\n", ttl);                // doit etre re-emis ou pas selon son ttl
      } else {                                              // ttl > TTL_MAX(7) ==> ignore
                                                            // ttl <= TTL_MAX(7) et nouveau paquet ==> nouvelle emission
        M5.Lcd.printf("S:%X #%u T:%u ", srcAddr, rxNseq, ttl);
        for (int j = i; j < len; j++) {
          M5.Lcd.print((char)rxData[j]);
        }
        M5.Lcd.println();

        // @src et nseq ne changent pas, seul le TTL est incremente
        rxData[2] = ttl + 1;                                // AJOUT 4.3 : incrementation +1 au ttl
        wino.send(0xFFFF, rxData, len);                     // AJOUT 4.2 : re-emission en broadcast
      }
    }
  }
}