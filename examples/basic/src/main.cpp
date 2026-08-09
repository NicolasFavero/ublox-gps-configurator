/*=========================================================
 Exemplo de uso da lib apply-config.

 Substitua gpsSettings.h (nesta mesma pasta) pelo arquivo de verdade que o botão
 "Exportar para C++" da interface web gerou pro SEU módulo -- o
 arquivo aqui é só ilustrativo (ver comentário nele).
=========================================================*/

#include <Arduino.h>
#include "ApplyGpsConfig.h"
#include "gpsSettings.h" // usa "Command"/"COMMAND_COUNT" declarados acima

// Ajuste pinos e baudrate inicial pro seu projeto. O baudrate aqui
// precisa ser o que o GPS JÁ está falando quando o ESP32 liga -- se
// você não sabe qual é, veja o Diagnóstico na interface web (mostra
// o baud detectado).
constexpr int GPS_RX = 43;
constexpr int GPS_TX = 13;
constexpr uint32_t GPS_INITIAL_BAUD = 9600;

HardwareSerial gpsSerial(1);

void setup()
{
    Serial.begin(115200);
    delay(300);

    gpsSerial.begin(GPS_INITIAL_BAUD, SERIAL_8N1, GPS_RX, GPS_TX);
    delay(200);

    size_t ok = applyGpsConfig(gpsSerial, Commands, COMMAND_COUNT, GPS_INITIAL_BAUD);

    Serial.printf("GPS: %u/%u comandos confirmados\n", (unsigned)ok, (unsigned)COMMAND_COUNT);

    if(ok < COMMAND_COUNT)
        Serial.println("Atencao: nem todo comando teve ACK -- confira fiacao/baudrate inicial.");

    // Depois de aplicar, pergunta pro GPS como cada campo ficou de
    // verdade (nao assume que aplicar == confirmado -- le de volta).
    char json[320];
    size_t len = readGpsConfigJson(gpsSerial, json, sizeof(json));

    if(len > 0)
    {
        Serial.print("GPS config: ");
        Serial.println(json);
    }
    else
    {
        Serial.println("Nao foi possivel ler a configuracao de volta do GPS.");
    }
}

void loop()
{
    // O resto do seu firmware normal vai aqui -- a partir daqui
    // 'gpsSerial' já está no baud e configuração corretos.
}
