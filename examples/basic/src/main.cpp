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
    unsigned long time = micros();
    // O baud passado aqui so fixa pinos/modo da UART -- detectGpsBaud()
    // troca pro baud de verdade em seguida, testando candidatos (o GPS
    // pode chegar ao boot em baudrates diferentes dependendo do que
    // ficou salvo na NVRAM/BBR de uma configuracao anterior, em vez do
    // baud de fabrica).
    gpsSerial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);
    delay(10);

    // Monta a tabela de candidatos (9600, 115200, resto por
    // popularidade, + o baud-alvo de gpsSettings.h caso seja
    // customizado) e descobre em qual o GPS esta respondendo agora.
    uint32_t candidates[DEFAULT_BAUD_CANDIDATE_COUNT + 1];
    size_t n = buildBaudCandidates(Commands, COMMAND_COUNT, candidates, sizeof(candidates) / sizeof(candidates[0]));

    uint32_t baud = detectGpsBaud(gpsSerial, candidates, n);
    if(baud == 0) baud = 9600; // nenhum candidato respondeu -- tenta assim mesmo, no baud de fabrica

    size_t ok = applyGpsConfig(gpsSerial, Commands, COMMAND_COUNT, baud);

    Serial.printf("GPS: %u/%u comandos confirmados (detectado em %lu)\n", (unsigned)ok, (unsigned)COMMAND_COUNT, (unsigned long)baud);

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
    Serial.printf("Tempo de execução: %f ms\n", (micros() - time)/1E3);
}

void loop()
{
    // O resto do seu firmware normal vai aqui -- a partir daqui
    // 'gpsSerial' já está no baud e configuração corretos.
}
