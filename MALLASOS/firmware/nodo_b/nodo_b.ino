// MALLA-SOS Nodo B: SOS y recibos LoRa -> USB; estados de la central USB -> LoRa.
#include <Arduino.h>
#include <SPI.h>
#include <LoRa.h>
#include <Preferences.h>

static constexpr long LORA_FREQUENCY = 915E6; // Debe coincidir con Nodo A
static constexpr int LORA_SS = 5;
static constexpr int LORA_RST = 14;
static constexpr int LORA_DIO0 = 26;
static constexpr uint8_t LORA_SF = 9;
String usbLine;
Preferences queueStore;
static constexpr int QUEUE_CAPACITY = 32;
unsigned long lastReplay = 0;
int nextSlot = 0;

bool validUpdate(const String &line) {
  int comma = line.indexOf(',');
  if (comma < 0 || (line.substring(0, comma) != "ACK" && line.substring(0, comma) != "DONE")) return false;
  if (line.length() != (unsigned)comma + 13) return false;
  for (int i = comma + 1; i < (int)line.length(); ++i) {
    if (!isxdigit((unsigned char)line[i])) return false;
  }
  return true;
}

bool validChatReceipt(const String &line) {
  if (!line.startsWith("RCVCHAT,") || line.length() != 20) return false;
  for (int i = 8; i < 20; ++i) if (!isxdigit((unsigned char)line[i])) return false;
  return true;
}

bool hexByte(char a, char b, uint8_t &out) {
  auto nibble = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
  };
  int hi = nibble(a), lo = nibble(b);
  if (hi < 0 || lo < 0) return false;
  out = (hi << 4) | lo;
  return true;
}

String slotKey(int slot) {
  char key[5];
  snprintf(key, sizeof(key), "q%02d", slot);
  return String(key);
}

bool enqueue(const String &key, const String &line) {
  int freeSlot = -1;
  for (int i = 0; i < QUEUE_CAPACITY; ++i) {
    String entry = queueStore.getString(slotKey(i).c_str(), "");
    if (entry.startsWith(key + "|")) return true;
    if (entry.isEmpty() && freeSlot < 0) freeSlot = i;
  }
  if (freeSlot < 0) return false;
  String entry = key + "|" + line;
  return queueStore.putString(slotKey(freeSlot).c_str(), entry) == entry.length();
}

void removeStored(const String &key) {
  for (int i = 0; i < QUEUE_CAPACITY; ++i) {
    String slot = slotKey(i);
    if (queueStore.getString(slot.c_str(), "").startsWith(key + "|")) {
      if (!queueStore.remove(slot.c_str())) Serial.println("ERR,NO_SE_PUDO_BORRAR_COLA");
      return;
    }
  }
}

void transmit(const String &line) {
  LoRa.idle();
  LoRa.beginPacket();
  LoRa.print(line);
  LoRa.endPacket();
  LoRa.receive();
}

void handleUsbLine(String line) {
  line.trim();
  if (line.startsWith("SAVED,")) {
    String key = line.substring(6);
    if (key.length() == 13 && (key[0] == 'M' || key[0] == 'A' || key[0] == 'D')) {
      removeStored(key);
    } else {
      Serial.println("ERR,RECIBO_INVALIDO");
    }
    return;
  }
  if (line.startsWith("CHT,")) {
    String hex = line.substring(4);
    if (hex.length() < 38 || hex.length() > 510 || (hex.length() & 1)) {
      Serial.println("ERR,TRAMA_HEX");
      return;
    }
    uint8_t packet[255];
    size_t length = hex.length() / 2;
    for (size_t i = 0; i < length; ++i) {
      if (!hexByte(hex[i * 2], hex[i * 2 + 1], packet[i])) {
        Serial.println("ERR,HEX_INVALIDO");
        return;
      }
    }
    if ((packet[0] >> 4) != 1 || packet[18] != length - 19) {
      Serial.println("ERR,CABECERA_V1");
      return;
    }
    LoRa.idle();
    LoRa.beginPacket();
    LoRa.write(packet, length);
    if (LoRa.endPacket() != 1) Serial.println("ERR,LORA_TX");
    LoRa.receive();
    return;
  }
  if (!validUpdate(line)) {
    Serial.println("ERR,ESTADO_INVALIDO");
    return;
  }
  transmit(line);
  Serial.println("TX," + line);
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(30);
  if (!queueStore.begin("sos-queue", false)) {
    Serial.println("ERROR: no se pudo abrir la cola persistente");
    while (true) delay(1000);
  }
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(LORA_FREQUENCY)) {
    Serial.println("ERROR: LoRa no inicia; revisar SPI, alimentación y antena");
    while (true) delay(1000);
  }
  LoRa.setSpreadingFactor(LORA_SF);
  LoRa.setSignalBandwidth(125E3);
  LoRa.setCodingRate4(5);
  LoRa.enableCrc();
  LoRa.receive();
  Serial.println("Nodo B listo: escuchando MALLA-SOS en 915 MHz");
}

void loop() {
  while (Serial.available()) {
    const char c = (char)Serial.read();
    if (c == '\n') { handleUsbLine(usbLine); usbLine = ""; }
    else if (c != '\r' && usbLine.length() < 520) usbLine += c;
    else if (usbLine.length() >= 520) usbLine = "";
  }
  const int size = LoRa.parsePacket();
  if (size > 0) {
    uint8_t packet[255];
    int length = 0;
    while (LoRa.available() && length < (int)sizeof(packet)) packet[length++] = (uint8_t)LoRa.read();
    String receipt;
    for (int i = 0; i < length && i < 32; ++i) receipt += (char)packet[i];
    if (validChatReceipt(receipt) && (int)receipt.length() == length) {
      Serial.println(receipt);
    } else if (receipt.startsWith("RCV,") && validUpdate(receipt.substring(4)) && (int)receipt.length() == length) {
      Serial.println(receipt);
    } else if (receipt.startsWith("SET,") && validUpdate(receipt.substring(4)) && (int)receipt.length() == length) {
      String update = receipt.substring(4);
      String key = String(update.startsWith("ACK,") ? "A" : "D") + update.substring(update.indexOf(',') + 1);
      Serial.println("UPD," + update);
      if (!enqueue(key, "UPD," + update)) {
        Serial.println("ERR,COLA_LLENA_O_MEMORIA");
        transmit(String("FULL,") + update.substring(update.indexOf(',') + 1));
      }
    } else if (length >= 19 && (packet[0] >> 4) == 1 && packet[18] == length - 19) {
      char id[13];
      snprintf(id, sizeof(id), "%02X%02X%02X%02X%02X%02X",
        packet[2], packet[3], packet[4], packet[5], packet[6], packet[7]);
      String msg = "MSG,";
      for (int i = 0; i < length; ++i) {
        char byteHex[3];
        snprintf(byteHex, sizeof(byteHex), "%02X", packet[i]);
        msg += byteHex;
      }
      msg += "," + String(LoRa.packetRssi()) + "," + String(LoRa.packetSnr(), 1);
      Serial.println(msg);
      if (enqueue(String("M") + id, msg)) {
        transmit(String("STO,") + id);
      } else {
        Serial.println("ERR,COLA_LLENA_O_MEMORIA");
        transmit(String("FULL,") + id);
      }
    } else {
      Serial.printf("RX LoRa no-MALLA: %d bytes RSSI=%d SNR=%.1f\n", length, LoRa.packetRssi(), LoRa.packetSnr());
    }
    LoRa.receive();
  }
  if (millis() - lastReplay >= 3000) {
    lastReplay = millis();
    for (int i = 0; i < QUEUE_CAPACITY; ++i) {
      int slot = (nextSlot + i) % QUEUE_CAPACITY;
      String entry = queueStore.getString(slotKey(slot).c_str(), "");
      int separator = entry.indexOf('|');
      if (separator > 0) {
        Serial.println(entry.substring(separator + 1));
        nextSlot = (slot + 1) % QUEUE_CAPACITY;
        break;
      }
    }
  }
}
