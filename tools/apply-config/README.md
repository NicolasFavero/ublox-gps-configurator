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

## Arquivos

```
ApplyGpsConfig.h/.cpp   -- a lib em si
example/
  main.cpp               -- exemplo de uso completo
  gpsSettings.h           -- exemplo ilustrativo do formato exportado
```
