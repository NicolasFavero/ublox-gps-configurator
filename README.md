# ublox-gps-configurator

Ferramenta de diagnóstico e configuração para módulos GPS u-blox — direto do
navegador, via [Web Serial API](https://developer.mozilla.org/en-US/docs/Web/API/Web_Serial_API).
Sem instalar nada, sem gravar firmware nenhum: é um único arquivo HTML.

> **Note:** The interface is currently available only in Brazilian Portuguese (pt-BR).
> Google Chrome and Microsoft Edge can automatically translate the page if needed.

> **[`index.html`](./index.html) é o ponto de partida obrigatório deste repositório.**
> É nele que você diagnostica o GPS e gera o bloco de configuração — a lib
> `ApplyGpsConfig` (raiz deste repo) só serve pra *aplicar*, em runtime, o que
> o `index.html` exportou. Sem passar por ele primeiro, não existe
> `gpsSettings.h` pra lib consumir.

## O que faz

- Detecta o módulo conectado (geração, firmware, protocolo) automaticamente.
- Lê e mostra baudrate, taxa de atualização, dynamic model, fix mode e quais
  constelações GNSS estão ligadas.
- Altera qualquer um desses valores com um clique, com confirmação por ACK.
- Diagnóstico de interferência/antena (MON-RF), nos módulos que suportam.
- Monitor de fix ao vivo (posição, satélites, precisão) via NAV-PVT.
- **Exporta a configuração atual como código C++**, pronto pra colar num
  firmware — ver seção [Exportar para C++](#exportar-para-c) abaixo.

## Módulos suportados

| Geração | Exemplos de módulo | Situação |
|---|---|---|
| u-blox 6 | NEO-6 | suportado |
| u-blox 7 | NEO-7 | suportado |
| u-blox M8 | NEO-M8, MAX-M8 | suportado |
| u-blox M9 | NEO-M9 | suportado |
| u-blox M10 | NEO-M10, MAX-M10 | parcial — ver nota abaixo |

Todos usam o mesmo conjunto de comandos UBX (`CFG-PRT`, `CFG-RATE`, `CFG-NAV5`,
`CFG-GNSS`, `CFG-CFG`) — por isso funcionam com o mesmo código, sem precisar
de um caminho separado por geração. A identificação do módulo (geração,
nome específico quando disponível, versão de protocolo) é feita lendo
`MON-VER` e comparando com os códigos de hardware documentados pela u-blox.

**u-blox M10:** esse chip já trata esses comandos como legados/depreciados
(o caminho recomendado pela u-blox pra ele é outro, `UBX-CFG-VALSET`/`VALGET`,
não implementado aqui). Configurações básicas costumam funcionar, mas não é
garantido — a interface avisa quando detecta um M10.

## Como usar

1. Baixe [`index.html`](./index.html) (ou clone o repositório).
2. Abra o arquivo no **Google Chrome** ou **Microsoft Edge** no desktop —
   Web Serial não existe no Firefox/Safari nem em navegador mobile.
3. Conecte o GPS por USB e clique em **Conectar**.

Se o seu módulo tem um chip USB-serial próprio na placa (a maioria dos
breakouts avulsos de NEO-6M/NEO-7/M8N/M9N tem), é só isso — conecta direto.

### Meu GPS está soldado numa placa maior, sem USB próprio

Use a ponte USB↔UART em [`tools/usb-bridge/`](./tools/usb-bridge/) — um
firmware ESP32 pequeno que grava temporariamente no microcontrolador do seu
projeto (ou em qualquer ESP32 que você tenha à mão ligado à UART do GPS) e
relaia os bytes crus entre a porta USB e o GPS, sem interpretar o protocolo.
Depois de configurar, grave de volta o firmware definitivo do seu projeto —
a ponte é só pra sessão de configuração. Detalhes e placas suportadas no
[README da ponte](./tools/usb-bridge/README.md).

## Exportar para C++

Depois de conectar e rodar o **Diagnóstico completo** (roda sozinho ao
conectar), o botão **Exportar para C++** fica disponível e gera um bloco
com a configuração *atual* do GPS — não só o que foi alterado na sessão.
Ou seja: se o GPS já estava configurado do jeito que você quer (de uma
sessão anterior, ou de fábrica) e você só rodou o diagnóstico sem mudar
nada, a exportação já sai completa.

Isso importa porque a configuração de um GPS u-blox pode ficar só em RAM
com backup de bateria (BBR) — se essa bateria/supercap descarregar, o
módulo volta pro padrão de fábrica. Reenviar o bloco exportado no `setup()`
do seu firmware, todo boot, garante que a configuração certa é forçada de
novo mesmo nesse cenário, sem precisar religar o GPS num computador.

Cole o bloco exportado em `gpsSettings.h` no seu projeto e use a lib
`ApplyGpsConfig` (abaixo) pra aplicá-lo.

## Usando como biblioteca PlatformIO

Este repositório É a lib `ApplyGpsConfig` — standalone, sem depender de mais
nada do resto do repositório nem do seu projeto. `library.json` está na raiz,
então qualquer projeto PlatformIO pode puxá-la direto do GitHub:

```ini
; platformio.ini do SEU projeto
lib_deps =
    https://github.com/SEU_USUARIO/ublox-gps-configurator.git
```

Uso típico, no `setup()` do seu firmware:

```cpp
#include <Arduino.h>
#include "ApplyGpsConfig.h"
#include "gpsSettings.h"   // o arquivo que você exportou do index.html

constexpr int GPS_RX = 43;
constexpr int GPS_TX = 13;

HardwareSerial gpsSerial(1);

void setup() {
    Serial.begin(115200);

    // O baud aqui so fixa pinos/modo da UART -- ApplyGpsConfig troca pro
    // baud de verdade em seguida, testando candidatos (o GPS pode chegar ao
    // boot em baudrates diferentes dependendo do que ficou salvo na
    // NVRAM/BBR de uma configuracao anterior).
    gpsSerial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);

    // A classe so guarda a referencia de 'gpsSerial' -- nunca cria/possui
    // a UART sozinha. apply() detecta o baud, manda os comandos (confirma
    // por ACK) e le a config de volta; o "funcionou ou nao" ja vem
    // resolvido em result.ok.
    ApplyGpsConfig gps(gpsSerial);
    GpsConfigResult result = gps.apply(Commands, COMMAND_COUNT);

    Serial.printf("GPS: %u/%u comandos confirmados (final em %lu)\n",
        (unsigned)result.confirmedCount, (unsigned)result.totalCount, (unsigned long)result.finalBaud);

    if (!result.ok)
        Serial.println("Atencao: nem todo comando teve ACK -- confira fiacao/baudrate inicial.");

    Serial.println(result.configJson); // imprimir fica por sua conta, a lib so monta a string

    // A partir daqui 'gpsSerial' ja esta aberta em result.finalBaud, com a
    // config aplicada. Se voce tiver outra lib de GPS (parser NMEA/UBX no
    // loop(), por exemplo), reuse esse MESMO objeto 'gpsSerial' nela --
    // sem criar uma segunda HardwareSerial pra mesma UART. Se essa outra
    // lib insistir em fazer o proprio begin(), use result.finalBaud (pode
    // ser diferente do baud detectado no inicio, se algum comando trocou o
    // baudrate). Se, em vez disso, for reabrir a porta do zero, chame
    // gps.release() antes.
}

void loop() {
    // Seu codigo principal (ex: ler as sentencas NMEA/UBX do gpsSerial)
}
```

Exemplo completo e comentado em [`examples/basic/`](./examples/basic/) —
[`main.cpp`](./examples/basic/src/main.cpp) +
[`gpsSettings.h`](./examples/basic/src/gpsSettings.h) (ilustrativo; troque
pelo arquivo real exportado do seu módulo). Esse mesmo exemplo também serve
pra testar a lib a partir deste repositório (`lib_deps = symlink://../..`
no `platformio.ini` do exemplo).

### Depuração (opcional)

Por padrão a lib roda em silêncio. Se quiser acompanhar no monitor serial
quais comandos estão sendo enviados a cada passo do boot, adicione ao
`platformio.ini` do seu projeto:

```ini
build_flags =
    -D GPS_INIT_DEBUG
```

### Pontos de atenção

- **NVRAM/Bateria:** os GPS u-blox perdem a configuração se a bateria de
  backup (BBR) descarregar. Aplicar esses comandos no `setup()` a cada boot
  resolve isso definitivamente.
- **Compatibilidade:** `gpsSerial.updateBaudRate()` é nativo do core ESP32
  no ecossistema Arduino. Em outra arquitetura, ajuste o `.cpp` pra usar
  `end()`/`begin()`.
- **Baudrate baixo:** `apply()` usa o baudrate atual pra dosar um
  espaçamento extra entre comandos — em 9600 baud o receptor tem bem menos
  margem pra processar um pacote antes do próximo chegar do que em
  115200+, então mandar tudo em sequência rápida demais pode perder pacote
  no meio do caminho. Em 57600+ esse espaçamento fica em 0.
- **Uma UART, vários consumidores:** a classe só guarda a referência de
  `gpsSerial` que você passa no construtor — nunca cria ou possui a UART.
  Se seu firmware já tem outra lib de GPS (parser NMEA/UBX no `loop()`,
  por exemplo), reuse o mesmo objeto `gpsSerial` nela em vez de criar uma
  segunda `HardwareSerial` pra mesma porta física. Chame `gps.release()`
  só se outro código for reabrir a porta do zero.

## Screenshots

![Tela principal: diagnóstico e configuração de um NEO-7](./media/screenshot-principal.png)

## Estrutura do repositório

```
index.html              -- PRINCIPAL: a ferramenta de diagnostico/config (abra este arquivo primeiro)
library.json             -- manifesto da lib ApplyGpsConfig (raiz = lib PlatformIO instalavel via git URL)
src/
  ApplyGpsConfig.h        -- lib standalone pra aplicar, em runtime, o bloco exportado do index.html
  ApplyGpsConfig.cpp
examples/
  basic/                  -- projeto PlatformIO de exemplo (usa a lib via symlink local)
tools/
  usb-bridge/              -- firmware ESP32 pra alcancar um GPS sem USB propria
media/                     -- screenshots da interface
```

## Licença

[MIT](./LICENSE) — use, modifique e distribua à vontade.
