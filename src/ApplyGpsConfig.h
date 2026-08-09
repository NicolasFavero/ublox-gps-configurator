#pragma once

#include <Arduino.h>

// Lib standalone (nao depende de nenhuma outra classe do projeto) pra
// consumir o bloco que o botao "Exportar para C++" da interface web
// (../index.html) gera.
//
// Uso tipico, no setup() do seu firmware:
//
//   HardwareSerial gpsSerial(1);
//   gpsSerial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX); // baud aqui so fixa os pinos
//
//   ApplyGpsConfig gps(gpsSerial);
//   GpsConfigResult result = gps.apply(Commands, COMMAND_COUNT);
//
//   if(!result.ok)
//       Serial.println("nem todo comando teve ACK -- confira fiacao/baudrate");
//
//   Serial.println(result.configJson);
//
// A classe NUNCA cria ou possui a HardwareSerial -- so guarda a
// referencia que voce passa no construtor. Isso deixa a MESMA
// instancia livre pra ser reusada por qualquer outro codigo seu (outro
// parser de GPS, por exemplo) logo depois, sem precisar de uma segunda
// UART. Se precisar reabrir a porta do zero antes desse outro
// consumidor usar, chame gps.release() (== gpsSerial.end()).
//
// (Commands[]/COMMAND_COUNT vem do arquivo que voce colou, gerado pela
// interface web -- ver examples/basic/src/gpsSettings.h)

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

// Resultado de ApplyGpsConfig::apply() -- o "funcionou ou nao" ja vem
// resolvido aqui dentro (result.ok), sem voce precisar comparar
// confirmedCount/totalCount na mao.
struct GpsConfigResult
{
    bool     ok;              // true so se TODOS os comandos foram confirmados por ACK
    uint32_t detectedBaud;    // baud em que o GPS respondeu ANTES de aplicar 'commands' (0 = nenhum candidato respondeu)
    uint32_t finalBaud;       // baud em que 'gpsSerial' fica aberta ao FINAL -- pode ser diferente de detectedBaud se
                               // algum comando trocou o baudrate. Esse e' o valor que qualquer outro consumidor da
                               // mesma UART (outra lib de GPS, por exemplo) deve usar -- gpsSerial ja fica pronta
                               // nesse baud, entao normalmente basta reusar o MESMO objeto, sem novo begin() nenhum.
    size_t   confirmedCount;  // quantos comandos tiveram ACK
    size_t   totalCount;      // total de comandos em 'commands'
    char     configJson[320]; // leitura de volta da config (readBack) -- string vazia ('\0') se pulou essa etapa ou nada respondeu
};

class ApplyGpsConfig
{
public:
    // 'gpsSerial' precisa ja estar aberta (gpsSerial.begin() chamado
    // antes, com qualquer baud -- serve so pra fixar pinos/modo da
    // UART; apply() descobre o baud de verdade sozinho, testando
    // candidatos). A classe so guarda essa referencia: nunca chama
    // begin()/end() por conta propria, exceto se voce chamar
    // release() explicitamente.
    explicit ApplyGpsConfig(HardwareSerial& gpsSerial);

    // Fluxo completo: descobre em qual baudrate o GPS esta respondendo
    // agora (resolve o caso do receptor ja estar num baud customizado
    // salvo na NVRAM/BBR de uma configuracao anterior, em vez do baud
    // de fabrica -- sem isso, comandos mandados no baud errado sao
    // simplesmente ignorados pelo GPS), aplica cada comando de
    // 'commands' na ordem em que aparecem (confirmando por ACK) e, se
    // 'readBack' (default true), pergunta pro GPS a config final pra
    // preencher result.configJson.
    //
    // Se compilado com -D GPS_INIT_DEBUG, imprime cada etapa no
    // Serial (baud detectado, comando a comando, resultado da leitura
    // de volta) -- por padrao roda em silencio.
    GpsConfigResult apply(const Command* commands, size_t count, bool readBack = true);

    // Libera a UART (gpsSerial.end()) -- use se outro codigo seu for
    // reabrir do zero a mesma porta depois de aplicar a config aqui.
    // Nao e obrigatorio: se voce so vai continuar lendo do MESMO
    // objeto gpsSerial (ex: um parser NMEA/UBX no loop()), pode pular
    // -- a porta ja fica pronta pra uso, no baud aplicado.
    void release();

private:
    HardwareSerial& _serial;
};
