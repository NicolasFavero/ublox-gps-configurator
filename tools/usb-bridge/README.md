# usb-bridge

Firmware ESP32 pequeno que transforma a placa numa ponte transparente
USB↔UART, pra alcançar um GPS u-blox que está soldado numa PCB maior (sem
porta USB própria) usando a interface web deste repositório
(`../../index.html`).

Se o seu módulo já tem chip USB-serial próprio (a maioria dos breakouts
avulsos de NEO-6M/NEO-7/M8N/M9N tem), você **não precisa disso** — conecte
direto na interface web. Isso aqui é só pra quando o GPS está embutido num
projeto maior, com a UART ligada direto no microcontrolador principal.

## Como funciona

O ESP32 **não interpreta** o protocolo UBX — só espelha bytes nos dois
sentidos entre a porta USB (computador) e a UART física (GPS):

1. No `setup()`, testa os baudrates mais comuns até achar em qual o GPS
   responde (`UbxBridge::autoDetect()`), e já abre a UART nesse baud.
2. No `loop()`, repassa bytes cru dos dois lados (`UbxBridge::pump()`).
3. Enquanto repassa, **observa** (sem alterar) os pacotes `CFG-PRT` que
   passam pela ponte. Se a interface web mandar um comando trocando o
   baudrate do GPS, a ponte reconhece esse pacote e reconfigura sua própria
   UART pro baud novo automaticamente — sem precisar resetar a ponte nem
   reconectar manualmente no meio da sessão.

Depois de terminar a configuração, grave de volta o firmware definitivo do
seu projeto — este bridge substitui o firmware só durante a sessão de
configuração.

## Ligação

| Ponte (ESP32) | GPS |
|---|---|
| pino RX (ver tabela de ambientes abaixo) | TX do GPS |
| pino TX (ver tabela de ambientes abaixo) | RX do GPS |
| GND | GND |

A porta USB do ESP32 (nativa ou via chip USB-serial da placa, dependendo do
ambiente) é o que você conecta no computador, na interface web.

## Ambientes disponíveis

Escolha um com `pio run -e <nome>` (ou selecione na barra do PlatformIO no
VS Code):

| Ambiente | Placa | Pinos GPS (RX/TX) | USB |
|---|---|---|---|
| `esp32s3-default` | ESP32-S3 genérico | ver `include/boards/esp32s3_default.h` | nativa |
| `esp32c3-default` | ESP32-C3 genérico | ver `include/boards/esp32c3_default.h` | nativa |
| `esp32classic-default` | ESP32 clássico (DevKitC, WROOM-32...) | GPIO16 / GPIO17 | via chip da placa (CP2102/CH340) |
| `esp32s3-custom` | exemplo de pinagem própria (feito originalmente pra um projeto de aeromodelo) | ver `include/boards/esp32s3_customPins.h` | nativa |

**Confira os pinos exatos no arquivo `.h` de cada ambiente antes de ligar** —
a tabela acima é só um resumo; os valores fonte estão em
`include/boards/`.

### Compatibilidade de placa

O código em `src/` e `lib/` usa só `Serial`/`HardwareSerial` padrão do
Arduino — não tem nada específico de chip. A única coisa que muda entre
ambientes são dois `build_flags` no `platformio.ini`:

```ini
-D ARDUINO_USB_MODE=1
-D ARDUINO_USB_CDC_ON_BOOT=1
```

Esses dois fazem `Serial` virar a **USB nativa** do chip — só existe em
ESP32-**S2/S3/C3/C6** (têm o periférico USB-OTG/Serial-JTAG). No ESP32
clássico esse periférico não existe: `Serial` já é a UART0, exposta pelo
chip USB-serial da própria placa (CP2102/CH340 etc.), então esses flags nem
entram no ambiente `esp32classic-default`.

**Ou seja: qualquer ESP32 funciona**, com ou sem USB nativo — só muda se
esses dois flags entram no ambiente ou não.

### Adicionando uma placa/pinagem nova

1. Copie um dos arquivos em `include/boards/` (o mais parecido com seu
   chip) com um nome novo.
2. Ajuste os pinos `RX`/`TX` pra sua fiação.
3. No `Pins.h`, adicione um novo `#elif defined(BOARD_SEU_NOME)` incluindo
   esse arquivo.
4. No `platformio.ini`, copie o ambiente mais parecido e troque a macro em
   `build_flags` pra `-D BOARD_SEU_NOME` (mantendo os dois flags de USB
   nativo se seu chip for S2/S3/C3/C6, removendo se for ESP32 clássico).

### Nota sobre flash de 4MB nos ambientes S3

Os ambientes `esp32s3-default` e `esp32s3-custom` fixam
`board_upload.flash_size = 4MB` e `board_build.partitions = huge_app.csv`.
O board padrão do PlatformIO pro S3 (`esp32-s3-devkitc-1`) assume um
layout de partições OTA duplo, dimensionado pra flash de 8MB — em um chip
real de 4MB (comum em módulos "Super Mini"), isso resulta em erro de boot:

```
partition ... exceeds flash chip size
```

Se a sua placa S3 tiver 8MB ou mais, pode remover essas duas linhas e usar
o padrão do board normalmente.
