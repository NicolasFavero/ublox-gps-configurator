#pragma once

#include <Arduino.h>

// Lib standalone (nao depende de nenhuma outra classe do projeto) pra
// consumir o bloco que o botao "Exportar para C++" da interface web
// (../../index.html) gera.
//
// Uso tipico, no setup() do seu firmware:
//
//   gpsSerial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);
//
//   size_t ok = applyGpsConfig(gpsSerial, Commands, COMMAND_COUNT, 9600);
//   Serial.printf("GPS: %u/%u comandos confirmados\n", ok, COMMAND_COUNT);
//
//   char json[320];
//   if(readGpsConfigJson(gpsSerial, json, sizeof(json)))
//       Serial.println(json);
//
// (Commands[]/COMMAND_COUNT vem do arquivo que voce colou, gerado
// pela interface web -- ver example/gpsSettings.h)

// Struct que o arquivo exportado pela interface web espera encontrar
// ja declarada -- ele so USA esse tipo, nao declara. Por isso este
// header precisa ser incluido ANTES do arquivo exportado:
//
//   #include "ApplyGpsConfig.h"
//   #include "gpsSettings.h"   // usa "Command" e "COMMAND_COUNT" daqui
struct Command
{
    const char* description;   // texto legivel, so pra log/debug
    const uint8_t* packet;     // pacote UBX pronto (sync+checksum inclusos)
    size_t length;              // tamanho do pacote em bytes
    bool isBaudrateChange;      // true so no comando que troca o baudrate
    uint32_t newBaud;           // novo baud, valido so quando isBaudrateChange==true
};

// Envia cada comando de 'commands' pro GPS, na ordem em que aparecem,
// e confirma por ACK (exceto o de troca de baudrate, que e
// fire-and-forget -- ver comentario no .cpp). Se algum comando trocar
// o baudrate, a propria 'gpsSerial' e reconfigurada pro baud novo
// automaticamente antes de continuar com os proximos.
//
// 'initialBaud' e o baud em que 'gpsSerial' ja esta aberta ANTES de
// chamar isso (o que voce passou pro gpsSerial.begin() logo acima).
// Serve so pra dosar o espacamento entre comandos: em baud baixo
// (ex: 9600) o receptor tem bem menos margem pra processar um pacote
// antes do proximo chegar -- mandar tudo em sequencia rapida demais
// pode fazer pacotes se perderem no meio do caminho. Em 115200+ isso
// nao faz diferenca nenhuma (a folga fica em 0).
//
// Retorna quantos dos 'count' comandos tiveram ACK confirmado
// (o de baudrate conta como confirmado se o pacote foi enviado, ja
// que nao da pra ler ACK dele de forma confiavel -- ver .cpp).
size_t applyGpsConfig(
    HardwareSerial& gpsSerial,
    const Command* commands,
    size_t count,
    uint32_t initialBaud
);

// Pergunta pro GPS a configuracao atual de cada campo relevante
// (mesmas consultas que a interface web usa: CFG-PRT, CFG-RATE,
// CFG-NAV5, CFG-GNSS) e monta um JSON compacto com o resultado, em
// 'outBuffer' (sempre termina em '\0', nunca escreve alem de
// outBufferSize bytes). Campo que nao respondeu vira 'null' no JSON,
// em vez de a funcao falhar inteira.
//
// So le e monta a string -- NAO imprime nada. Quem chama decide pra
// onde mandar esse JSON (Serial, log, telemetria por LoRa/WiFi...).
// outBuffer de 320 bytes cobre o formato atual com folga.
//
// Retorna o tamanho do JSON escrito (sem contar o '\0'), ou 0 se
// outBuffer for invalido.
size_t readGpsConfigJson(
    HardwareSerial& gpsSerial,
    char* outBuffer,
    size_t outBufferSize
);
