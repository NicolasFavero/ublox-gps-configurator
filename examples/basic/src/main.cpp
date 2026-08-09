/*=========================================================
 Exemplo de uso da lib ApplyGpsConfig.

 Substitua gpsSettings.h (nesta mesma pasta) pelo arquivo de verdade que o botão
 "Exportar para C++" da interface web gerou pro SEU módulo -- o
 arquivo aqui é só ilustrativo (ver comentário nele).
=========================================================*/

#include <Arduino.h>
#include "ApplyGpsConfig.h"
#include "gpsSettings.h" // usa "Command"/"COMMAND_COUNT" declarados acima

// Ajuste os pinos pro seu projeto.
constexpr int GPS_RX = 13;
constexpr int GPS_TX = 43;

HardwareSerial gpsSerial(1);

void setup()
{
    Serial.begin(115200);
    delay(300);

    // O baud passado aqui so fixa pinos/modo da UART -- ApplyGpsConfig
    // troca pro baud de verdade em seguida, testando candidatos (o GPS
    // pode chegar ao boot em baudrates diferentes dependendo do que
    // ficou salvo na NVRAM/BBR de uma configuracao anterior, em vez do
    // baud de fabrica).
    gpsSerial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);
    delay(10);

    // ApplyGpsConfig so guarda a referencia de 'gpsSerial' -- nunca
    // cria/possui a UART sozinha. Se o resto do seu firmware tiver
    // outra lib de GPS (parser NMEA/UBX no loop(), por exemplo), reuse
    // esse MESMO objeto 'gpsSerial' nela depois -- sem UART duplicada.
    ApplyGpsConfig gps(gpsSerial);
    GpsConfigResult result = gps.apply(Commands, COMMAND_COUNT);

    Serial.printf("GPS: %u/%u comandos confirmados (detectado em %lu, final em %lu)\n",
        (unsigned)result.confirmedCount, (unsigned)result.totalCount,
        (unsigned long)result.detectedBaud, (unsigned long)result.finalBaud);

    if(!result.ok)
        Serial.println("Atencao: nem todo comando teve ACK -- confira fiacao/baudrate inicial.");

    Serial.print("GPS config: ");
    Serial.println(result.configJson[0] != '\0' ? result.configJson : "(nao foi possivel ler de volta)");

    // A partir daqui 'gpsSerial' ja esta aberta em result.finalBaud --
    // se voce tiver outra lib de GPS (parser NMEA/UBX, por exemplo),
    // passe esse MESMO objeto 'gpsSerial' pra ela (por referencia ou
    // ponteiro, o que a lib pedir) em vez de criar uma segunda
    // HardwareSerial pra mesma UART. Se essa outra lib insistir em
    // fazer o proprio begin(), use result.finalBaud nele -- e' o baud
    // de verdade, pode ser diferente do que foi detectado no inicio se
    // algum comando trocou o baudrate (como troca no gpsSettings.h de
    // exemplo).
    //
    // Se, em vez disso, outro codigo for reabrir esta UART do zero,
    // libere primeiro:
    // gps.release();
}

void loop()
{
    // O resto do seu firmware normal vai aqui -- a partir daqui
    // 'gpsSerial' já está no baud e configuração corretos.
}
