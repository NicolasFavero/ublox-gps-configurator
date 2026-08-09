# apply-config

Lib standalone (não depende de nenhuma outra classe deste repositório nem
do seu projeto) pra usar, num firmware real, o bloco que o botão
**"Exportar para C++"** da interface web (`../../index.html`) gera.

Faz duas coisas:

1. **Aplica** os comandos exportados no GPS, um a um, confirmando por ACK
   (chame isso uma vez no `setup()`, antes do resto do firmware usar o GPS).
2. **Lê de volta** a configuração atual de cada campo e monta um JSON —
   só monta a string, não imprime nada; onde mandar esse JSON (Serial, log,
   telemetria) é você quem decide.

## Por que reaplicar tudo no `setup()`?

O bloco exportado é montado a partir do estado *atual* do GPS (lido no
Diagnóstico), não só do que foi mexido na sessão — ou seja, ele força a
configuração completa, não um delta. Isso importa porque a configuração de
um receptor u-blox pode viver só em RAM com backup de bateria (BBR): se
essa bateria/supercap descarregar, o módulo volta pro padrão de fábrica.
Reenviando esse bloco todo boot, o firmware corrige isso sozinho, sem
precisar plugar o GPS num computador de novo.

## Uso

```cpp
#include "ApplyGpsConfig.h"
#include "gpsSettings.h"   // o arquivo que você exportou da interface web

HardwareSerial gpsSerial(1);

void setup(){
    Serial.begin(115200);

    gpsSerial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX); // baud ATUAL do GPS
    size_t ok = applyGpsConfig(gpsSerial, Commands, COMMAND_COUNT, 9600);

    char json[320];
    if(readGpsConfigJson(gpsSerial, json, sizeof(json)))
        Serial.println(json); // imprimir fica por sua conta, a lib só monta a string
}
```

Exemplo completo e comentado em [`example/`](./example/) —
[`main.cpp`](./example/main.cpp) +
[`gpsSettings.h`](./example/gpsSettings.h) (ilustrativo; troque pelo
arquivo real exportado do seu módulo).

## Sobre baudrate baixo

`applyGpsConfig()` recebe o baudrate atual como parâmetro e usa isso pra
dosar um espaçamento extra entre comandos (além da espera por ACK) — em
9600 baud o receptor tem bem menos margem pra processar um pacote antes do
próximo chegar do que em 115200+, então mandar tudo em sequência rápida
demais pode fazer pacote se perder no meio do caminho. Em 57600+ esse
espaçamento fica em 0 (não faz diferença nenhuma nesses baudrates).

## Chamando no seu main.cpp

O GPS pode chegar ao boot em baudrates diferentes dependendo do que ficou salvo na NVRAM/BBR de uma configuração anterior (ex.: já em 115200 em vez do baud de fábrica). Por isso, antes de mandar qualquer comando, o setup() detecta em qual baud o receptor está respondendo (detectGpsBaud()) e só então chama applyGpsConfig() nesse baud. Isso garante que a configuração real seja aplicada a cada boot, não importa em qual baud o GPS já estava:

cpp

#include <Arduino.h>
#include <HardwareSerial.h>
#include "ApplyGpsConfig.h"
#include "gpsSettings.h"

// Pinos de comunicação com o GPS
constexpr int GPS_RX = 21;
constexpr int GPS_TX = 22;

HardwareSerial gpsSerial(1);

void setup() {
    Serial.begin(115200);

    // O baud passado aqui so fixa pinos/modo da UART -- detectGpsBaud()
    // troca pro baud de verdade em seguida, testando candidatos.
    gpsSerial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);

    // Monta a tabela de candidatos (9600, 115200, resto por
    // popularidade, + o baud-alvo de gpsSettings.h caso seja
    // customizado) e descobre em qual o GPS esta respondendo agora.
    uint32_t candidates[DEFAULT_BAUD_CANDIDATE_COUNT + 1];
    size_t n = buildBaudCandidates(Commands, COMMAND_COUNT, candidates, sizeof(candidates) / sizeof(candidates[0]));

    uint32_t baud = detectGpsBaud(gpsSerial, candidates, n);
    if (baud == 0) baud = 9600; // nenhum candidato respondeu -- tenta assim mesmo, no baud de fabrica

    // Envia os blocos exportados e fixa a configuração real no GPS
    size_t ok = applyGpsConfig(gpsSerial, Commands, COMMAND_COUNT, baud);
    Serial.printf("GPS: %u/%u comandos confirmados (detectado em %lu)\n", ok, COMMAND_COUNT, (unsigned long)baud);

    // A partir deste ponto, o GPS está operando com a sua configuração testada!
}

void loop() {
    // Seu código principal (ex: ler as sentenças NMEA/UBX do gpsSerial)
}

Use o código com cuidado.

### 🔍 Depuração (Opcional)

Por padrão, a inicialização roda em silêncio. Se quiser acompanhar no monitor serial quais comandos estão sendo enviados a cada passo do boot, adicione a flag de debug no platformio.ini do seu projeto principal: 

ini

build_flags =
    -D GPS_INIT_DEBUG

Use o código com cuidado.

### ⚠️ Pontos de Atenção

* **NVRAM/Bateria:** Os GPS u-blox perdem a configuração se a bateria de backup (BBR) descarregar. Aplicar esses comandos no setup() a cada boot resolve este problema definitivamente.
* **Compatibilidade:** O comando gpsSerial.updateBaudRate() usado no script é nativo do core ESP32 no ecossistema Arduino. Se mudar de arquitetura, ajuste o .cpp para usar end() e begin().

## Arquivos

```

example/
  ApplyGpsConfig.h   -- a lib em si
  ApplyGpsConfig.cpp   -- a lib em si
  main.cpp               -- exemplo de uso completo
  gpsSettings.h           -- exemplo ilustrativo do formato exportado
```