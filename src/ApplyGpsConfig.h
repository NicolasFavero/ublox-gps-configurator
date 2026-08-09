#pragma once

#include <Arduino.h>

// Lib standalone (nao depende de nenhuma outra classe do projeto) pra
// consumir o bloco que o botao "Exportar para C++" da interface web
// (../index.html) gera.
//
// Uso tipico, no setup() do seu firmware:
//
//   gpsSerial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX); // baud aqui so fixa os pinos
//
//   uint32_t candidates[DEFAULT_BAUD_CANDIDATE_COUNT + 1];
//   size_t n = buildBaudCandidates(Commands, COMMAND_COUNT, candidates, sizeof(candidates)/sizeof(candidates[0]));
//
//   uint32_t baud = detectGpsBaud(gpsSerial, candidates, n);
//   if(baud == 0) baud = 9600; // nao respondeu em nenhum candidato -- tenta assim mesmo, no baud de fabrica
//
//   size_t ok = applyGpsConfig(gpsSerial, Commands, COMMAND_COUNT, baud);
//   Serial.printf("GPS: %u/%u comandos confirmados\n", ok, COMMAND_COUNT);
//
//   char json[320];
//   if(readGpsConfigJson(gpsSerial, json, sizeof(json)))
//       Serial.println(json);
//
// (Commands[]/COMMAND_COUNT vem do arquivo que voce colou, gerado
// pela interface web -- ver examples/basic/src/gpsSettings.h)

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

// Tabela de baudrates candidatos pra deteccao, do mais provavel pro
// menos provavel: 9600 (baud de fabrica de praticamente todo modulo
// u-blox) e 115200 (baud mais comum de reconfiguracao, ex.: o proprio
// exemplo em gpsSettings.h) primeiro, resto em ordem decrescente de
// frequencia observada em campo.
inline constexpr uint32_t DEFAULT_BAUD_CANDIDATES[] = {9600, 115200, 38400, 57600, 4800, 19200, 230400};
inline constexpr size_t DEFAULT_BAUD_CANDIDATE_COUNT = sizeof(DEFAULT_BAUD_CANDIDATES) / sizeof(DEFAULT_BAUD_CANDIDATES[0]);

// Monta em 'outCandidates' a tabela DEFAULT_BAUD_CANDIDATES com o
// baud-alvo de 'commands' (o 'newBaud' do comando com
// isBaudrateChange==true, se houver) inserido logo apos os 2
// primeiros -- garante que uma config customizada (baud fora da
// tabela padrao) tambem seja testada na deteccao, sem duplicar caso
// ja esteja na tabela. 'outCapacity' deve ser pelo menos
// DEFAULT_BAUD_CANDIDATE_COUNT + 1.
//
// Retorna quantas entradas foram escritas em 'outCandidates'.
size_t buildBaudCandidates(
    const Command* commands,
    size_t count,
    uint32_t* outCandidates,
    size_t outCapacity
);

// Descobre em qual baudrate o GPS esta respondendo agora, testando
// cada valor de 'candidates' nessa ordem. Resolve o problema de nao
// saber se o receptor esta no baud de fabrica ou ja ficou com um
// baud customizado salvo (NVRAM/BBR) de uma configuracao anterior --
// sem isso, comandos mandados no baud errado sao simplesmente
// ignorados pelo GPS.
//
// 'gpsSerial' precisa ja estar aberta (gpsSerial.begin() chamado
// antes, com qualquer baud inicial -- serve so pra fixar pinos/modo
// da UART); cada tentativa troca o baud via updateBaudRate().
//
// Em cada baud testado: manda a sentenca PUBX,41 (mesmo mecanismo
// oficial u-blox usado em tools/usb-bridge pra "resgatar" uma porta
// que ficou presa em NMEA-only e por isso ignoraria qualquer comando
// UBX binario) e faz poll de CFG-PRT; considera o baud valido se
// qualquer pacote UBX com checksum ok voltar.
//
// Retorna o baud detectado (a porta ja fica configurada nele) ou 0
// se nenhum candidato respondeu (nesse caso a porta fica no ultimo
// baud testado).
uint32_t detectGpsBaud(
    HardwareSerial& gpsSerial,
    const uint32_t* candidates,
    size_t candidateCount
);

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
