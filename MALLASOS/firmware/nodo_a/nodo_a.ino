// MALLA-SOS Nodo A: puente bidireccional Android (Bluetooth Classic SPP) <-> LoRa <-> Nodo B.
// Placa requerida: ESP32 original con Bluetooth Classic (p. ej. ESP32-WROOM).
#include <Arduino.h>
#include <BluetoothSerial.h>
#include <SPI.h>
#include <LoRa.h>

#if !defined(CONFIG_BT_ENABLED) || !defined(CONFIG_BLUEDROID_ENABLED)
#error "Selecciona una placa ESP32 original con Bluetooth Classic habilitado"
#endif

static constexpr long LORA_FREQUENCY = 915E6; // XL1276 de 915 MHz; cambiar solo si ambos radios lo requieren
static constexpr int LORA_SS = 5;
static constexpr int LORA_RST = 14;
static constexpr int LORA_DIO0 = 26;
static constexpr uint8_t LORA_SF = 9;
BluetoothSerial SerialBT;
String btLine;

bool validUpdate(const String &line) {
  int comma = line.indexOf(',');
  if (comma < 0 || (line.substring(0, comma) != "ACK" && line.substring(0, comma) != "DONE")) return false;
  if (line.length() != (unsigned)comma + 13) return false;
  for (int i = comma + 1; i < (int)line.length(); ++i) {
    if (!isxdigit((unsigned char)line[i])) return false;
  }
  return true;
}

bool validNodeResult(const String &line) {
  int comma = line.indexOf(',');
  if (comma < 0 || (line.substring(0, comma) != "STO" && line.substring(0, comma) != "FULL")) return false;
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

void handleBluetoothLine(String line) {
  line.trim();
  if (((line.startsWith("RCV,") || line.startsWith("SET,")) && validUpdate(line.substring(4))) ||
      validChatReceipt(line)) {
    LoRa.idle();
    LoRa.beginPacket();
    LoRa.print(line);
    LoRa.endPacket();
    LoRa.receive();
    Serial.println("TX " + line);
    return;
  }
  if (!line.startsWith("PKT,")) return;
  String hex = line.substring(4);
  if (hex.length() < 38 || (hex.length() & 1) || hex.length() > 510) {
    SerialBT.println("ERR,TRAMA_HEX");
    return;
  }
  uint8_t packet[255];
  const size_t length = hex.length() / 2;
  for (size_t i = 0; i < length; ++i) {
    if (!hexByte(hex[i * 2], hex[i * 2 + 1], packet[i])) {
      SerialBT.println("ERR,HEX_INVALIDO");
      return;
    }
  }
  if ((packet[0] >> 4) != 1 || packet[18] != length - 19) {
    SerialBT.println("ERR,CABECERA_V1");
    return;
  }
  LoRa.idle();
  LoRa.beginPacket();
  LoRa.write(packet, length);
  if (LoRa.endPacket() == 1) {
    char id[13];
    // UID = originId (8 hex) + sequence (4 hex), cabecera MALLA-SOS.
    snprintf(id, sizeof(id), "%02X%02X%02X%02X%02X%02X",
      packet[2], packet[3], packet[4], packet[5], packet[6], packet[7]);
    SerialBT.printf("TX,%s\n", id);
    Serial.printf("TX LoRa %s (%u bytes)\n", id, (unsigned)length);
  } else {
    SerialBT.println("ERR,LORA_TX");
  }
  LoRa.receive();
}

void setup() {
  Serial.begin(115200);
  SerialBT.enableSSP(false, false); // Just Works, sin PIN numérico configurado
  if (!SerialBT.begin("NODO-A-UPT")) {
    Serial.println("ERROR: no se pudo iniciar Bluetooth SPP");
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
  Serial.println("Nodo A listo: SPP NODO-A-UPT + LoRa 915 MHz");
}

void loop() {
  while (SerialBT.available()) {
    const char c = (char)SerialBT.read();
    if (c == '\n') { handleBluetoothLine(btLine); btLine = ""; }
    else if (c != '\r' && btLine.length() < 1100) btLine += c;
    else if (btLine.length() >= 1100) btLine = "";
  }
  const int size = LoRa.parsePacket();
  if (size > 0) {
    uint8_t packet[255];
    int length = 0;
    while (LoRa.available() && length < (int)sizeof(packet)) packet[length++] = (uint8_t)LoRa.read();
    String ack;
    for (int i = 0; i < length && i < 32; ++i) ack += (char)packet[i];
    if (validUpdate(ack) || validNodeResult(ack)) {
      SerialBT.println(ack);
      Serial.println(ack);
    } else if (length >= 19 && (packet[0] >> 4) == 1 && packet[18] == length - 19) {
      String hex = "CHT,";
      for (int i = 0; i < length; ++i) {
        char byteHex[3];
        snprintf(byteHex, sizeof(byteHex), "%02X", packet[i]);
        hex += byteHex;
      }
      SerialBT.println(hex);
    } else {
      Serial.printf("RX LoRa %d bytes RSSI=%d SNR=%.1f\n", size, LoRa.packetRssi(), LoRa.packetSnr());
    }
    LoRa.receive();
  }
}
