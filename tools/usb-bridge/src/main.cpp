/*=========================================================
 USB <-> UART Bridge
 (ver lib/UsbUartBridge/UbxBridge.h para a lógica completa)

 Ferramenta auxiliar para configurar um receptor u-blox já soldado
 numa PCB (sem porta serial própria exposta), usando a interface web
 deste repositório (../../index.html).

 Depois de terminar a configuração do GPS, grave de volta o firmware
 definitivo do seu projeto -- este bridge é só pra sessão de
 configuração, não substitui o firmware real.
=========================================================*/

#include <Arduino.h>

// Com ARDUINO_USB_CDC_ON_BOOT=1 (ver platformio.ini) a USB nativa ja
// e inicializada pelo framework ANTES do setup() rodar -- o Serial
// aqui ja e a CDC de pe. Chamar USB.begin() de novo aqui reinicia o
// periferico em cima de uma enumeracao que ja aconteceu, e foi isso
// que tava derrubando/escondendo a porta COM depois de gravar. Nao
// precisa (e nao deve) chamar USB.begin() manualmente nesse setup.

#include "Pins.h"
#include "UbxBridge.h"

HardwareSerial gpsSerial(1);
UbxBridge bridge(gpsSerial, Pins::GPS::RX, Pins::GPS::TX);

void setup()
{
    Serial.begin(115200);
    delay(200);

    uint32_t baud = bridge.autoDetect();

    Serial.println();
    Serial.println("========================================");
    Serial.println("      USB <-> UART Bridge Ready");
    Serial.printf("      GPS Baud : %lu\n", baud);
    Serial.println("========================================");
}

void loop()
{
    bridge.pump();
}
